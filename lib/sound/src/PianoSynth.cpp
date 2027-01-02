#include "PianoSynth.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kTwoPi = 6.2831853F;
constexpr float kSilence = 0.0004F;
constexpr float kAttackSeconds = 0.002F;
constexpr float kDamperSeconds = 0.09F;
/// Una nota ribattuta ferma subito quella precedente.
constexpr float kRepeatSeconds = 0.01F;
/// Oltre, un altoparlante piccolo aggiunge solo asprezza.
constexpr float kMaxFrequency = 9000;
constexpr float kNoteLevel = 0.5F;
constexpr float kMaxOutput = 30000;

/// Segue il segnale finché è basso e lo piega dolcemente verso 1 quando le note si sommano.
float limit(float x) {
    x = std::clamp(x, -3.0F, 3.0F);
    return x * (27 + x * x) / (27 + 9 * x * x);
}
}  // namespace

PianoSynth::PianoSynth(uint32_t sampleRate) : rate_(static_cast<float>(sampleRate)) {
    for (size_t i = 0; i < sine_.size(); ++i) {
        sine_[i] = std::sin(kTwoPi * static_cast<float>(i) / static_cast<float>(sine_.size()));
    }
}

void PianoSynth::setVolume(int percent) {
    // L'orecchio percepisce come uniforme una crescita quadratica.
    const float value = static_cast<float>(std::clamp(percent, 0, 100)) / 100;
    volume_.store(value * value, std::memory_order_relaxed);
}

void PianoSynth::send(int event) {
    const size_t written = written_.load(std::memory_order_relaxed);
    if (written - read_.load(std::memory_order_acquire) == kEvents) return;
    events_[written % kEvents].store(event, std::memory_order_relaxed);
    written_.store(written + 1, std::memory_order_release);
}

float PianoSynth::decay(float seconds) const {
    return std::exp(-static_cast<float>(kBlock) / (rate_ * seconds));
}

float PianoSynth::loudness(const Voice& voice) {
    float sum = 0;
    for (size_t i = 0; i < voice.partials; ++i) sum += voice.partial[i].level;
    return sum;
}

void PianoSynth::stop(int note, float seconds) {
    for (Voice& voice : voices_) {
        if (voice.note != note || !voice.held) continue;
        voice.held = false;
        voice.damping = decay(seconds);
    }
}

void PianoSynth::start(int note) {
    stop(note, kRepeatSeconds);
    // Una voce libera, altrimenti quella che si sente meno.
    Voice* voice = &voices_[0];
    for (Voice& candidate : voices_) {
        if (loudness(candidate) < loudness(*voice)) voice = &candidate;
    }
    *voice = Voice{};
    voice->note = note;
    voice->held = true;

    const float octaves = static_cast<float>(note - kMiddleC) / 12;
    const float base = 440 * std::exp2(static_cast<float>(note - 69) / 12);
    const float length = 2.4F * std::exp2(-octaves * 0.7F);     // Durata, in secondi.
    const float rolloff = 0.55F * std::exp2(octaves * 0.45F);   // Le note acute sono più pure.
    const float stiffness = 0.0004F * std::exp2(octaves);
    float total = 0;
    for (size_t i = 0; i < kPartials; ++i) {
        const auto number = static_cast<float>(i + 1);
        const float frequency =
            base * number * std::sqrt(1 + stiffness * number * number);
        if (frequency > kMaxFrequency) break;
        Partial& partial = voice->partial[voice->partials++];
        partial.step = static_cast<uint32_t>(frequency / rate_ * 4294967296.0F);
        partial.level = std::exp(-rolloff * static_cast<float>(i));
        const float life = length / (1 + 0.45F * static_cast<float>(i));
        partial.fastDecay = decay(life * 0.25F);
        partial.slowDecay = decay(life);
        total += partial.level;
    }
    for (size_t i = 0; i < voice->partials; ++i) {
        Partial& partial = voice->partial[i];
        partial.level *= kNoteLevel / total;
        partial.knee = partial.level * 0.45F;
    }
    voice->noise = 0.05F;
}

void PianoSynth::renderBlock(float* mix, size_t count) {
    std::fill_n(mix, count, 0.0F);
    const float perSample = 1 / static_cast<float>(count);
    for (Voice& voice : voices_) {
        if (voice.note == 0) continue;
        float level = 0;
        const float attackEnd =
            std::min(1.0F, voice.attack + static_cast<float>(count) / (rate_ * kAttackSeconds));
        for (size_t i = 0; i < voice.partials; ++i) {
            Partial& partial = voice.partial[i];
            const float next = partial.level * voice.damping *
                               (partial.level > partial.knee ? partial.fastDecay
                                                             : partial.slowDecay);
            float amplitude = partial.level * voice.attack;
            const float change = (next * attackEnd - amplitude) * perSample;
            uint32_t phase = partial.phase;
            for (size_t s = 0; s < count; ++s) {
                mix[s] += amplitude * sine_[phase >> (32 - kTableBits)];
                amplitude += change;
                phase += partial.step;
            }
            partial.phase = phase;
            partial.level = next;
            level += next;
        }
        voice.attack = attackEnd;
        if (voice.noise > kSilence) {
            for (size_t s = 0; s < count; ++s) {
                random_ = random_ * 1664525U + 1013904223U;
                const float white =
                    static_cast<float>(static_cast<int32_t>(random_)) / 2147483648.0F;
                lastNoise_ += 0.15F * (white - lastNoise_);
                mix[s] += voice.noise * attackEnd * lastNoise_;
            }
            voice.noise *= decay(0.008F);
        }
        if (level < kSilence) voice = Voice{};
    }
}

void PianoSynth::render(int16_t* samples, size_t count) {
    size_t read = read_.load(std::memory_order_relaxed);
    const size_t written = written_.load(std::memory_order_acquire);
    for (; read != written; ++read) {
        const int event = events_[read % kEvents].load(std::memory_order_relaxed);
        if (event > 0) {
            start(event);
        } else {
            stop(-event, kDamperSeconds);
        }
    }
    read_.store(read, std::memory_order_release);

    const float volume = volume_.load(std::memory_order_relaxed);
    float mix[kBlock];
    while (count > 0) {
        const size_t size = std::min(count, kBlock);
        renderBlock(mix, size);
        for (size_t i = 0; i < size; ++i) {
            gain_ += (volume - gain_) * 0.002F;
            samples[i] = static_cast<int16_t>(limit(mix[i] * 1.4F) * gain_ * kMaxOutput);
        }
        samples += size;
        count -= size;
    }
}
