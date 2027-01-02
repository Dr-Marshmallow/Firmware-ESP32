#pragma once

#include <driver/i2s_std.h>

#include <cstddef>
#include <cstdint>

/**
 * Codec audio ES8311, usato dal microfono e dall'altoparlante, uno alla volta.
 *
 * È sullo stesso bus I2C del touch: queste funzioni vanno chiamate dal task principale, che è
 * l'unico a usarlo.
 */
namespace codec {
struct Register {
    uint8_t address, value;
};

bool write(const Register& item);

template <size_t N>
bool writeAll(const Register (&items)[N]) {
    for (const Register& item : items) {
        if (!write(item)) return false;
    }
    return true;
}

/// Collegamento I2S a 48 kHz, un canale, campioni nella parte alta di 32 bit.
i2s_std_config_t i2sConfig(int dataOut, int dataIn);

/// Riavvia il codec e ne imposta gli orologi. L'I2S deve essere già attivo.
bool begin();
}  // namespace codec
