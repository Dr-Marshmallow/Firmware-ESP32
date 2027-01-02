#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <type_traits>

#include "Hal.h"

/**
 * Partita interrotta, conservata nella memoria permanente così com'è in memoria.
 *
 * `version` va aumentata a ogni modifica dei campi di `State`: le partite salvate prima vengono
 * ignorate invece di essere lette male.
 */
template <typename State>
class SavedGame {
    static_assert(std::is_trivially_copyable_v<State>);

public:
    SavedGame(Hal& hal, const char* key, uint32_t version)
        : hal_(hal), key_(key), version_(version) {}

    /// Restituisce false, senza toccare `state`, se non c'è una partita leggibile.
    bool load(State& state) {
        Bytes bytes;
        uint32_t version = 0;
        if (!hal_.loadBytes(key_, bytes.data(), bytes.size())) return false;
        std::memcpy(&version, bytes.data(), sizeof(version));
        if (version != version_) return false;
        std::memcpy(static_cast<void*>(&state), bytes.data() + sizeof(version), sizeof(State));
        saved_ = bytes;
        return true;
    }

    /// Scrive solo se qualcosa è cambiato.
    void save(const State& state) {
        Bytes bytes;
        std::memcpy(bytes.data(), &version_, sizeof(version_));
        std::memcpy(bytes.data() + sizeof(version_), &state, sizeof(State));
        if (bytes == saved_) return;
        saved_ = bytes;
        hal_.saveBytes(key_, bytes.data(), bytes.size());
    }

private:
    using Bytes = std::array<uint8_t, sizeof(uint32_t) + sizeof(State)>;

    Hal& hal_;
    const char* key_;
    uint32_t version_;
    Bytes saved_{};
};
