#pragma once

#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "Display.h"
#include "Hal.h"
#include "Microphone.h"
#include "Speaker.h"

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
    bool loadBytes(const char* key, void* data, size_t size) override;
    void saveBytes(const char* key, const void* data, size_t size) override;
    void saveInt(const char* key, int32_t value) override;
    int touches(TouchPoint (&points)[2]) override;
    void runInBackground(std::function<void()> job) override;
    const char* openSdCard() override;
    void closeSdCard() override;
    bool startMicrophone() override { return microphone_.begin(); }
    void stopMicrophone() override { microphone_.end(); }
    size_t readMicrophone(int32_t* samples, size_t count) override {
        return microphone_.read(samples, count);
    }
    bool startSpeaker(AudioSource& source) override { return speaker_.begin(source); }
    void stopSpeaker() override { speaker_.end(); }

private:
    Display& display_;
    Microphone microphone_;
    Speaker speaker_;
    Preferences preferences_;
    QueueHandle_t jobs_ = nullptr;  ///< Creata al primo lavoro in sottofondo.
};
