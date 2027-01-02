// Fonometro: livelli, curva A e storia, con suoni generati dal test. Pianoforte: suono delle note.

#include <unity.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "PianoSynth.h"
#include "SoundMeter.h"

namespace {
constexpr float kFullScale = 120;

/// Sinusoide con ampiezza in decibel rispetto al massimo.
void play(SoundMeter& meter, double frequency, double level, double seconds) {
    const double amplitude = std::pow(10, level / 20) * 2147483000.0;
    std::vector<int32_t> samples(static_cast<size_t>(seconds * SoundMeter::kSampleRate));
    for (size_t i = 0; i < samples.size(); ++i) {
        samples[i] = static_cast<int32_t>(
            amplitude * std::sin(6.283185307179586 * frequency * static_cast<double>(i) /
                                 SoundMeter::kSampleRate));
    }
    meter.add(samples.data(), samples.size());
}

float levelAt(double frequency, double level) {
    SoundMeter meter(kFullScale);
    play(meter, frequency, level, 2);
    return meter.current();
}

void test_level_of_a_reference_tone() {
    TEST_ASSERT_FLOAT_WITHIN(0.1F, 120, levelAt(1000, 0));
    TEST_ASSERT_FLOAT_WITHIN(0.1F, 94, levelAt(1000, -26));
    TEST_ASSERT_FLOAT_WITHIN(0.2F, 40, levelAt(1000, -80));
    TEST_ASSERT_EQUAL_FLOAT(SoundMeter::kMinLevel, levelAt(1000, -110));
}

void test_a_weighting_matches_the_standard() {
    // Valori della norma IEC 61672-1.
    TEST_ASSERT_FLOAT_WITHIN(0.3F, 100 - 26.2F, levelAt(63, -20));
    TEST_ASSERT_FLOAT_WITHIN(0.3F, 100 - 16.1F, levelAt(125, -20));
    TEST_ASSERT_FLOAT_WITHIN(0.3F, 100 - 3.2F, levelAt(500, -20));
    TEST_ASSERT_FLOAT_WITHIN(0.3F, 100 + 1.2F, levelAt(2000, -20));
    TEST_ASSERT_FLOAT_WITHIN(0.5F, 100 + 1.0F, levelAt(4000, -20));
    TEST_ASSERT_FLOAT_WITHIN(1.5F, 100 - 1.1F, levelAt(8000, -20));
}

void test_history_keeps_the_last_three_minutes() {
    SoundMeter meter(kFullScale);
    play(meter, 1000, -60, 0.5);  // Disturbo iniziale: non conta.
    TEST_ASSERT_FALSE(meter.ready());
    TEST_ASSERT_EQUAL(0, meter.historySize());
    play(meter, 1000, -60, 2);
    TEST_ASSERT_TRUE(meter.ready());
    TEST_ASSERT_EQUAL(2, meter.historySize());
    TEST_ASSERT_FLOAT_WITHIN(0.5F, 60, meter.history(0));
    for (int i = 0; i < 181; ++i) play(meter, 1000, i < 180 ? -40 : -30, 1);
    TEST_ASSERT_EQUAL(183, meter.historyRevision());
    TEST_ASSERT_EQUAL(SoundMeter::kHistorySeconds, meter.historySize());
    TEST_ASSERT_FLOAT_WITHIN(0.5F, 80, meter.history(0));
    TEST_ASSERT_FLOAT_WITHIN(0.5F, 90, meter.history(SoundMeter::kHistorySeconds - 1));
}

void test_completed_groups_never_change() {
    SoundMeter meter(kFullScale);
    play(meter, 1000, -60, 0.5);
    TEST_ASSERT_EQUAL_FLOAT(0, meter.historyPeak(0, 5));
    std::vector<float> previous;
    for (size_t second = 0; second < 200; ++second) {
        play(meter, 1000, -60 + static_cast<double>(second * 7 % 31), 1);
        std::vector<float> peaks;
        for (size_t group = 0; group < 36; ++group) {
            const float peak = meter.historyPeak(group, 5);
            if (peak == 0) break;
            peaks.push_back(peak);
        }
        TEST_ASSERT_EQUAL(std::min<size_t>(second / 5 + 1, 36), peaks.size());
        // Ogni cinque secondi le barre scorrono di un posto; negli altri cambia solo la prima.
        const size_t shift = second % 5 == 0 ? 1 : 0;
        for (size_t group = 1; group < peaks.size(); ++group) {
            TEST_ASSERT_EQUAL_FLOAT(previous[group - shift], peaks[group]);
        }
        previous = peaks;
    }
}
}  // namespace

std::vector<int16_t> play(PianoSynth& synth, double seconds) {
    std::vector<int16_t> samples(static_cast<size_t>(seconds * 48000 / 240) * 240);
    // A blocchi, come sulla scheda.
    for (size_t i = 0; i < samples.size(); i += 240) synth.render(samples.data() + i, 240);
    return samples;
}

double rms(const std::vector<int16_t>& samples) {
    double sum = 0;
    for (const int16_t sample : samples) sum += static_cast<double>(sample) * sample;
    return std::sqrt(sum / static_cast<double>(samples.size()));
}

/// Ampiezza della componente a `frequency`.
double tone(const std::vector<int16_t>& samples, double frequency) {
    double real = 0;
    double imaginary = 0;
    for (size_t i = 0; i < samples.size(); ++i) {
        const double angle = 2 * 3.14159265358979 * frequency * static_cast<double>(i) / 48000;
        real += samples[i] * std::cos(angle);
        imaginary += samples[i] * std::sin(angle);
    }
    return 2 * std::hypot(real, imaginary) / static_cast<double>(samples.size());
}

void test_piano_notes_have_the_right_pitch() {
    for (const int note : {36, 48, 60, 69, 84, 96}) {
        PianoSynth synth(48000);
        synth.press(note);
        play(synth, 0.05);
        const auto samples = play(synth, 0.5);
        const double frequency = 440 * std::pow(2, (note - 69) / 12.0);
        const double level = tone(samples, frequency);
        TEST_ASSERT_GREATER_THAN(500, static_cast<int>(level));
        // Più forte dei semitoni vicini.
        TEST_ASSERT_TRUE(level > 4 * tone(samples, frequency * 1.0595));
        TEST_ASSERT_TRUE(level > 4 * tone(samples, frequency / 1.0595));
    }
}

void test_piano_notes_fade_and_stop_on_release() {
    PianoSynth synth(48000);
    TEST_ASSERT_TRUE(rms(play(synth, 0.1)) == 0);
    synth.press(60);
    const double start = rms(play(synth, 0.2));
    play(synth, 0.8);
    const double later = rms(play(synth, 0.2));
    TEST_ASSERT_TRUE(later < start * 0.7);
    TEST_ASSERT_TRUE(later > start * 0.1);
    synth.release(60);
    play(synth, 0.8);
    TEST_ASSERT_TRUE(rms(play(synth, 0.1)) < 2);
}

void test_piano_volume_and_many_notes_stay_in_range() {
    PianoSynth quiet(48000);
    quiet.setVolume(0);
    play(quiet, 0.2);
    quiet.press(60);
    TEST_ASSERT_TRUE(rms(play(quiet, 0.2)) < 2);

    PianoSynth synth(48000);
    // Più note delle voci disponibili, e più comandi di quelli che la coda contiene.
    for (int note = 48; note < 100; ++note) synth.press(note);
    const auto samples = play(synth, 0.5);
    TEST_ASSERT_TRUE(rms(samples) > 1000);
    int jump = 0;
    for (size_t i = 1; i < samples.size(); ++i) {
        jump = std::max(jump, std::abs(samples[i] - samples[i - 1]));
    }
    TEST_ASSERT_LESS_THAN(30000, jump);  // Nessun traboccamento.
}

void setUp() {}
void tearDown() {}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_level_of_a_reference_tone);
    RUN_TEST(test_a_weighting_matches_the_standard);
    RUN_TEST(test_history_keeps_the_last_three_minutes);
    RUN_TEST(test_completed_groups_never_change);
    RUN_TEST(test_piano_notes_have_the_right_pitch);
    RUN_TEST(test_piano_notes_fade_and_stop_on_release);
    RUN_TEST(test_piano_volume_and_many_notes_stay_in_range);
    return UNITY_END();
}
