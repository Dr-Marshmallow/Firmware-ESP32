#include "SettingsApp.h"

#include "DisplayTestApp.h"
#include "SystemInfoApp.h"
#include "UiLayout.h"

namespace {
constexpr int32_t kTargetSize = 41;
/// Senza tocchi per questo tempo la calibrazione si annulla.
constexpr uint32_t kGiveUpMs = 20000;

/// Nell'ordine delle rotazioni, a quarti di giro.
constexpr const char* kRotationNames[] = {"Verticale", "Orizzontale", "Vert. capovolto",
                                          "Orizz. capovolto"};

/// Gruppo di impostazioni: in orizzontale stanno su due colonne.
lv_obj_t* createGroup(lv_obj_t* parent) {
    lv_obj_t* group = lv_obj_create(parent);
    lv_obj_remove_style_all(group);
    lv_obj_set_size(group, ui::isLandscape() ? 145 : lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(group, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_gap(group, 8, 0);
    return group;
}

void addTitle(lv_obj_t* group, const char* text) {
    lv_obj_t* title = lv_label_create(group);
    lv_obj_set_width(title, lv_pct(100));
    lv_label_set_text(title, text);
}

lv_obj_t* createButton(lv_obj_t* parent, const char* text, int32_t width, int32_t height) {
    lv_obj_t* button = lv_button_create(parent);
    lv_obj_set_size(button, width, height);
    lv_obj_set_style_pad_all(button, 2, 0);
    lv_obj_set_style_bg_color(button, lv_palette_darken(LV_PALETTE_BLUE_GREY, 3), 0);
    lv_obj_set_style_bg_color(button, lv_palette_main(LV_PALETTE_BLUE), LV_STATE_CHECKED);
    lv_obj_t* label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_set_width(label, lv_pct(100));
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(label);
    return button;
}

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
    parent_ = parent;
    showSettings();
}

void SettingsApp::showSettings() {
    lv_obj_t* parent = parent_;
    const bool landscape = ui::isLandscape();
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_gap(parent, 10, 0);
    lv_obj_set_scroll_dir(parent, LV_DIR_VER);

    // In orizzontale luminosità e strumenti occupano la colonna sinistra, l'orientamento la destra.
    lv_obj_t* left = landscape ? createGroup(parent) : parent;
    lv_obj_t* brightness = createGroup(left);
    label_ = lv_label_create(brightness);
    lv_obj_set_width(label_, lv_pct(100));
    showBrightness();
    lv_obj_t* slider = lv_slider_create(brightness);
    lv_slider_set_range(slider, Settings::kMinBrightness, Settings::kMaxBrightness);
    lv_slider_set_value(slider, settings_.brightness(), LV_ANIM_OFF);
    lv_obj_set_size(slider, lv_pct(100), 30);
    lv_obj_set_style_radius(slider, 8, LV_PART_MAIN);
    lv_obj_set_style_radius(slider, 8, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(slider, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_add_event_cb(slider, onSliderChanged, LV_EVENT_VALUE_CHANGED, this);

    lv_obj_t* rotation = createGroup(parent);
    addTitle(rotation, "Orientamento");
    for (size_t i = 0; i < rotations_.size(); ++i) {
        rotations_[i] = createButton(rotation, kRotationNames[i], landscape ? 145 : 106,
                                     landscape ? 30 : 38);
        lv_obj_set_user_data(rotations_[i], reinterpret_cast<void*>(i));
        lv_obj_add_event_cb(rotations_[i], onRotationClicked, LV_EVENT_CLICKED, this);
    }
    showRotation();

    // Una linea e un titolo li distinguono dai pulsanti dell'orientamento.
    lv_obj_t* tools = createGroup(left);
    lv_obj_set_style_border_side(tools, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_width(tools, 1, 0);
    lv_obj_set_style_border_color(tools, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_style_border_opa(tools, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_top(tools, 6, 0);
    addTitle(tools, "Strumenti");
    constexpr int32_t kNarrow = 68;
    const int32_t height = landscape ? 36 : 40;
    lv_obj_t* calibrate =
        createButton(tools, "Calibra il tocco", landscape ? 145 : kNarrow, height);
    lv_obj_add_event_cb(calibrate, onCalibrateClicked, LV_EVENT_CLICKED, this);
    const auto addPage = [&](const char* name, AppFactory factory) {
        lv_obj_t* button = createButton(tools, name, kNarrow, height);
        lv_obj_set_user_data(button, reinterpret_cast<void*>(factory));
        lv_obj_add_event_cb(button, onPageClicked, LV_EVENT_CLICKED, this);
    };
    addPage("Test schermo", makeApp<DisplayTestApp>);
    addPage("Sistema", makeApp<SystemInfoApp>);
    result_ = lv_label_create(tools);
    lv_obj_set_width(result_, lv_pct(100));
    lv_obj_set_hidden(result_, true);
}

void SettingsApp::onTick(uint32_t nowMs) {
    if (nextPage_) {
        // Le impostazioni non si possono eliminare mentre LVGL ne gestisce ancora il tocco.
        lv_obj_clean(parent_);
        lv_obj_set_layout(parent_, LV_LAYOUT_NONE);
        page_ = nextPage_(context_);
        nextPage_ = nullptr;
        page_->onStart(parent_);
    }
    if (page_) page_->onTick(nowMs);
    if (calibration_ && lv_tick_get() - lastTouchMs_ >= kGiveUpMs) {
        settings_.restoreTouchCorrection();
        endCalibration("Calibrazione annullata.");
    }
}

void SettingsApp::onStop() {
    if (page_) page_->onStop();
    if (calibration_) settings_.restoreTouchCorrection();
    // Si salva una volta sola all'uscita, non a ogni movimento del cursore.
    settings_.saveBrightness();
}

bool SettingsApp::onBack() {
    if (!page_) return false;
    page_->onStop();
    lv_obj_clean(parent_);
    page_.reset();
    showSettings();
    return true;
}

void SettingsApp::showBrightness() {
    lv_label_set_text_fmt(label_, "Luminosità: %d%%", settings_.brightness());
}

void SettingsApp::showRotation() {
    for (size_t i = 0; i < rotations_.size(); ++i) {
        lv_obj_set_state(rotations_[i], LV_STATE_CHECKED, i == settings_.rotation());
    }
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
    lv_obj_set_hidden(result_, false);
    lv_obj_scroll_to_view_recursive(result_, LV_ANIM_OFF);
}

// --- Eventi ------------------------------------------------------------------------------

void SettingsApp::onSliderChanged(lv_event_t* event) {
    auto* self = static_cast<SettingsApp*>(lv_event_get_user_data(event));
    self->settings_.previewBrightness(lv_slider_get_value(lv_event_get_target_obj(event)));
    self->showBrightness();
}

void SettingsApp::onRotationClicked(lv_event_t* event) {
    auto* self = static_cast<SettingsApp*>(lv_event_get_user_data(event));
    const auto turns = reinterpret_cast<uintptr_t>(
        lv_obj_get_user_data(lv_event_get_current_target_obj(event)));
    self->settings_.setRotation(static_cast<uint8_t>(turns));
    self->showRotation();
}

void SettingsApp::onCalibrateClicked(lv_event_t* event) {
    static_cast<SettingsApp*>(lv_event_get_user_data(event))->startCalibration();
}

void SettingsApp::onPageClicked(lv_event_t* event) {
    static_cast<SettingsApp*>(lv_event_get_user_data(event))->nextPage_ =
        reinterpret_cast<AppFactory>(
            lv_obj_get_user_data(lv_event_get_current_target_obj(event)));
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
        self->endCalibration("Calibrazione salvata.");
    }
}
