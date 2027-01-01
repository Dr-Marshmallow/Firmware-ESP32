#include "ScreenSaverApp.h"

#include <new>

#include "ChoiceList.h"
#include "ScreenSaverRegistry.h"

namespace {
constexpr uint32_t kFrameMs = 40;
}  // namespace

void ScreenSaverApp::onStart(lv_obj_t* parent) {
    ui::beginChoices(parent);

    message_ = lv_label_create(parent);
    lv_label_set_text(message_, "Scegli lo screen saver.\nPer uscire tocca lo schermo.");
    lv_obj_set_width(message_, lv_pct(100));

    for (size_t i = 0; i < kScreenSaverCount; ++i) {
        ui::addChoice(parent, kScreenSavers[i].name, i, onChosen, this);
    }

    // Copre tutto lo schermo, compresa la barra con il titolo.
    lv_obj_t* screen = lv_obj_get_screen(parent);
    canvas_ = lv_canvas_create(screen);
    lv_obj_set_ignore_layout(canvas_, true);
    lv_obj_set_pos(canvas_, 0, 0);
    lv_obj_set_clickable(canvas_, true);
    lv_obj_set_hidden(canvas_, true);
    lv_obj_add_event_cb(canvas_, onTouched, LV_EVENT_CLICKED, this);
}

void ScreenSaverApp::onTick(uint32_t nowMs) {
    const uint32_t elapsed = nowMs - lastDrawMs_;
    if (!saver_ || elapsed < kFrameMs) return;
    lastDrawMs_ = nowMs;
    if (saver_->draw(frame_, elapsed)) lv_obj_invalidate(canvas_);
}

void ScreenSaverApp::play(size_t index) {
    const int32_t width = lv_display_get_horizontal_resolution(lv_display_get_default());
    const int32_t height = lv_display_get_vertical_resolution(lv_display_get_default());
    // L'immagine occupa circa 150 KB: si crea solo quando serve.
    pixels_.reset(new (std::nothrow) uint16_t[static_cast<size_t>(width * height)]());
    if (pixels_) saver_ = kScreenSavers[index].create(lv_tick_get());
    if (!saver_) {
        pixels_.reset();
        lv_label_set_text(message_, "Memoria insufficiente per lo screen saver.");
        return;
    }

    frame_ = {pixels_.get(), static_cast<int>(width), static_cast<int>(height)};
    lv_canvas_set_buffer(canvas_, pixels_.get(), width, height, LV_COLOR_FORMAT_RGB565);
    saver_->draw(frame_, 0);
    lastDrawMs_ = lv_tick_get();
    lv_obj_set_hidden(canvas_, false);
}

void ScreenSaverApp::stop() {
    // Il canvas nascosto non viene più disegnato, quindi non legge l'immagine liberata.
    lv_obj_set_hidden(canvas_, true);
    saver_.reset();
    pixels_.reset();
}

void ScreenSaverApp::onChosen(lv_event_t* event) {
    static_cast<ScreenSaverApp*>(lv_event_get_user_data(event))->play(ui::choiceIndex(event));
}

void ScreenSaverApp::onTouched(lv_event_t* event) {
    static_cast<ScreenSaverApp*>(lv_event_get_user_data(event))->stop();
}
