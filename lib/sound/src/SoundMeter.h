#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

/**
 * Fonometro: dai campioni del microfono ricava i decibel, pesati come l'orecchio umano (curva A).
 *
 * I valori partono dalla sensibilità dichiarata dal costruttore del microfono: senza una taratura
 * con uno strumento vero sono indicativi.
 */
class SoundMeter {
public:
    static constexpr uint32_t kSampleRate = 48000;
    static constexpr size_t kHistorySeconds = 180;
    /// Sotto questo livello si misurerebbe il rumore del microfono stesso.
    static constexpr float kMinLevel = 30;

    /// `fullScaleLevel`: decibel del suono che porta i campioni al valore massimo.
    explicit SoundMeter(float fullScaleLevel);

    /// Aggiunge campioni a 32 bit.
    void add(const int32_t* samples, size_t count);

    /// Livello dell'ultimo quarto di secondo. Vale solo se ready().
    float current() const { return current_; }
    bool ready() const { return currentRevision_ != 0; }

    /// Secondi misurati, al massimo kHistorySeconds.
    size_t historySize() const { return historySize_; }
    /// Livello medio di un secondo: 0 è il più vecchio.
    float history(size_t index) const;

    /// Livello più alto di un gruppo di `seconds` secondi consecutivi: 0 è quello in corso, che
    /// può ancora crescere. I gruppi completi non cambiano più, scorrono soltanto.
    /// Restituisce 0 se il gruppo non c'è.
    float historyPeak(size_t group, size_t seconds) const;

    /// Aumentano a ogni nuovo valore di current() e di history().
    uint32_t currentRevision() const { return currentRevision_; }
    uint32_t historyRevision() const { return historyRevision_; }

private:
    static constexpr size_t kBlocksPerSecond = 4;
    static constexpr uint32_t kBlockSamples = kSampleRate / kBlocksPerSecond;
    /// Il primo mezzo secondo contiene il disturbo dell'accensione.
    static constexpr size_t kSkippedBlocks = 2;

    /// Filtro con un solo polo.
    struct Filter {
        float b0, b1, a1;
        float state = 0;
        float run(float x) {
            const float y = b0 * x + state;
            state = b1 * x - a1 * y;
            return y;
        }
    };

    void endBlock();
    float toLevel(double meanSquare) const;

    std::array<Filter, 6> filters_;
    float offset_;
    double sum_ = 0;
    uint32_t samples_ = 0;
    size_t skipped_ = 0;
    double second_ = 0;  ///< Energia media dei quarti di questo secondo.
    size_t blocks_ = 0;

    float current_ = 0;
    std::array<float, kHistorySeconds> history_{};
    size_t historyNext_ = 0;
    size_t historySize_ = 0;
    uint32_t currentRevision_ = 0;
    uint32_t historyRevision_ = 0;
};
