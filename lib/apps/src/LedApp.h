#pragma once

#include <lvgl.h>

#include "App.h"
#include "AppContext.h"

/// Colore e intensità del LED RGB della scheda, che resta acceso anche ad app chiusa.
class LedApp : public App {
public:
    explicit LedApp(AppContext& context) : settings_(context.settings) {}

    void onStart(lv_obj_t* parent) override;
    void onStop() override;

private:
    lv_obj_t* createSlider(lv_obj_t* parent, const char* name, int32_t min, int32_t max,
                           int32_t value);
    void show();

    static void onPowerClicked(lv_event_t* event);
    static void onSliderChanged(lv_event_t* event);

    Settings& settings_;
    lv_grad_dsc_t rainbow_{};
    lv_obj_t* swatch_ = nullptr;
    lv_obj_t* power_ = nullptr;
    lv_obj_t* hue_ = nullptr;
    lv_obj_t* saturation_ = nullptr;
    lv_obj_t* intensity_ = nullptr;
    lv_obj_t* intensityLabel_ = nullptr;
};
