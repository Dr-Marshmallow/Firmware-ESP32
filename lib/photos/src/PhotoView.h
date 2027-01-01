#pragma once

#include <cstdint>

#include "Photo.h"

/// Parte della foto visibile sullo schermo: ingrandimento, posizione e disegno.
class PhotoView {
public:
    void setViewport(int width, int height);

    /// Mostra per intero una foto di queste dimensioni.
    void setPhoto(int width, int height);

    void fit();
    bool zoomed() const { return zoom_ > fitZoom_ * 1.02F; }

    /// Pixel dello schermo per ogni pixel della foto.
    float zoom() const { return zoom_; }

    /// Ingrandisce di `factor` volte tenendo fermo il punto (x, y) dello schermo.
    void zoomBy(float factor, float x, float y);

    /// Sposta la foto di tanti pixel dello schermo, senza superarne i bordi.
    void moveBy(float dx, float dy);

    /// Disegna in `out`, grande quanto lo schermo. `shift` sposta la foto di lato, anche
    /// oltre i bordi, mentre la si trascina per cambiarla.
    void draw(const Photo& photo, uint16_t* out, int shift = 0) const;

private:
    void keepInside();

    int viewWidth_ = 1, viewHeight_ = 1;
    int width_ = 1, height_ = 1;
    float fitZoom_ = 1, maxZoom_ = 1, zoom_ = 1;
    float centerX_ = 0, centerY_ = 0;  ///< Punto della foto al centro dello schermo.
};
