#include "Trackpad.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace {
/// Punti del mouse per pixel a dito lento, e quanto crescono con la velocità: piano si è
/// precisi, veloci si attraversa lo schermo.
constexpr float kSlowGain = 1.2f;
constexpr float kGainPerSpeed = 5.0f;
constexpr float kMaxGain = 5.0f;

/// Unità della rotellina per pixel: uno scatto ne vale 120.
constexpr float kScrollPerPixel = 4.0f;
}  // namespace

void Trackpad::begin(uint32_t nowMs) {
    count_ = maxCount_ = 0;
    moved_ = false;
    startMs_ = lastMs_ = nowMs;
    moveX_ = moveY_ = scroll_ = 0;
}

void Trackpad::track(const Finger (&fingers)[2], int count, uint32_t nowMs) {
    if (count <= 0) return;
    Finger at = fingers[0];
    if (count == 2) at = {(at.x + fingers[1].x) / 2, (at.y + fingers[1].y) / 2};

    const uint32_t elapsed = nowMs - lastMs_;
    lastMs_ = nowMs;
    if (count != count_) {
        // Un dito si è aggiunto o alzato: si riparte da qui, senza salti.
        count_ = count;
        maxCount_ = std::max(maxCount_, count);
        start_ = last_ = at;
        return;
    }
    const int dx = at.x - last_.x;
    const int dy = at.y - last_.y;
    last_ = at;
    // Alzando due dita una delle due resta appoggiata un istante: non deve muovere nulla.
    if (count < maxCount_) return;

    if (!moved_) {
        if (std::abs(at.x - start_.x) <= kSlop && std::abs(at.y - start_.y) <= kSlop) return;
        moved_ = true;
    }
    if (count == 2) {
        scroll(static_cast<float>(dy));
    } else {
        move(static_cast<float>(dx), static_cast<float>(dy), elapsed);
    }
}

void Trackpad::end(uint32_t nowMs) {
    if (maxCount_ == 0 || moved_ || nowMs - startMs_ > kTapMs) return;
    pc_.click(maxCount_ == 2 ? kTwoFingerTap : kOneFingerTap);
}

void Trackpad::move(float dx, float dy, uint32_t elapsedMs) {
    const float speed = std::hypot(dx, dy) / static_cast<float>(std::max<uint32_t>(elapsedMs, 1));
    const float gain = std::min(kSlowGain + speed * kGainPerSpeed, kMaxGain);
    moveX_ += dx * gain;
    moveY_ += dy * gain;
    const int x = static_cast<int>(moveX_);
    const int y = static_cast<int>(moveY_);
    // Se il canale è pieno il movimento resta da inviare con il prossimo.
    if ((x == 0 && y == 0) || !pc_.moveMouse(x, y)) return;
    moveX_ -= static_cast<float>(x);
    moveY_ -= static_cast<float>(y);
}

void Trackpad::scroll(float dy) {
    // La pagina segue le dita, come su un telefono.
    scroll_ += dy * kScrollPerPixel;
    const int amount = static_cast<int>(scroll_);
    if (amount == 0 || !pc_.scrollMouse(amount)) return;
    scroll_ -= static_cast<float>(amount);
}
