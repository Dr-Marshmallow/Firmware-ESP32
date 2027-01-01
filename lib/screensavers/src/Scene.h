#pragma once

#include <cstddef>
#include <cstdint>

#include "ScreenSaver.h"

/**
 * Parte visibile di una scena più larga dello schermo.
 *
 * Gli sfondi sono immagini di 320x320. Le coordinate sono quelle dello schermo in
 * verticale, che ne mostra i 240 pixel centrali: l'immagine va quindi da -40 a 280.
 * In orizzontale si vede tutta la larghezza e si taglia la parte alta.
 */
struct Scene {
    static constexpr int kCenterX = 120;
    static constexpr int kBottom = 320;

    explicit Scene(const Frame& frame)
        : pixels(frame.pixels),
          width(frame.width),
          left(kCenterX - frame.width / 2),
          right(left + frame.width),
          top(kBottom - frame.height),
          bottom(kBottom) {}

    uint16_t* at(int x, int y) const {
        return pixels + static_cast<ptrdiff_t>(y - top) * width + (x - left);
    }

    uint16_t* pixels;
    int width;  ///< Anche la distanza in memoria tra una riga e la successiva.
    int left, right, top, bottom;
};
