#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

#include "Clock.h"

/// Immagine a tutto schermo su cui disegna uno screen saver, in formato RGB565.
struct Frame {
    uint16_t* pixels;
    int width;
    int height;
};

/**
 * Classe base di ogni screen saver.
 *
 * L'oggetto esiste solo mentre lo screen saver è visibile. Non usa LVGL né
 * l'hardware: disegna in un'immagine, che l'app porta sullo schermo.
 */
class ScreenSaver {
public:
    virtual ~ScreenSaver() = default;

    /// Data e ora, chiamato prima di ogni disegno; nullptr se non si conoscono.
    virtual void setTime(const LocalTime* time) { (void)time; }

    /**
     * Fa avanzare l'animazione di `elapsedMs` e la disegna.
     *
     * `frame` conserva il disegno precedente, nero la prima volta, e ha sempre le
     * stesse dimensioni. Restituisce false se l'immagine non è cambiata.
     */
    virtual bool draw(const Frame& frame, uint32_t elapsedMs) = 0;
};

/// Voce dell'elenco degli screen saver.
struct ScreenSaverDescriptor {
    const char* name;  ///< Nome mostrato all'utente.
    /// Crea lo screen saver; `seed` cambia a ogni avvio. nullptr se manca memoria.
    std::unique_ptr<ScreenSaver> (*create)(uint32_t seed);
};

/// Funzione di creazione pronta all'uso per ScreenSaverDescriptor::create.
template <typename T>
std::unique_ptr<ScreenSaver> makeScreenSaver(uint32_t seed) {
    return std::unique_ptr<ScreenSaver>(new (std::nothrow) T(seed));
}
