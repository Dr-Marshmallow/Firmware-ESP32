#include "SaverPlayer.h"

#include <initializer_list>
#include <new>

#include "ScreenSaverRegistry.h"
#include "UiLayout.h"

namespace {
constexpr uint32_t kFrameMs = 40;
}  // namespace

bool SaverPlayer::play(size_t index, const Clock& clock) {
    stop();
    if (index >= kScreenSaverCount) index = 0;
    const int32_t width = ui::screenWidth();
    const int32_t height = ui::screenHeight();
    // L'immagine occupa circa 150 KB: si crea solo quando serve.
    pixels_.reset(new (std::nothrow) uint16_t[static_cast<size_t>(width * height)]());
    if (pixels_) saver_ = kScreenSavers[index].create(lv_tick_get());
    if (!saver_) {
        pixels_.reset();
        return false;
    }

    // Sta nella schermata, non sopra: così LVGL non ridisegna ciò che è coperto.
    canvas_ = lv_canvas_create(lv_screen_active());
    lv_obj_set_ignore_layout(canvas_, true);
    lv_obj_set_pos(canvas_, 0, 0);
    lv_obj_set_clickable(canvas_, true);
    for (const lv_event_code_t code : {LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST, LV_EVENT_DELETE}) {
        lv_obj_add_event_cb(canvas_, onEvent, code, this);
    }
    frame_ = {pixels_.get(), static_cast<int>(width), static_cast<int>(height)};
    lv_canvas_set_buffer(canvas_, pixels_.get(), width, height, LV_COLOR_FORMAT_RGB565);
    draw(0, clock);
    lastDrawMs_ = lv_tick_get();
    return true;
}

void SaverPlayer::stop() {
    if (!canvas_) return;
    // Nascosto non viene più disegnato, quindi non legge l'immagine liberata.
    lv_obj_set_hidden(canvas_, true);
    lv_obj_remove_event_cb_with_user_data(canvas_, onEvent, this);
    lv_obj_delete_async(canvas_);  // Può essere l'oggetto che ha generato l'evento.
    canvas_ = nullptr;
    saver_.reset();
    pixels_.reset();
}

void SaverPlayer::update(uint32_t nowMs, const Clock& clock) {
    const uint32_t elapsed = nowMs - lastDrawMs_;
    if (!canvas_ || elapsed < kFrameMs) return;
    lastDrawMs_ = nowMs;
    draw(elapsed, clock);
}

void SaverPlayer::draw(uint32_t elapsedMs, const Clock& clock) {
    const LocalTime time = clock.time();
    saver_->setTime(clock.known() ? &time : nullptr);
    if (saver_->draw(frame_, elapsedMs)) lv_obj_invalidate(canvas_);
}

void SaverPlayer::onEvent(lv_event_t* event) {
    auto* self = static_cast<SaverPlayer*>(lv_event_get_user_data(event));
    if (lv_event_get_code(event) != LV_EVENT_DELETE) {
        self->stop();
        return;
    }
    // La schermata è stata chiusa con lo screen saver acceso.
    self->canvas_ = nullptr;
    self->saver_.reset();
    self->pixels_.reset();
}
