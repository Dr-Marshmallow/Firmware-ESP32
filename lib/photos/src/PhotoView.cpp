#include "PhotoView.h"

#include <algorithm>
#include <cstring>

namespace {
/// Mescola due colori RGB565 distribuiti su 32 bit. `weight` va da 0 a 32.
constexpr uint32_t kSpread = 0x07E0F81F;
uint32_t spread(uint16_t color) { return (color | static_cast<uint32_t>(color) << 16) & kSpread; }
uint32_t mix(uint32_t a, uint32_t b, uint32_t weight) {
    return ((a * (32 - weight) + b * weight) >> 5) & kSpread;
}
}  // namespace

void PhotoView::setViewport(int width, int height) {
    viewWidth_ = width;
    viewHeight_ = height;
}

void PhotoView::setPhoto(int width, int height) {
    width_ = width;
    height_ = height;
    fitZoom_ = std::min(static_cast<float>(viewWidth_) / static_cast<float>(width),
                        static_cast<float>(viewHeight_) / static_cast<float>(height));
    // Almeno quattro volte, e comunque fino a vedere bene i singoli pixel.
    maxZoom_ = std::max(fitZoom_ * 4, 2.0F);
    fit();
}

void PhotoView::fit() {
    zoom_ = fitZoom_;
    keepInside();
}

void PhotoView::zoomBy(float factor, float x, float y) {
    const float before = zoom_;
    zoom_ = std::clamp(zoom_ * factor, fitZoom_, maxZoom_);
    const float dx = x - static_cast<float>(viewWidth_) / 2;
    const float dy = y - static_cast<float>(viewHeight_) / 2;
    centerX_ += dx / before - dx / zoom_;
    centerY_ += dy / before - dy / zoom_;
    keepInside();
}

void PhotoView::moveBy(float dx, float dy) {
    centerX_ -= dx / zoom_;
    centerY_ -= dy / zoom_;
    keepInside();
}

void PhotoView::keepInside() {
    const auto limit = [this](float center, int size, int view) {
        const float half = static_cast<float>(view) / 2 / zoom_;
        const auto length = static_cast<float>(size);
        return length <= half * 2 ? length / 2 : std::clamp(center, half, length - half);
    };
    centerX_ = limit(centerX_, width_, viewWidth_);
    centerY_ = limit(centerY_, height_, viewHeight_);
}

void PhotoView::draw(const Photo& photo, uint16_t* out, int shift) const {
    // Sceglie la copia più piccola che ha ancora abbastanza dettaglio.
    size_t chosen = 0;
    float scale = 1;  // Pixel della foto per ogni pixel della copia.
    while (chosen + 1 < photo.levels.size() && zoom_ * scale * 2 <= 1) {
        ++chosen;
        scale *= 2;
    }
    const Photo::Level& level = photo.levels[chosen];
    const float step = 1 / (zoom_ * scale);
    const float left = centerX_ / scale - (static_cast<float>(viewWidth_) / 2 - 0.5F) * step;
    const float top = centerY_ / scale - (static_cast<float>(viewHeight_) / 2 - 0.5F) * step;

    // Coordinate con 16 bit di parte frazionaria: niente calcoli in virgola mobile per pixel.
    // I lati della foto sono limitati dal decodificatore, quindi bastano 32 bit.
    const auto fixed = [](float value) { return static_cast<int32_t>(value * 65536); };
    const int32_t stepFixed = fixed(step);
    const int32_t limitX = static_cast<int32_t>(level.width) << 16;
    const int32_t limitY = static_cast<int32_t>(level.height) << 16;
    const int32_t startX = fixed(left) - stepFixed * shift;
    const int lastX = level.width - 1;
    const int lastY = level.height - 1;
    constexpr int32_t kHalf = 0x8000;

    // Colonne dello schermo coperte dalla foto.
    int first = 0;
    while (first < viewWidth_ && startX + first * stepFixed < 0) ++first;
    int end = viewWidth_;
    while (end > first && startX + (end - 1) * stepFixed >= limitX) --end;

    for (int y = 0; y < viewHeight_; ++y) {
        uint16_t* row = out + static_cast<size_t>(y) * viewWidth_;
        const int32_t sourceY = fixed(top) + y * stepFixed;
        if (sourceY < 0 || sourceY >= limitY) {
            std::memset(row, 0, static_cast<size_t>(viewWidth_) * sizeof(uint16_t));
            continue;
        }
        std::fill(row, row + first, uint16_t{0});
        std::fill(row + end, row + viewWidth_, uint16_t{0});

        const int32_t fromY = std::max<int32_t>(sourceY - kHalf, 0);
        const int y0 = fromY >> 16;
        const uint32_t weightY = static_cast<uint32_t>(fromY >> 11) & 31;
        const uint16_t* above = &level.pixels[static_cast<size_t>(y0) * level.width];
        const uint16_t* below =
            &level.pixels[static_cast<size_t>(std::min(y0 + 1, lastY)) * level.width];
        for (int x = first; x < end; ++x) {
            const int32_t fromX = std::max<int32_t>(startX + x * stepFixed - kHalf, 0);
            const int x0 = fromX >> 16;
            const int x1 = std::min(x0 + 1, lastX);
            const uint32_t weightX = static_cast<uint32_t>(fromX >> 11) & 31;
            const uint32_t color = mix(mix(spread(above[x0]), spread(above[x1]), weightX),
                                       mix(spread(below[x0]), spread(below[x1]), weightX),
                                       weightY);
            row[x] = static_cast<uint16_t>(color | color >> 16);
        }
    }
}
