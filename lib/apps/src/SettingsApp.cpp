#include "SettingsApp.h"

#include <iterator>
#include <utility>

#include "DisplayTestApp.h"
#include "Draw.h"
#include "RestApp.h"
#include "Skin.h"
#include "StyleApp.h"
#include "SystemInfoApp.h"
#include "UiIcons.h"
#include "UiLayout.h"

namespace {
constexpr int32_t kTargetSize = 41;
/// Senza tocchi per questo tempo la calibrazione si annulla.
constexpr uint32_t kGiveUpMs = 20000;

/// Nell'ordine delle rotazioni, a quarti di giro.
constexpr const char* kRotationNames[] = {"Verticale", "Orizzontale", "Vert. capovolto",
                                          "Orizz. capovolto"};

/// Dopo un cambio di stile le impostazioni ripartono: si torna dove si era.
bool reopenStyles = false;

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
    style_ = ui::style();
    showSettings();
    if (std::exchange(reopenStyles, false)) nextPage_ = makeApp<StyleApp>;
}

void SettingsApp::showSettings() {
    ui::Skin& skin = ui::skin();
    const bool landscape = ui::isLandscape();
    lv_obj_set_style_pad_hor(parent_, skin.metrics.padding, 0);
    lv_obj_set_style_pad_ver(parent_, LV_MIN(skin.metrics.padding, 6), 0);
    const int32_t gap = LV_MIN(skin.metrics.gap, 8);
    lv_obj_set_style_pad_gap(parent_, gap, 0);
    lv_obj_set_flex_flow(parent_, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);

    // In orizzontale luminosità e strumenti occupano la colonna sinistra, l'orientamento la destra.
    lv_obj_t* left = parent_;
    if (landscape) {
        left = ui::createFlow(parent_, LV_FLEX_FLOW_COLUMN, 0, lv_pct(100), gap);
        lv_obj_set_flex_grow(left, 1);
    }
    brightness_ = skin.createSlider(left, "Luminosità", UI_SYMBOL_SUN, Settings::kMinBrightness,
                                    Settings::kMaxBrightness, false);
    lv_obj_add_event_cb(brightness_.slider, onSliderChanged, LV_EVENT_VALUE_CHANGED, this);
    showBrightness();

    lv_obj_t* orientation = skin.createSection(parent_, "Orientamento", true);
    lv_obj_t* section = lv_obj_get_parent(orientation);
    lv_obj_set_flex_grow(section, 1);
    if (landscape) lv_obj_set_size(section, 0, lv_pct(100));
    skin.createOrientations(orientation, kRotationNames, rotations_);
    for (size_t i = 0; i < std::size(rotations_); ++i) {
        lv_obj_set_user_data(rotations_[i], reinterpret_cast<void*>(i));
        lv_obj_add_event_cb(rotations_[i], onRotationClicked, LV_EVENT_CLICKED, this);
    }
    showRotation();

    lv_obj_t* tools = skin.createSection(left, "Strumenti", false, &toolsTitle_);
    lv_obj_set_flex_grow(lv_obj_get_parent(tools), 1);
    ui::setGrid(tools, 2, 3, LV_MIN(gap, 6));
    size_t count = 0;
    const auto addTool = [&](const char* name, lv_event_cb_t onClicked,
                             AppFactory page) {
        lv_obj_t* button = skin.createTool(tools, name);
        ui::placeInGrid(button, count++, 2);
        lv_obj_set_user_data(button, reinterpret_cast<void*>(page));
        lv_obj_add_event_cb(button, onClicked, LV_EVENT_CLICKED, this);
    };
    addTool("Stile", onPageClicked, makeApp<StyleApp>);
    addTool("Riposo", onPageClicked, makeApp<RestApp>);
    addTool("Calibra il tocco", onCalibrateClicked, nullptr);
    addTool("Test schermo", onPageClicked, makeApp<DisplayTestApp>);
    addTool("Sistema", onPageClicked, makeApp<SystemInfoApp>);
}

void SettingsApp::clearPage() {
    lv_obj_clean(parent_);
    lv_obj_set_layout(parent_, LV_LAYOUT_NONE);
    lv_obj_set_style_pad_all(parent_, ui::skin().metrics.padding, 0);
}

void SettingsApp::onTick(uint32_t nowMs) {
    if (nextPage_) {
        // Le impostazioni non si possono eliminare mentre LVGL ne gestisce ancora il tocco.
        clearPage();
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
    reopenStyles = ui::style() != style_;
    if (calibration_) settings_.restoreTouchCorrection();
    // Si salva una volta sola all'uscita, non a ogni movimento del cursore.
    settings_.saveBrightness();
}

bool SettingsApp::onBack() {
    if (!page_) return false;
    page_->onStop();
    clearPage();
    page_.reset();
    showSettings();
    return true;
}

void SettingsApp::showBrightness() {
    ui::skin().showSlider(brightness_, settings_.brightness());
}

void SettingsApp::showRotation() {
    for (size_t i = 0; i < std::size(rotations_); ++i) {
        lv_obj_set_state(rotations_[i], LV_STATE_CHECKED, i == settings_.rotation());
    }
}

// --- Calibrazione ------------------------------------------------------------------------

void SettingsApp::startCalibration() {
    if (calibration_) return;
    lv_obj_t* screen = lv_obj_get_screen(parent_);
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

    hint_ = ui::createLabel(overlay_, "", ui::skin().fonts.text, lv_color_white());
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
    lv_label_set_text(toolsTitle_, message);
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
