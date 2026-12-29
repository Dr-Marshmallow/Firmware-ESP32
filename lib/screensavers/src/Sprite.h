#pragma once

#include <cstdint>

/// Immagine RGB565 con trasparenza. Il bordo di un pixel è sempre trasparente.
struct Sprite {
    int16_t width;
    int16_t height;
    const uint16_t* pixels;
    const uint8_t* alpha;
};
