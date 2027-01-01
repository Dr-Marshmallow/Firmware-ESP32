#pragma once

#include <lvgl.h>

#include <memory>

#include "App.h"
#include "AppContext.h"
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

private:
    void createChart(lv_obj_t* parent, int32_t width, int32_t height);
    void showLevel();
    void showHistory();

    Hal& hal_;
    std::unique_ptr<SoundMeter> meter_;
    lv_obj_t* level_ = nullptr;
    lv_obj_t* unit_ = nullptr;
    lv_obj_t* description_ = nullptr;
    lv_obj_t* summary_ = nullptr;
    lv_obj_t* chart_ = nullptr;
    lv_chart_series_t* series_ = nullptr;
    uint32_t currentRevision_ = 0;
    uint32_t historyRevision_ = 0;
};
