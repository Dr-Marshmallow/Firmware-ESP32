#include "LedLight.h"

#include <algorithm>
#include <cmath>

Rgb LedLight::color() const {
    const float chroma = saturation / 100.0f;
    const auto channel = [&](int offset) {
        // Distanza dalla tinta piena di questa componente: fino a 60 gradi vale il massimo.
        const int angle = std::abs((hue + offset) % 360 - 180);
        const float pure = std::clamp((angle - 60) / 60.0f, 0.0f, 1.0f);
        return static_cast<uint8_t>(std::lround(255 * (1 - chroma * (1 - pure))));
    };
    return {channel(0), channel(240), channel(120)};
}

Rgb LedLight::output() const {
    if (!on) return {0, 0, 0};
    const float level = std::pow(intensity / 100.0f, 1.5f);
    const auto power = [level](uint8_t value) {
        // Arrotondando per eccesso una componente accesa non si spegne mai del tutto.
        return static_cast<uint8_t>(std::ceil(255 * level * std::pow(value / 255.0f, 2.2f) - 0.01f));
    };
    const Rgb shown = color();
    return {power(shown.red), power(shown.green), power(shown.blue)};
}

int32_t LedLight::pack() const {
    return (on ? 1 : 0) | hue << 1 | saturation << 10 | intensity << 17;
}

LedLight LedLight::unpack(int32_t packed) {
    LedLight light;
    light.on = packed & 1;
    light.hue = static_cast<int16_t>(std::min<int32_t>(packed >> 1 & 0x1FF, kMaxHue));
    light.saturation = static_cast<int8_t>(std::min<int32_t>(packed >> 10 & 0x7F, 100));
    light.intensity =
        static_cast<int8_t>(std::clamp<int32_t>(packed >> 17 & 0x7F, kMinIntensity, 100));
    return light;
}
