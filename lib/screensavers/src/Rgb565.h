#pragma once

#include <cstdint>

/**
 * Calcoli sui colori RGB565.
 *
 * Un colore "disteso" ha il verde nei 16 bit alti e rosso e blu in quelli bassi:
 * ogni componente ha spazio a sinistra, così una sola moltiplicazione le scala tutte.
 */
namespace rgb565 {
constexpr uint32_t kMask = 0x07E0F81F;

constexpr uint16_t pack(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
}

constexpr uint32_t spread(uint16_t color) { return (color | uint32_t{color} << 16) & kMask; }

constexpr uint16_t join(uint32_t spreadColor) {
    return static_cast<uint16_t>(spreadColor | spreadColor >> 16);
}

/// Scala un colore disteso di `level`/32, con `level` tra 0 e 32.
constexpr uint32_t scale(uint32_t spreadColor, uint32_t level) {
    return (spreadColor * level >> 5) & kMask;
}

/// Media pesata tra due colori distesi: `level` 0 dà `a`, 32 dà `b`.
constexpr uint32_t mix(uint32_t a, uint32_t b, uint32_t level) {
    return ((a * (32 - level) + b * level) >> 5) & kMask;
}

/// Sovrappone un colore disteso a un pixel, con opacità tra 0 e 32.
inline void blend(uint16_t& pixel, uint32_t color, uint32_t opacity) {
    pixel = join(mix(spread(pixel), color, opacity));
}
}  // namespace rgb565
