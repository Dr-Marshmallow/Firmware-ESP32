#pragma once

#include <lvgl.h>

#include "App.h"
#include "AppContext.h"

/// Impostazioni della scheda: per ora la luminosità dello schermo.
class SettingsApp : public App {
public:
    explicit SettingsApp(AppContext& context) : settings_(context.settings) {}

    void onStart(lv_obj_t* parent) override;
    void onStop() override;

private:
    void showBrightness();
    static void onSliderChanged(lv_event_t* event);

    Settings& settings_;
    lv_obj_t* label_ = nullptr;
};
