#pragma once

#include <cstdint>

/**
 * Correzione del tocco, in pixel dello schermo così come è ruotato.
 *
 * I valori si sommano al punto letto: `left` vale a kMargin pixel dal bordo sinistro,
 * `right` alla stessa distanza dal destro, e tra i due la correzione cambia gradualmente.
 * Lo stesso vale in verticale.
 */
struct TouchCorrection {
    static constexpr int kMargin = 30;
    /// Oltre questa soglia non è un'imprecisione, ma un tocco nel posto sbagliato.
    static constexpr int kMax = 50;

    int8_t left = 0, right = 0, top = 0, bottom = 0;

    /// Corregge un punto e lo tiene dentro lo schermo.
    void apply(int& x, int& y, int width, int height) const;

    /// Forma compatta, per la memoria permanente. Zero significa nessuna correzione.
    int32_t pack() const;
    static TouchCorrection unpack(int32_t packed);
};

/// Ricava la correzione da quattro tocchi, uno per angolo.
class TouchCalibration {
public:
    static constexpr int kPoints = 4;

    struct Point {
        int x, y;
    };

    TouchCalibration(int width, int height) : width_(width), height_(height) {}

    /// Punto da toccare: in alto a sinistra, poi in senso orario.
    Point target() const;
    int index() const { return index_; }
    bool finished() const { return index_ == kPoints; }

    /// Registra il punto letto per il bersaglio attuale. Restituisce false, e si ricomincia
    /// da capo, se i tocchi sono troppo lontani dai bersagli o in disaccordo tra loro.
    bool add(Point read);

    TouchCorrection result() const { return result_; }

private:
    int width_, height_;
    int index_ = 0;
    Point errors_[kPoints]{};
    TouchCorrection result_;
};
