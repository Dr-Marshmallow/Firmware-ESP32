#pragma once

#include <algorithm>
#include <cstring>
#include <deque>
#include <map>
#include <string>

#include "Hal.h"

/// Hal simulato: ricorda ciò che riceve, così i test lo possono controllare.
class FakeHal : public Hal {
public:
    void setBrightness(uint8_t percent) override { brightness = percent; }

    void setRotation(uint8_t quarterTurns) override { rotation = quarterTurns; }

    void setTouchCorrection(const TouchCorrection& value) override { touchCorrection = value; }

    void setLed(const Rgb& power) override { led = power; }

    SystemStatus systemStatus() override {
        return {"v0.1.0", "ESP32-S3", 240,     16 * 1024 * 1024, 214 * 1024, 320 * 1024, 8100 * 1024,
                8192 * 1024, 4125, 3725};
    }

    int32_t loadInt(const char* key, int32_t fallback) override {
        const auto it = stored.find(key);
        return it == stored.end() ? fallback : it->second;
    }

    void saveInt(const char* key, int32_t value) override {
        stored[key] = value;
        ++saves;
    }

    bool loadBytes(const char* key, void* data, size_t size) override {
        const auto it = blocks.find(key);
        if (it == blocks.end() || it->second.size() != size) return false;
        std::memcpy(data, it->second.data(), size);
        return true;
    }

    void saveBytes(const char* key, const void* data, size_t size) override {
        blocks[key].assign(static_cast<const char*>(data), size);
    }

    int touches(TouchPoint (&)[2]) override { return 0; }

    /// Il lavoro è già finito al ritorno: i test non devono aspettare.
    void runInBackground(std::function<void()> job) override { job(); }

    const char* openSdCard() override { return sdCard; }
    void closeSdCard() override {}

    bool startMicrophone() override {
        microphoneOn = microphoneWorks;
        return microphoneWorks;
    }
    void stopMicrophone() override { microphoneOn = false; }
    size_t readMicrophone(int32_t* samples, size_t count) override {
        count = std::min(count, sound.size());
        std::copy_n(sound.begin(), count, samples);
        sound.erase(sound.begin(), sound.begin() + static_cast<std::ptrdiff_t>(count));
        return count;
    }

    bool startSpeaker(AudioSource& source) override {
        speaker = speakerWorks ? &source : nullptr;
        return speakerWorks;
    }
    void stopSpeaker() override { speaker = nullptr; }

    bool speakerWorks = true;
    AudioSource* speaker = nullptr;  ///< Il suono in riproduzione.
    bool microphoneWorks = true;
    bool microphoneOn = false;
    std::deque<int32_t> sound;  ///< Campioni che il microfono deve ancora consegnare.
    const char* sdCard = nullptr;  ///< Cartella usata come scheda SD.
    std::map<std::string, int32_t> stored;
    std::map<std::string, std::string> blocks;
    int brightness = -1;
    int rotation = -1;
    int saves = 0;
    TouchCorrection touchCorrection;
    Rgb led{1, 2, 3};
};
