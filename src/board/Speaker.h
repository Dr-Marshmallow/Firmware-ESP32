#pragma once

#include <driver/i2s_std.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <atomic>

#include "AudioSource.h"

/**
 * Altoparlante della scheda, pilotato attraverso il codec audio ES8311 e l'amplificatore.
 *
 * begin() ed end() vanno chiamati dal task principale, vedi Codec.h. I campioni li chiede al
 * suono un task dedicato, così la riproduzione non si interrompe mentre l'interfaccia disegna.
 */
class Speaker {
public:
    bool begin(AudioSource& source);

    /// Al ritorno il suono non è più in uso.
    void end();

private:
    void play();

    i2s_chan_handle_t channel_ = nullptr;
    AudioSource* source_ = nullptr;
    std::atomic<bool> playing_{false};
    SemaphoreHandle_t stopped_ = nullptr;
    bool taskRunning_ = false;
};
