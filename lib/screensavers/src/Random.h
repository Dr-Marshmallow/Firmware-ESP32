#pragma once

#include <cstdint>

/// Generatore pseudocasuale piccolo e veloce (xorshift32).
class Random {
public:
    explicit Random(uint32_t seed) : state_(seed * 2654435761U ^ 0x9E3779B9U) {
        if (state_ == 0) state_ = 1;
    }

    uint32_t next() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return state_;
    }

    /// Numero reale tra `low` e `high`.
    float range(float low, float high) {
        return low + (high - low) * static_cast<float>(next() >> 8) / 16777216.0f;
    }

private:
    uint32_t state_;
};
