#include "Settings.h"

namespace {
constexpr char kBrightnessKey[] = "brightness";
constexpr char kRotationKey[] = "rotation";
constexpr char kStyleKey[] = "style";
constexpr char kLedKey[] = "led";
constexpr char kRestKey[] = "rest";

/// Ultima calibrazione fatta, usata nelle rotazioni che non ne hanno una propria.
constexpr char kTouchKey[] = "touch";

/// Calibrazione di una rotazione.
const char* touchKey(uint8_t rotation) {
    static constexpr const char* kKeys[] = {"touch-0", "touch-1", "touch-2", "touch-3"};
    return kKeys[rotation & 3];
}
}  // namespace

int32_t Rest::pack() const {
    return waitMinutes | saver << 8 | offMinutes << 16 | (overMonitor ? 1 << 24 : 0);
}

Rest Rest::unpack(int32_t packed) {
    return {static_cast<uint8_t>(packed), static_cast<uint8_t>(packed >> 8),
            static_cast<uint8_t>(packed >> 16), (packed >> 24 & 1) != 0};
}

void Settings::begin() {
    previewBrightness(hal_.loadInt(kBrightnessKey, kDefaultBrightness));
    savedBrightness_ = brightness_;
    rotation_ = static_cast<uint8_t>(hal_.loadInt(kRotationKey, 0) & 3);
    hal_.setRotation(rotation_);
    restoreTouchCorrection();
    style_ = static_cast<uint8_t>(hal_.loadInt(kStyleKey, 0));
    // Anche se è spento: dopo un riavvio il LED mostra ancora l'ultimo colore ricevuto.
    previewLed(LedLight::unpack(hal_.loadInt(kLedKey, LedLight{}.pack())));
    savedLed_ = led_;
    rest_ = Rest::unpack(hal_.loadInt(kRestKey, 0));
}

void Settings::saveRest(const Rest& rest) {
    if (rest.pack() == rest_.pack()) return;
    rest_ = rest;
    hal_.saveInt(kRestKey, rest_.pack());
}

void Settings::setRotation(uint8_t quarterTurns) {
    if (quarterTurns == rotation_) return;
    rotation_ = quarterTurns & 3;
    hal_.setRotation(rotation_);
    restoreTouchCorrection();
    hal_.saveInt(kRotationKey, rotation_);
}

void Settings::saveStyle(uint8_t style) {
    if (style == style_) return;
    style_ = style;
    hal_.saveInt(kStyleKey, style_);
}

void Settings::restoreTouchCorrection() {
    const int32_t common = hal_.loadInt(kTouchKey, 0);
    hal_.setTouchCorrection(TouchCorrection::unpack(hal_.loadInt(touchKey(rotation_), common)));
}

void Settings::saveTouchCorrection(const TouchCorrection& correction) {
    hal_.saveInt(kTouchKey, correction.pack());
    hal_.saveInt(touchKey(rotation_), correction.pack());
    hal_.setTouchCorrection(correction);
}

void Settings::previewBrightness(int32_t percent) {
    if (percent < kMinBrightness) percent = kMinBrightness;
    if (percent > kMaxBrightness) percent = kMaxBrightness;
    brightness_ = static_cast<uint8_t>(percent);
    hal_.setBrightness(brightness_);
}

void Settings::saveBrightness() {
    if (brightness_ == savedBrightness_) return;
    hal_.saveInt(kBrightnessKey, brightness_);
    savedBrightness_ = brightness_;
}

void Settings::previewLed(const LedLight& light) {
    led_ = light;
    hal_.setLed(led_.output());
}

void Settings::saveLed() {
    if (led_ == savedLed_) return;
    hal_.saveInt(kLedKey, led_.pack());
    savedLed_ = led_;
}
