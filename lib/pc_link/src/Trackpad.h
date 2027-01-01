#pragma once

#include <cstdint>

#include "PcLink.h"

/**
 * Traduce le dita appoggiate in movimenti e clic del mouse del PC, come un trackpad.
 *
 * Un dito muove il puntatore, due scorrono la pagina. Un tocco breve vale un clic.
 */
class Trackpad {
public:
    struct Finger {
        int x, y;
    };

    /// Pulsante premuto toccando con un dito e con due.
    static constexpr MouseButton kOneFingerTap = MouseButton::Left;
    static constexpr MouseButton kTwoFingerTap = MouseButton::Right;

    /// Sotto questa distanza, in pixel, è un tocco e non un movimento.
    static constexpr int kSlop = 6;
    static constexpr uint32_t kTapMs = 300;

    explicit Trackpad(PcLink& pc) : pc_(pc) {}

    /// Le dita hanno toccato lo schermo.
    void begin(uint32_t nowMs);

    /// Posizione attuale delle dita, `count` al massimo due. Va chiamato a ogni lettura.
    void track(const Finger (&fingers)[2], int count, uint32_t nowMs);

    /// Tutte le dita si sono alzate.
    void end(uint32_t nowMs);

private:
    void move(float dx, float dy, uint32_t elapsedMs);
    void scroll(float dy);

    PcLink& pc_;
    int count_ = 0;
    int maxCount_ = 0;
    Finger start_{}, last_{};  ///< Del dito, o del punto medio tra i due.
    bool moved_ = false;
    uint32_t startMs_ = 0;
    uint32_t lastMs_ = 0;
    /// Parte non ancora inviata: i messaggi contengono solo numeri interi.
    float moveX_ = 0, moveY_ = 0, scroll_ = 0;
};
