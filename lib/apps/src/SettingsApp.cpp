#include "SettingsApp.h"

namespace {
constexpr int32_t kTargetSize = 41;
/// Senza tocchi per questo tempo la calibrazione si annulla.
constexpr uint32_t kGiveUpMs = 20000;

/// Mirino: due linee e un punto al centro.
lv_obj_t* createTarget(lv_obj_t* parent) {
    lv_obj_t* target = lv_obj_create(parent);
    lv_obj_remove_style_all(target);
    lv_obj_set_size(target, kTargetSize, kTargetSize);
    lv_obj_set_clickable(target, false);
    const auto addPart = [target](int32_t width, int32_t height, lv_color_t color) {
        lv_obj_t* part = lv_obj_create(target);
        lv_obj_remove_style_all(part);
        lv_obj_set_size(part, width, height);
        lv_obj_set_style_bg_color(part, color, 0);
        lv_obj_set_style_bg_opa(part, LV_OPA_COVER, 0);
        lv_obj_set_clickable(part, false);
        lv_obj_center(part);
    };
    addPart(kTargetSize, 1, lv_color_white());
    addPart(1, kTargetSize, lv_color_white());
    addPart(7, 7, lv_palette_main(LV_PALETTE_RED));
    return target;
}
}  // namespace

void SettingsApp::onStart(lv_obj_t* parent) {
    label_ = lv_label_create(parent);
    lv_obj_align(label_, LV_ALIGN_TOP_LEFT, 0, 10);
    showBrightness();

    lv_obj_t* slider = lv_slider_create(parent);
    lv_slider_set_range(slider, Settings::kMinBrightness, Settings::kMaxBrightness);
    lv_slider_set_value(slider, settings_.brightness(), LV_ANIM_OFF);
    lv_obj_set_width(slider, lv_pct(86));
    lv_obj_align(slider, LV_ALIGN_TOP_MID, 0, 45);
    lv_obj_add_event_cb(slider, onSliderChanged, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* calibrate = lv_button_create(parent);
    lv_obj_set_size(calibrate, lv_pct(100), 48);
    lv_obj_align(calibrate, LV_ALIGN_TOP_MID, 0, 80);
    lv_obj_set_style_bg_color(calibrate, lv_palette_darken(LV_PALETTE_BLUE_GREY, 3), 0);
    lv_obj_add_event_cb(calibrate, onCalibrateClicked, LV_EVENT_CLICKED, this);
    lv_obj_t* text = lv_label_create(calibrate);
    lv_label_set_text(text, "Calibra il tocco");
    lv_obj_center(text);

    result_ = lv_label_create(parent);
    lv_obj_set_width(result_, lv_pct(100));
    lv_obj_align(result_, LV_ALIGN_TOP_LEFT, 0, 136);
    lv_label_set_text(result_, "Basta una volta per tutte le rotazioni. Se in una il tocco non è preciso, ripetila lì.");
}

void SettingsApp::onTick(uint32_t) {
    if (calibration_ && lv_tick_get() - lastTouchMs_ >= kGiveUpMs) {
        settings_.restoreTouchCorrection();
        endCalibration("Calibrazione annullata.");
    }
}

void SettingsApp::onStop() {
    if (calibration_) settings_.restoreTouchCorrection();
    // Si salva una volta sola all'uscita, non a ogni movimento del cursore.
    settings_.saveBrightness();
}

void SettingsApp::showBrightness() {
    lv_label_set_text_fmt(label_, "Luminosità: %d%%", settings_.brightness());
}

// --- Calibrazione ------------------------------------------------------------------------

void SettingsApp::startCalibration() {
    if (calibration_) return;
    lv_obj_t* screen = lv_obj_get_screen(result_);
    const int32_t width = lv_obj_get_width(screen);
    const int32_t height = lv_obj_get_height(screen);
    calibration_.emplace(width, height);
    lastTouchMs_ = lv_tick_get();
    settings_.suspendTouchCorrection();

    overlay_ = lv_obj_create(screen);
    lv_obj_remove_style_all(overlay_);
    lv_obj_set_ignore_layout(overlay_, true);
    lv_obj_set_pos(overlay_, 0, 0);
    lv_obj_set_size(overlay_, width, height);
    lv_obj_set_style_bg_color(overlay_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(overlay_, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(overlay_, false);
    lv_obj_add_event_cb(overlay_, onTouched, LV_EVENT_RELEASED, this);

    hint_ = lv_label_create(overlay_);
    lv_obj_set_width(hint_, 200);
    lv_obj_set_style_text_align(hint_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(hint_);
    target_ = createTarget(overlay_);
    showTarget("Tocca il centro del mirino come fai di solito.");
}

void SettingsApp::showTarget(const char* message) {
    const TouchCalibration::Point at = calibration_->target();
    lv_obj_set_pos(target_, at.x - kTargetSize / 2, at.y - kTargetSize / 2);
    lv_label_set_text_fmt(hint_, "%s\n\n%d di %d", message, calibration_->index() + 1,
                          TouchCalibration::kPoints);
}

void SettingsApp::endCalibration(const char* message) {
    calibration_.reset();
    lv_obj_delete_async(overlay_);  // Può essere l'oggetto che ha generato l'evento.
    overlay_ = nullptr;
    lv_label_set_text(result_, message);
}

// --- Eventi ------------------------------------------------------------------------------

void SettingsApp::onSliderChanged(lv_event_t* event) {
    auto* self = static_cast<SettingsApp*>(lv_event_get_user_data(event));
    self->settings_.previewBrightness(lv_slider_get_value(lv_event_get_target_obj(event)));
    self->showBrightness();
}

void SettingsApp::onCalibrateClicked(lv_event_t* event) {
    static_cast<SettingsApp*>(lv_event_get_user_data(event))->startCalibration();
}

void SettingsApp::onTouched(lv_event_t* event) {
    auto* self = static_cast<SettingsApp*>(lv_event_get_user_data(event));
    if (!self->calibration_) return;
    self->lastTouchMs_ = lv_tick_get();
    lv_point_t point;
    lv_indev_get_point(lv_indev_active(), &point);
    if (!self->calibration_->add({point.x, point.y})) {
        self->showTarget("Tocchi troppo diversi: ricominciamo. Tocca il centro del mirino.");
    } else if (!self->calibration_->finished()) {
        self->showTarget("Tocca il centro del mirino come fai di solito.");
    } else {
        const TouchCorrection correction = self->calibration_->result();
        self->settings_.saveTouchCorrection(correction);
        self->endCalibration("");
        lv_label_set_text_fmt(self->result_,
                              "Calibrazione salvata.\n"
                              "Orizzontale: %d / %d   Verticale: %d / %d",
                              correction.left, correction.right, correction.top,
                              correction.bottom);
    }
}
