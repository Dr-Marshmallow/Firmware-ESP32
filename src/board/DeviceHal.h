#pragma once

#include <Preferences.h>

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
    SystemStatus systemStatus() override;
    int32_t loadInt(const char* key, int32_t fallback) override;
    void saveInt(const char* key, int32_t value) override;

private:
    Display& display_;
    Preferences preferences_;
};
