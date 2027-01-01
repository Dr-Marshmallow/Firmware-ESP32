#pragma once

#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "Display.h"
#include "Hal.h"

/// Implementazione di Hal per la scheda reale.
class DeviceHal : public Hal {
public:
    explicit DeviceHal(Display& display) : display_(display) {}

    /// Apre la memoria permanente. Restituisce false in caso di errore.
    bool begin();

    void setBrightness(uint8_t percent) override;
    void setRotation(uint8_t quarterTurns) override;
    void setTouchCorrection(const TouchCorrection& correction) override;
    void setLed(const Rgb& power) override;
    SystemStatus systemStatus() override;
    int32_t loadInt(const char* key, int32_t fallback) override;
    void saveInt(const char* key, int32_t value) override;
    int touches(TouchPoint (&points)[2]) override;
    void runInBackground(std::function<void()> job) override;
    const char* openSdCard() override;
    void closeSdCard() override;

private:
    Display& display_;
    Preferences preferences_;
    QueueHandle_t jobs_ = nullptr;  ///< Creata al primo lavoro in sottofondo.
};
