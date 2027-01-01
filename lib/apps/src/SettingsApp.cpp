#include "SettingsApp.h"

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
}

void SettingsApp::onStop() {
    // Si salva una volta sola all'uscita, non a ogni movimento del cursore.
    settings_.saveBrightness();
}

void SettingsApp::showBrightness() {
    lv_label_set_text_fmt(label_, "Luminosità: %d%%", settings_.brightness());
}

void SettingsApp::onSliderChanged(lv_event_t* event) {
    auto* self = static_cast<SettingsApp*>(lv_event_get_user_data(event));
    self->settings_.previewBrightness(lv_slider_get_value(lv_event_get_target_obj(event)));
    self->showBrightness();
}
