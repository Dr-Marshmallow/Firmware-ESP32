#pragma once

#include <lvgl.h>

#include <memory>

#include "Clock.h"
#include "ScreenSaver.h"

/**
 * Mostra uno screen saver sopra tutta la schermata attuale, che resta com'era.
 *
 * Un tocco lo chiude senza arrivare a ciò che sta sotto.
 */
class SaverPlayer {
public:
    SaverPlayer() = default;
    ~SaverPlayer() { stop(); }
    SaverPlayer(const SaverPlayer&) = delete;
    SaverPlayer& operator=(const SaverPlayer&) = delete;

    /// Avvia lo screen saver in posizione `index`. Restituisce false se manca memoria.
    bool play(size_t index, const Clock& clock);
    void stop();

    /// Disegna il prossimo fotogramma. Senza chiamate l'immagine resta ferma.
    void update(uint32_t nowMs, const Clock& clock);

    bool playing() const { return canvas_ != nullptr; }

private:
    void draw(uint32_t elapsedMs, const Clock& clock);
    static void onEvent(lv_event_t* event);

    lv_obj_t* canvas_ = nullptr;
    std::unique_ptr<uint16_t[]> pixels_;
    Frame frame_{};
    std::unique_ptr<ScreenSaver> saver_;
    uint32_t lastDrawMs_ = 0;
};
