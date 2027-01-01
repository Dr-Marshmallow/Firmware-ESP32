#include "Photo.h"

#include <algorithm>
#include <new>

namespace {
/// Le copie si fermano quando sono più piccole di qualunque schermata.
constexpr int kSmallestSide = 200;

/// Media di quattro pixel RGB565.
uint16_t average(uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    // Separando il verde dagli altri colori le somme non si mescolano.
    constexpr uint32_t kGreen = 0x07E0;
    constexpr uint32_t kRedBlue = 0xF81F;
    const uint32_t green = (a & kGreen) + (b & kGreen) + (c & kGreen) + (d & kGreen);
    const uint32_t redBlue = (a & kRedBlue) + (b & kRedBlue) + (c & kRedBlue) + (d & kRedBlue);
    return static_cast<uint16_t>((green >> 2 & kGreen) | (redBlue >> 2 & kRedBlue));
}
}  // namespace

bool Photo::allocate(int width, int height) {
    levels.clear();
    for (;;) {
        Level level;
        level.width = width;
        level.height = height;
        const size_t size = static_cast<size_t>(width) * static_cast<size_t>(height);
        level.pixels.reset(new (std::nothrow) uint16_t[size]());
        if (!level.pixels) {
            levels.clear();
            return false;
        }
        levels.push_back(std::move(level));
        if (std::max(width, height) <= kSmallestSide || std::min(width, height) < 2) return true;
        width /= 2;
        height /= 2;
    }
}

void Photo::buildLevels() {
    for (size_t i = 1; i < levels.size(); ++i) {
        const Level& from = levels[i - 1];
        Level& to = levels[i];
        for (int y = 0; y < to.height; ++y) {
            const uint16_t* above = &from.pixels[static_cast<size_t>(y) * 2 * from.width];
            const uint16_t* below = above + from.width;
            uint16_t* out = &to.pixels[static_cast<size_t>(y) * to.width];
            for (int x = 0; x < to.width; ++x, above += 2, below += 2) {
                out[x] = average(above[0], above[1], below[0], below[1]);
            }
        }
    }
}
