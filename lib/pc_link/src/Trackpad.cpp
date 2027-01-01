#include "Trackpad.h"

#include <algorithm>
#include <cmath>

namespace {
/// Punti del mouse per pixel a dito lento, e quanto crescono con la velocità: piano si è
/// precisi, veloci si attraversa lo schermo.
constexpr float kSlowGain = 1.1f;
constexpr float kGainPerSpeed = 5.0f;
constexpr float kMaxGain = 6.0f;

/// Lo scorrimento si invia a scatti interi: molti programmi ignorano quelli parziali.
constexpr int kWheelNotch = 120;
constexpr float kPixelsPerNotch = 16.0f;

/// Tempi dei filtri. Il touch aggiorna il punto meno spesso di quanto lo si legge e a passi
/// di un pixel: senza filtri il puntatore andrebbe a scatti.
constexpr float kPositionMs = 20.0f;
constexpr float kSpeedMs = 30.0f;

float blend(uint32_t elapsedMs, float timeMs) {
    return 1.0f - std::exp(-static_cast<float>(elapsedMs) / timeMs);
}
}  // namespace

void Trackpad::begin(uint32_t nowMs) {
    touching_ = true;
    count_ = maxCount_ = 0;
    moved_ = false;
    startMs_ = lastMs_ = nowMs;
    moveX_ = moveY_ = scroll_ = 0;
}

void Trackpad::restart(float x, float y) {
    startX_ = x_ = x;
    startY_ = y_ = y;
    speed_ = 0;
}

void Trackpad::track(const Finger (&fingers)[2], int count, uint32_t nowMs) {
    if (count <= 0 || !touching_) return;
    auto x = static_cast<float>(fingers[0].x);
    auto y = static_cast<float>(fingers[0].y);
    if (count == 2) {
        x = (x + static_cast<float>(fingers[1].x)) / 2;
        y = (y + static_cast<float>(fingers[1].y)) / 2;
    }

    const uint32_t elapsed = nowMs - lastMs_;
    lastMs_ = nowMs;
    if (count != count_) {
        // Un dito si è aggiunto o alzato: si riparte da qui, senza salti.
        count_ = count;
        maxCount_ = std::max(maxCount_, count);
        if (count == 2) release();  // Con due dita non si trascina.
        restart(x, y);
        return;
    }
    // Da qui in poi le dita contano per due anche se se ne legge una sola: vicine, il touch le
    // confonde di continuo, e non devono né fermare lo scorrimento né muovere il puntatore.
    const bool two = maxCount_ == 2;

    if (!moved_) {
        // Alzando le dita dopo un tocco una delle due resta appoggiata un istante.
        if (two && count == 1) return;
        if (std::abs(x - startX_) <= kSlop && std::abs(y - startY_) <= kSlop) return;
        // Lo spostamento fatto fin qui serviva a riconoscere il gesto: non si recupera.
        moved_ = true;
        restart(x, y);
        return;
    }
    const float follow = blend(elapsed, kPositionMs);
    const float dx = (x - x_) * follow;
    const float dy = (y - y_) * follow;
    x_ += dx;
    y_ += dy;
    if (two) {
        scroll(dy);
    } else {
        move(dx, dy, elapsed);
    }
}

void Trackpad::end(uint32_t nowMs) {
    if (!touching_) return;
    touching_ = false;
    const bool tap = maxCount_ > 0 && !moved_ && nowMs - startMs_ <= kTapMs;
    release();  // Fine del trascinamento, o del clic precedente.
    if (tap && maxCount_ == 2) {
        press(kTwoFingerTap, true);
        press(kTwoFingerTap, false);
    } else if (tap) {
        press(kOneFingerTap, true);
        held_ = true;
        heldMs_ = repeatMs_ = nowMs;
    }
    flush();
}

void Trackpad::cancel() {
    touching_ = false;
    release();
    flush();
}

void Trackpad::update(uint32_t nowMs) {
    if (!pc_.connected()) {
        // Alla chiusura del collegamento il PC rilascia i pulsanti da solo.
        held_ = false;
        pending_ = 0;
        return;
    }
    if (held_ && !touching_ && nowMs - heldMs_ >= kDragWindowMs) release();
    if (!flush() || !held_ || nowMs - repeatMs_ < kHoldRepeatMs) return;
    if (pc_.pressMouse(kOneFingerTap, true)) repeatMs_ = nowMs;
}

void Trackpad::press(MouseButton button, bool down) {
    if (pending_ == sizeof(presses_) / sizeof(presses_[0])) return;
    presses_[pending_++] = {button, down};
}

void Trackpad::release() {
    if (!held_) return;
    held_ = false;
    press(kOneFingerTap, false);
}

bool Trackpad::flush() {
    size_t sent = 0;
    while (sent < pending_ && pc_.pressMouse(presses_[sent].button, presses_[sent].down)) ++sent;
    std::copy(presses_ + sent, presses_ + pending_, presses_);
    pending_ -= sent;
    return pending_ == 0;
}

void Trackpad::move(float dx, float dy, uint32_t elapsedMs) {
    const float now = std::hypot(dx, dy) / static_cast<float>(std::max<uint32_t>(elapsedMs, 1));
    speed_ += (now - speed_) * blend(elapsedMs, kSpeedMs);
    const float gain = std::min(kSlowGain + speed_ * kGainPerSpeed, kMaxGain);
    moveX_ += dx * gain;
    moveY_ += dy * gain;
    const int x = static_cast<int>(moveX_);
    const int y = static_cast<int>(moveY_);
    // Se il canale è pieno il movimento resta da inviare con il prossimo. Le pressioni in
    // attesa passano prima: un trascinamento deve partire dal punto giusto.
    if ((x == 0 && y == 0) || !flush() || !pc_.moveMouse(x, y)) return;
    moveX_ -= static_cast<float>(x);
    moveY_ -= static_cast<float>(y);
}

void Trackpad::scroll(float dy) {
    // La pagina segue le dita, come su un telefono.
    scroll_ += dy / kPixelsPerNotch;
    const int notches = static_cast<int>(scroll_);
    if (notches == 0 || !flush() || !pc_.scrollMouse(notches * kWheelNotch)) return;
    scroll_ -= static_cast<float>(notches);
}
