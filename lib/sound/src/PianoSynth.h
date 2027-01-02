#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

#include "AudioSource.h"

/**
 * Suono di un pianoforte, generato sommando per ogni nota le sue armoniche.
 *
 * Come nelle corde vere, le armoniche alte si spengono prima, quelle delle note gravi durano di
 * più e sono leggermente crescenti; lasciando il tasto lo smorzatore ferma la nota.
 *
 * press(), release() e setVolume() si chiamano da un task, render() da un altro.
 */
class PianoSynth : public AudioSource {
public:
    /// Note come nel MIDI: 60 è il Do centrale, ogni unità è un semitono.
    static constexpr int kMiddleC = 60;

    explicit PianoSynth(uint32_t sampleRate);

    void press(int note) { send(note); }
    void release(int note) { send(-note); }

    /// Da 0 a 100.
    void setVolume(int percent);

    void render(int16_t* samples, size_t count) override;

private:
    static constexpr size_t kVoices = 8;
    static constexpr size_t kPartials = 10;
    static constexpr size_t kTableBits = 11;
    static constexpr size_t kBlock = 48;  ///< Campioni tra due aggiornamenti dell'ampiezza.
    static constexpr size_t kEvents = 32;

    struct Partial {
        uint32_t phase = 0;
        uint32_t step = 0;
        float level = 0;
        float knee = 0;  ///< Sotto questo livello si spegne più lentamente.
        float fastDecay = 0, slowDecay = 0;
    };
    struct Voice {
        int note = 0;  ///< 0 se libera.
        bool held = false;
        size_t partials = 0;
        float attack = 0;  ///< Da 0 a 1 nei primi istanti.
        float damping = 1;
        float noise = 0;  ///< Colpo del martelletto.
        std::array<Partial, kPartials> partial;
    };

    void send(int event);
    void start(int note);
    void stop(int note, float seconds);
    void renderBlock(float* mix, size_t count);
    /// Fattore che in un blocco porta a 1/e in `seconds`.
    float decay(float seconds) const;
    static float loudness(const Voice& voice);

    float rate_;
    std::array<float, 1 << kTableBits> sine_;
    std::array<Voice, kVoices> voices_;
    std::atomic<float> volume_{1};
    float gain_ = 0;  ///< Raggiunge volume_ gradualmente, senza scatti.
    uint32_t random_ = 1;
    float lastNoise_ = 0;

    // Coda con un solo scrittore e un solo lettore.
    std::array<std::atomic<int>, kEvents> events_{};
    std::atomic<size_t> written_{0};
    std::atomic<size_t> read_{0};
};
