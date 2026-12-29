#pragma once

#include <cmath>
#include <cstdint>

constexpr float kPi = 3.14159265f;

/// Soglie tra 0 e 7 da sommare prima di arrotondare: nascondono i gradini delle sfumature.
constexpr uint8_t kDither[4][4] = {{0, 4, 1, 5}, {6, 2, 7, 3}, {1, 5, 0, 4}, {7, 3, 6, 2}};

/// Oscillazione tra -1 e 1. Il tempo resta intero, così non perde precisione nei giorni.
inline float wave(uint32_t clockMs, uint32_t periodMs, float phase) {
    const float turn = static_cast<float>(clockMs % periodMs) / static_cast<float>(periodMs);
    return std::sin(turn * 2 * kPi + phase);
}
