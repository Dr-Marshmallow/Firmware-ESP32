#pragma once

#include <driver/i2s_std.h>

#include <cstddef>
#include <cstdint>

/**
 * Microfono della scheda, letto attraverso il codec audio ES8311.
 *
 * Il codec è sullo stesso bus I2C del touch: begin() ed end() vanno chiamati dal task principale,
 * che è l'unico a usarlo.
 */
class Microphone {
public:
    bool begin();
    void end();

    /// Copia i campioni già arrivati, senza aspettarne altri.
    size_t read(int32_t* samples, size_t count);

private:
    i2s_chan_handle_t channel_ = nullptr;
};
