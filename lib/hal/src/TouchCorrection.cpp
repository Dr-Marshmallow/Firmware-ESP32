#include "TouchCorrection.h"

#include <algorithm>
#include <cstdlib>

namespace {
/// Differenza ammessa tra due tocchi vicini allo stesso bordo.
constexpr int kMaxDisagreement = 20;

int corrected(int value, int first, int last, int size) {
    constexpr int kMargin = TouchCorrection::kMargin;
    const int span = size - 2 * kMargin;
    const int correction = first + (last - first) * (value - kMargin) / span;
    return std::clamp(value + correction, 0, size - 1);
}
}  // namespace

void TouchCorrection::apply(int& x, int& y, int width, int height) const {
    x = corrected(x, left, right, width);
    y = corrected(y, top, bottom, height);
}

int32_t TouchCorrection::pack() const {
    const auto byte = [](int8_t value) { return static_cast<uint32_t>(static_cast<uint8_t>(value)); };
    return static_cast<int32_t>(byte(left) | byte(right) << 8 | byte(top) << 16 |
                                byte(bottom) << 24);
}

TouchCorrection TouchCorrection::unpack(int32_t packed) {
    const auto bits = static_cast<uint32_t>(packed);
    const auto value = [bits](int shift) {
        return static_cast<int8_t>(std::clamp<int>(static_cast<int8_t>(bits >> shift & 0xFF),
                                                   -kMax, kMax));
    };
    return {value(0), value(8), value(16), value(24)};
}

TouchCalibration::Point TouchCalibration::target() const {
    constexpr int kMargin = TouchCorrection::kMargin;
    const bool right = index_ == 1 || index_ == 2;
    const bool bottom = index_ >= 2;
    return {right ? width_ - 1 - kMargin : kMargin, bottom ? height_ - 1 - kMargin : kMargin};
}

bool TouchCalibration::add(Point read) {
    if (finished()) return true;
    const Point wanted = target();
    const Point error = {wanted.x - read.x, wanted.y - read.y};
    if (std::abs(error.x) > TouchCorrection::kMax || std::abs(error.y) > TouchCorrection::kMax) {
        index_ = 0;
        return false;
    }
    errors_[index_++] = error;
    if (!finished()) return true;

    // Ogni bordo ha due bersagli: se concordano se ne fa la media.
    const auto agree = [](int a, int b) { return std::abs(a - b) <= kMaxDisagreement; };
    const auto mean = [](int a, int b) { return static_cast<int8_t>((a + b) / 2); };
    const Point &tl = errors_[0], &tr = errors_[1], &br = errors_[2], &bl = errors_[3];
    if (!agree(tl.x, bl.x) || !agree(tr.x, br.x) || !agree(tl.y, tr.y) || !agree(bl.y, br.y)) {
        index_ = 0;
        return false;
    }
    result_ = {mean(tl.x, bl.x), mean(tr.x, br.x), mean(tl.y, tr.y), mean(bl.y, br.y)};
    return true;
}
