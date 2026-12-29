#include "Settings.h"

namespace {
constexpr char kBrightnessKey[] = "brightness";
}

void Settings::begin() {
    previewBrightness(hal_.loadInt(kBrightnessKey, kDefaultBrightness));
    savedBrightness_ = brightness_;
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
