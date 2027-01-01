#pragma once

#include <cstddef>
#include <cstdint>

#include "PcLink.h"

/**
 * Traduce le dita appoggiate in movimenti e clic del mouse del PC, come un trackpad.
 *
 * Un dito muove il puntatore, due scorrono la pagina. Un tocco breve vale un clic; toccando
 * di nuovo subito dopo e muovendo il dito si trascina.
 *
 * Il pulsante resta premuto per kDragWindowMs dopo un tocco: se intanto il dito torna, il
 * trascinamento è la continuazione dello stesso clic e non un doppio clic.
 */
class Trackpad {
public:
    struct Finger {
        int x, y;
    };

    /// Pulsante premuto toccando con un dito, che serve anche a trascinare, e con due.
    static constexpr MouseButton kOneFingerTap = MouseButton::Left;
    static constexpr MouseButton kTwoFingerTap = MouseButton::Right;

    /// Sotto questa distanza, in pixel, è un tocco e non un movimento.
    static constexpr int kSlop = 6;
    static constexpr uint32_t kTapMs = 300;
    static constexpr uint32_t kDragWindowMs = 250;
    /// Il PC rilascia da solo un pulsante che la scheda non conferma: vedi il protocollo.
    static constexpr uint32_t kHoldRepeatMs = 500;

    explicit Trackpad(PcLink& pc) : pc_(pc) {}

    /// Le dita hanno toccato lo schermo.
    void begin(uint32_t nowMs);

    /// Posizione attuale delle dita, `count` al massimo due. Va chiamato a ogni lettura.
    void track(const Finger (&fingers)[2], int count, uint32_t nowMs);

    /// Tutte le dita si sono alzate.
    void end(uint32_t nowMs);

    /// Le dita appoggiate sono state riconosciute come due.
    bool twoFingers() const { return touching_ && maxCount_ == 2; }

    /// Il tocco è stato interrotto, o il trackpad si chiude: rilascia il pulsante.
    void cancel();

    /// Va chiamato di continuo, anche senza dita: rilascia il pulsante dopo un tocco e
    /// rimanda ciò che il canale pieno non ha accettato.
    void update(uint32_t nowMs);

private:
    struct Press {
        MouseButton button;
        bool down;
    };

    void restart(float x, float y);
    void move(float dx, float dy, uint32_t elapsedMs);
    void scroll(float dy);
    void press(MouseButton button, bool down);
    void release();
    bool flush();

    PcLink& pc_;
    bool touching_ = false;
    int count_ = 0;
    int maxCount_ = 0;
    float startX_ = 0, startY_ = 0;  ///< Del dito, o del punto medio tra i due.
    float x_ = 0, y_ = 0;            ///< Posizione filtrata, che segue il dito senza salti.
    float speed_ = 0;                ///< Filtrata, in pixel al millisecondo.
    bool moved_ = false;
    uint32_t startMs_ = 0;
    uint32_t lastMs_ = 0;
    /// Parte non ancora inviata: i messaggi contengono solo numeri interi.
    float moveX_ = 0, moveY_ = 0, scroll_ = 0;

    bool held_ = false;  ///< kOneFingerTap è premuto, o lo sarà dopo flush().
    uint32_t heldMs_ = 0;    ///< Quando si è alzato il dito dopo il tocco.
    uint32_t repeatMs_ = 0;
    Press presses_[8]{};  ///< Pressioni da inviare, in ordine.
    size_t pending_ = 0;
};
