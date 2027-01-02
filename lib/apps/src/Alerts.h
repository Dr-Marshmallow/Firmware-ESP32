#pragma once

#include <lvgl.h>

#include "AppContext.h"

/**
 * Avvisi di Claude Code: una fascia sopra qualsiasi schermata e il LED che lampeggia.
 *
 * Restano finché non si tocca la fascia, ma non oltre kMaxMs, o kDoneMs se Claude ha finito. Poi
 * torna la luce scelta nell'app LED.
 */
class Alerts {
public:
    static constexpr uint32_t kMaxMs = 10 * 60 * 1000;
    static constexpr uint32_t kDoneMs = 60 * 1000;
    static constexpr uint32_t kBlinkMs = 500;

    explicit Alerts(AppContext& context)
        : hal_(context.hal), settings_(context.settings), pc_(context.pc) {}

    void update(uint32_t nowMs);

    bool visible() const { return banner_ != nullptr; }

private:
    void show(uint32_t nowMs);
    void hide();

    static void onTouched(lv_event_t* event);

    Hal& hal_;
    Settings& settings_;
    PcLink& pc_;
    lv_obj_t* banner_ = nullptr;
    bool touched_ = false;
    bool waiting_ = false;  ///< Claude aspetta l'utente; altrimenti ha finito.
    bool lit_ = false;
    uint32_t revision_ = 0;
    uint32_t startMs_ = 0;
};
