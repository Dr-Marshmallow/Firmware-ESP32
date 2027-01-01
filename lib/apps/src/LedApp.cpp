#include "LedApp.h"

#include "UiLayout.h"

namespace {
lv_color_t toLvgl(const Rgb& color) { return lv_color_make(color.red, color.green, color.blue); }

lv_obj_t* createRow(lv_obj_t* parent, lv_flex_flow_t flow, int32_t gap) {
    lv_obj_t* row = lv_obj_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, flow);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_gap(row, gap, 0);
    return row;
}
}  // namespace

void LedApp::onStart(lv_obj_t* parent) {
    const LedLight& light = settings_.led();
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(parent, 10, 0);

    lv_obj_t* top = createRow(parent, LV_FLEX_FLOW_ROW, 10);
    swatch_ = lv_obj_create(top);
    lv_obj_remove_style_all(swatch_);
    lv_obj_set_flex_grow(swatch_, 1);
    lv_obj_set_height(swatch_, 40);
    lv_obj_set_style_radius(swatch_, 8, 0);
    lv_obj_set_style_bg_opa(swatch_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(swatch_, 1, 0);
    lv_obj_set_style_border_color(swatch_, lv_palette_main(LV_PALETTE_GREY), 0);

    power_ = lv_button_create(top);
    lv_obj_set_size(power_, 110, 40);
    lv_obj_set_style_bg_color(power_, lv_palette_darken(LV_PALETTE_BLUE_GREY, 3), 0);
    lv_obj_set_style_bg_color(power_, lv_palette_main(LV_PALETTE_BLUE), LV_STATE_CHECKED);
    lv_obj_add_event_cb(power_, onPowerClicked, LV_EVENT_CLICKED, this);
    lv_obj_center(lv_label_create(power_));

    hue_ = createSlider(parent, "Colore", 0, LedLight::kMaxHue, light.hue);
    saturation_ = createSlider(parent, "Saturazione", 0, 100, light.saturation);
    intensity_ = createSlider(parent, "", LedLight::kMinIntensity, 100, light.intensity);
    intensityLabel_ = lv_obj_get_child(lv_obj_get_parent(intensity_), 0);

    // Le barre mostrano ciò che si sceglie in ogni punto.
    constexpr int kStops = 7;
    lv_color_t colors[kStops];
    for (int i = 0; i < kStops; ++i) {
        LedLight pure;
        pure.hue = static_cast<int16_t>(i * 60 % 360);
        colors[i] = toLvgl(pure.color());
    }
    lv_grad_init_stops(&rainbow_, colors, nullptr, nullptr, kStops);
    lv_grad_horizontal_init(&rainbow_);
    lv_obj_set_style_bg_grad(hue_, &rainbow_, 0);
    lv_obj_set_style_bg_color(saturation_, lv_color_white(), 0);
    lv_obj_set_style_bg_color(intensity_, lv_color_black(), 0);
    show();
}

void LedApp::onStop() {
    // Si salva una volta sola all'uscita, non a ogni movimento dei cursori.
    settings_.saveLed();
}

lv_obj_t* LedApp::createSlider(lv_obj_t* parent, const char* name, int32_t min, int32_t max,
                               int32_t value) {
    // In orizzontale il nome sta accanto alla barra, in verticale sopra.
    const bool landscape = ui::isLandscape();
    lv_obj_t* row = createRow(parent, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_ROW_WRAP, 4);
    lv_obj_t* label = lv_label_create(row);
    lv_label_set_text(label, name);
    lv_obj_set_width(label, landscape ? 112 : lv_pct(100));

    constexpr int32_t kHeight = 36;
    lv_obj_t* slider = lv_slider_create(row);
    lv_obj_set_height(slider, kHeight);
    if (landscape) {
        lv_obj_set_flex_grow(slider, 1);
    } else {
        lv_obj_set_width(slider, lv_pct(100));
    }
    lv_slider_set_range(slider, min, max);
    lv_slider_set_value(slider, value, LV_ANIM_OFF);
    // Il cursore è un anello che resta dentro la barra anche agli estremi.
    lv_obj_set_style_radius(slider, kHeight / 2, 0);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_grad_dir(slider, LV_GRAD_DIR_HOR, 0);
    lv_obj_set_style_border_width(slider, 1, 0);
    lv_obj_set_style_border_color(slider, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_style_pad_hor(slider, kHeight / 2, 0);
    lv_obj_set_style_bg_opa(slider, LV_OPA_TRANSP, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(slider, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, -2, LV_PART_KNOB);
    lv_obj_set_style_border_width(slider, 4, LV_PART_KNOB);
    lv_obj_set_style_border_color(slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_border_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_outline_width(slider, 1, LV_PART_KNOB);
    lv_obj_set_style_outline_color(slider, lv_color_black(), LV_PART_KNOB);
    lv_obj_set_style_outline_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_add_event_cb(slider, onSliderChanged, LV_EVENT_VALUE_CHANGED, this);
    return slider;
}

void LedApp::show() {
    const LedLight& light = settings_.led();
    LedLight pure = light;
    pure.saturation = 100;
    const lv_color_t color = toLvgl(light.color());
    lv_obj_set_style_bg_grad_color(saturation_, toLvgl(pure.color()), 0);
    lv_obj_set_style_bg_grad_color(intensity_, color, 0);
    lv_label_set_text_fmt(intensityLabel_, "Intensità: %d%%", light.intensity);
    lv_obj_set_style_bg_color(swatch_, light.on ? color : lv_color_black(), 0);
    lv_obj_set_state(power_, LV_STATE_CHECKED, light.on);
    lv_label_set_text(lv_obj_get_child(power_, 0), light.on ? "Spegni" : "Accendi");
}

void LedApp::onPowerClicked(lv_event_t* event) {
    auto* self = static_cast<LedApp*>(lv_event_get_user_data(event));
    LedLight light = self->settings_.led();
    light.on = !light.on;
    self->settings_.previewLed(light);
    self->show();
}

void LedApp::onSliderChanged(lv_event_t* event) {
    auto* self = static_cast<LedApp*>(lv_event_get_user_data(event));
    LedLight light;
    light.on = true;  // Chi regola la luce vuole vederla.
    light.hue = static_cast<int16_t>(lv_slider_get_value(self->hue_));
    light.saturation = static_cast<int8_t>(lv_slider_get_value(self->saturation_));
    light.intensity = static_cast<int8_t>(lv_slider_get_value(self->intensity_));
    self->settings_.previewLed(light);
    self->show();
}
