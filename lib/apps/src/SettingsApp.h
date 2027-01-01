#pragma once

#include <lvgl.h>

#include <array>
#include <optional>

#include "App.h"
#include "AppContext.h"

/// Impostazioni della scheda: luminosità e orientamento dello schermo, calibrazione del tocco.
class SettingsApp : public App {
public:
    explicit SettingsApp(AppContext& context) : settings_(context.settings) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override;

private:
    void showBrightness();
    void showRotation();
    void startCalibration();
    void endCalibration(const char* message);
    void showTarget(const char* message);

    static void onSliderChanged(lv_event_t* event);
    static void onRotationClicked(lv_event_t* event);
    static void onCalibrateClicked(lv_event_t* event);
    static void onTouched(lv_event_t* event);

    Settings& settings_;
    lv_obj_t* label_ = nullptr;
    std::array<lv_obj_t*, 4> rotations_{};
    lv_obj_t* result_ = nullptr;

    std::optional<TouchCalibration> calibration_;
    lv_obj_t* overlay_ = nullptr;  ///< Copre tutto lo schermo durante la calibrazione.
    lv_obj_t* target_ = nullptr;
    lv_obj_t* hint_ = nullptr;
    uint32_t lastTouchMs_ = 0;
};
