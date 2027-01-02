#pragma once

#include <lvgl.h>

#include <memory>

#include "App.h"
#include "AppContext.h"
#include "Skin.h"
#include "SoundMeter.h"

/**
 * Fonometro: livello attuale e grafico degli ultimi tre minuti.
 *
 * Il microfono è acceso solo mentre l'app è aperta, e dei suoni resta soltanto il livello.
 */
class SoundMeterApp : public App {
public:
    explicit SoundMeterApp(AppContext& context) : hal_(context.hal) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override;
    bool keepsAwake() const override { return true; }

private:
    void addAxes();
    void drawPlot(lv_layer_t* layer) const;
    void showLevel();
    void showHistory();

    Hal& hal_;
    std::unique_ptr<SoundMeter> meter_;
    ui::SoundView view_;
    uint32_t currentRevision_ = 0;
    uint32_t historyRevision_ = 0;
};
