#pragma once

#include <lvgl.h>

#include <memory>
#include <optional>

#include "App.h"
#include "AppContext.h"
#include "Skin.h"

/// Impostazioni della scheda: luminosità, orientamento, stile e riposo, calibrazione e prova del tocco,
/// informazioni di sistema.
class SettingsApp : public App {
public:
    explicit SettingsApp(AppContext& context) : context_(context), settings_(context.settings) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override;
    bool onBack() override;
    bool keepsAwake() const override {
        return calibration_.has_value() || (page_ && page_->keepsAwake());
    }

private:
    void showSettings();
    void clearPage();
    void showBrightness();
    void showRotation();
    void startCalibration();
    void endCalibration(const char* message);
    void showTarget(const char* message);

    static void onSliderChanged(lv_event_t* event);
    static void onRotationClicked(lv_event_t* event);
    static void onCalibrateClicked(lv_event_t* event);
    static void onPageClicked(lv_event_t* event);
    static void onTouched(lv_event_t* event);

    AppContext& context_;
    Settings& settings_;
    lv_obj_t* parent_ = nullptr;
    std::unique_ptr<App> page_;  ///< Pagina aperta sopra le impostazioni, se c'è.
    AppFactory nextPage_ = nullptr;  ///< Pagina da aprire al prossimo onTick().
    ui::Style style_ = ui::Style::Classic;  ///< Quello in uso all'apertura.
    ui::Slider brightness_;
    lv_obj_t* rotations_[4]{};
    lv_obj_t* toolsTitle_ = nullptr;  ///< Mostra anche l'esito della calibrazione.

    std::optional<TouchCalibration> calibration_;
    lv_obj_t* overlay_ = nullptr;  ///< Copre tutto lo schermo durante la calibrazione.
    lv_obj_t* target_ = nullptr;
    lv_obj_t* hint_ = nullptr;
    uint32_t lastTouchMs_ = 0;
};
