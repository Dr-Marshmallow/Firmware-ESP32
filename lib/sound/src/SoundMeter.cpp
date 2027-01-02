#include "SoundMeter.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace {
constexpr double kPi = 3.14159265358979323846;

// Frequenze della curva A, norma IEC 61672-1: quattro tagli in basso e due in alto.
constexpr double kLowCuts[] = {20.598997, 20.598997, 107.65265, 737.86223};
constexpr double kHighCut = 12194.217;
constexpr double kReference = 1000;  ///< Qui la curva A non cambia il livello.
}  // namespace

SoundMeter::SoundMeter(float fullScaleLevel) {
    // Trasformazione bilineare. Solo filtri a un polo: con i numeri a 32 bit quelli più
    // complessi, a frequenze così basse, perderebbero precisione.
    const double k = 2.0 * kSampleRate;
    size_t next = 0;
    for (const double cut : kLowCuts) {
        const double w = 2 * kPi * cut;
        const auto b = static_cast<float>(k / (k + w));
        filters_[next++] = {b, -b, static_cast<float>((w - k) / (w + k))};
    }
    while (next < filters_.size()) {
        const double w = 2 * kPi * kHighCut;
        const auto b = static_cast<float>(w / (k + w));
        filters_[next++] = {b, b, static_cast<float>((w - k) / (w + k))};
    }

    const std::complex<double> delay = std::polar(1.0, -2 * kPi * kReference / kSampleRate);
    double gain = 1;
    for (const Filter& filter : filters_) {
        gain *= std::abs((static_cast<double>(filter.b0) + static_cast<double>(filter.b1) * delay) /
                         (1.0 + static_cast<double>(filter.a1) * delay));
    }
    // Una sinusoide al massimo ha valore quadratico medio 1/2.
    offset_ = fullScaleLevel + static_cast<float>(10 * std::log10(2.0) - 20 * std::log10(gain));
}

void SoundMeter::add(const int32_t* samples, size_t count) {
    constexpr float kScale = 1.0F / 2147483648.0F;
    for (size_t i = 0; i < count; ++i) {
        float value = static_cast<float>(samples[i]) * kScale;
        for (Filter& filter : filters_) value = filter.run(value);
        sum_ += static_cast<double>(value * value);
        if (++samples_ == kBlockSamples) endBlock();
    }
}

void SoundMeter::endBlock() {
    const double meanSquare = sum_ / kBlockSamples;
    sum_ = 0;
    samples_ = 0;
    if (skipped_ < kSkippedBlocks) {
        ++skipped_;
        return;
    }
    current_ = toLevel(meanSquare);
    ++currentRevision_;

    // Si fa la media dell'energia, non dei decibel: i suoni brevi e forti contano.
    second_ += meanSquare / kBlocksPerSecond;
    if (++blocks_ < kBlocksPerSecond) return;
    history_[historyNext_] = toLevel(second_);
    historyNext_ = (historyNext_ + 1) % kHistorySeconds;
    historySize_ = std::min(historySize_ + 1, kHistorySeconds);
    ++historyRevision_;
    second_ = 0;
    blocks_ = 0;
}

float SoundMeter::toLevel(double meanSquare) const {
    const double level = 10 * std::log10(std::max(meanSquare, 1e-20)) + offset_;
    return std::max(static_cast<float>(level), kMinLevel);
}

float SoundMeter::history(size_t index) const {
    return history_[(historyNext_ + kHistorySeconds - historySize_ + index) % kHistorySeconds];
}

float SoundMeter::historyPeak(size_t group, size_t seconds) const {
    if (historySize_ == 0) return 0;
    // I confini si contano dall'inizio della misura, non dall'ultimo secondo.
    const size_t current = (historyRevision_ - 1) % seconds + 1;
    const size_t newest = group == 0 ? 0 : current + (group - 1) * seconds;
    const size_t end = std::min(current + group * seconds, historySize_);
    float peak = 0;
    for (size_t age = newest; age < end; ++age) {
        peak = std::max(peak, history(historySize_ - 1 - age));
    }
    return peak;
}
