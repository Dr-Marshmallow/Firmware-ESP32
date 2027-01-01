#include "Settings.h"

namespace {
constexpr char kBrightnessKey[] = "brightness";
constexpr char kRotationKey[] = "rotation";
}

void Settings::begin() {
    previewBrightness(hal_.loadInt(kBrightnessKey, kDefaultBrightness));
    savedBrightness_ = brightness_;
    rotation_ = static_cast<uint8_t>(hal_.loadInt(kRotationKey, 0) & 3);
    hal_.setRotation(rotation_);
}

void Settings::rotate() {
    rotation_ = (rotation_ + 1) & 3;
    hal_.setRotation(rotation_);
    hal_.saveInt(kRotationKey, rotation_);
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
