#include "SdCardApp.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#include "Skin.h"

namespace {
/// Senza scheda si riprova a intervalli: basta inserirla.
constexpr uint32_t kRetryMs = 3000;
constexpr int kTapSlop = 12;       ///< Movimento ammesso in un tocco fermo.
constexpr int kSwipeDistance = 45;  ///< Trascinamento che cambia foto.
constexpr uint32_t kDoubleTapMs = 400;
constexpr int kDoubleTapDistance = 50;
constexpr float kDoubleTapZoom = 3;

const char* describe(PhotoError error) {
    switch (error) {
        case PhotoError::Unsupported: return "Formato della foto non supportato";
        case PhotoError::TooLarge: return "Foto troppo grande per la memoria";
        default: return "Foto non leggibile";
    }
}

float distance(const TouchPoint (&points)[2]) {
    return std::hypot(static_cast<float>(points[0].x - points[1].x),
                      static_cast<float>(points[0].y - points[1].y));
}
}  // namespace

void SdCardApp::onStart(lv_obj_t* parent) {
    lv_obj_set_style_pad_all(parent, 0, 0);
    lv_obj_set_scrollable(parent, false);
    lv_obj_update_layout(parent);
    width_ = lv_obj_get_content_width(parent);
    height_ = lv_obj_get_content_height(parent);

    pixels_.reset(new (std::nothrow) uint16_t[static_cast<size_t>(width_) * height_]());
    canvas_ = lv_canvas_create(parent);
    lv_obj_set_pos(canvas_, 0, 0);
    if (pixels_) {
        lv_canvas_set_buffer(canvas_, pixels_.get(), width_, height_, LV_COLOR_FORMAT_RGB565);
    }
    lv_obj_set_clickable(canvas_, true);
    for (const lv_event_code_t code :
         {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST}) {
        lv_obj_add_event_cb(canvas_, onTouch, code, this);
    }

    message_ = lv_label_create(parent);
    lv_obj_set_width(message_, lv_pct(90));
    lv_obj_set_style_text_color(message_, ui::skin().colors.onPhoto, 0);
    lv_obj_set_style_text_align(message_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(message_);

    caption_ = lv_label_create(parent);
    lv_obj_set_width(caption_, lv_pct(100));
    lv_label_set_long_mode(caption_, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(caption_, 24);
    lv_obj_set_style_pad_hor(caption_, 8, 0);
    lv_obj_set_style_pad_ver(caption_, 3, 0);
    ui::skin().styleCaption(caption_);
    lv_obj_align(caption_, LV_ALIGN_BOTTOM_MID, 0, 0);

    trash_ = lv_button_create(parent);
    lv_obj_set_size(trash_, 46, 42);
    lv_obj_align(trash_, LV_ALIGN_TOP_RIGHT, -6, 6);
    ui::skin().makeSecondary(trash_);
    lv_obj_t* icon = lv_label_create(trash_);
    lv_label_set_text(icon, LV_SYMBOL_TRASH);
    lv_obj_set_style_text_font(icon, ui::skin().fonts.icon, 0);
    lv_obj_center(icon);
    lv_obj_add_event_cb(
        trash_,
        [](lv_event_t* event) {
            static_cast<SdCardApp*>(lv_event_get_user_data(event))->askToErase();
        },
        LV_EVENT_CLICKED, this);
    setCaptionHidden(true);
    createConfirmation(parent);

    view_.setViewport(width_, height_);
    if (!pixels_) {
        showMessage("Memoria insufficiente per le foto");
        return;
    }
    showMessage("Lettura della scheda SD...");
    startScan();
}

void SdCardApp::onTick(uint32_t) {
    if (scan_ && scan_->done) finishScan();
    if (load_ && load_->done && !reported_) finishLoad();
    if (erase_ && erase_->done) finishErase();
    if (pixels_ && !card_ && !scan_ && lv_tick_get() - scanEndedMs_ >= kRetryMs) startScan();
}

void SdCardApp::onStop() {
    if (scan_) scan_->cancelled = true;
    cancelLoad();
    // I lavori si eseguono in ordine: la scheda si chiude dopo quelli annullati.
    Hal& hal = hal_;
    hal.runInBackground([&hal] { hal.closeSdCard(); });
}

bool SdCardApp::onBack() {
    if (lv_obj_is_hidden(confirmation_)) return false;
    lv_obj_set_hidden(confirmation_, true);
    return true;
}

// --- Scheda ------------------------------------------------------------------------------

void SdCardApp::startScan() {
    scan_ = std::make_shared<Scan>();
    Hal& hal = hal_;
    hal.runInBackground([&hal, scan = scan_] {
        const char* root = scan->cancelled ? nullptr : hal.openSdCard();
        scan->found = root && scan->photos.scan(root, scan->cancelled);
        scan->done = true;
    });
}

void SdCardApp::finishScan() {
    const std::shared_ptr<Scan> scan = std::move(scan_);
    scan_.reset();
    scanEndedMs_ = lv_tick_get();
    const std::string current = load_ ? load_->path : std::string();

    if (!scan->found || scan->photos.size() == 0) {
        cancelLoad();
        card_.reset();
        setCaptionHidden(true);
        lv_obj_set_hidden(confirmation_, true);
        showMessage(scan->found ? "Nessuna foto JPG o PNG nella scheda SD"
                                : "Nessuna scheda SD.\n\nInseriscine una formattata in FAT32.");
        redraw();
        return;
    }

    // Dopo una foto illeggibile la scheda viene riletta: si resta dove si era.
    card_ = scan;
    index_ = 0;
    for (size_t i = 0; i < card_->photos.size(); ++i) {
        if (current == card_->photos.path(i)) {
            index_ = i;
            showCaption();
            return;
        }
    }
    startLoad();
}

// --- Foto --------------------------------------------------------------------------------

void SdCardApp::startLoad() {
    cancelLoad();
    load_ = std::make_shared<Load>();
    load_->path = card_->photos.path(index_);
    showMessage("Caricamento...");
    showCaption();
    redraw();
    hal_.runInBackground([load = load_] {
        load->error = load->cancelled
                          ? PhotoError::Cancelled
                          : decodePhoto(load->path.c_str(), load->photo, load->cancelled);
        load->done = true;
    });
}

void SdCardApp::finishLoad() {
    reported_ = true;
    if (load_->error == PhotoError::None) {
        shown_ = true;
        lv_obj_set_hidden(message_, true);
        view_.setPhoto(load_->photo.width(), load_->photo.height());
        redraw();
        return;
    }
    showMessage(describe(load_->error));
    // Forse la scheda è stata tolta: lo si scopre rileggendola.
    if (load_->error == PhotoError::Unreadable && !scan_) startScan();
}

void SdCardApp::cancelLoad() {
    if (load_) load_->cancelled = true;
    load_.reset();
    shown_ = reported_ = false;
}

void SdCardApp::go(int step) {
    if (!card_ || erase_ || card_->photos.size() < 2) return;
    const size_t count = card_->photos.size();
    index_ = (index_ + (step > 0 ? 1 : count - 1)) % count;
    startLoad();
}

// --- Eliminazione ------------------------------------------------------------------------

void SdCardApp::createConfirmation(lv_obj_t* parent) {
    // Copre tutto lo schermo, così la foto sotto non riceve tocchi.
    confirmation_ = lv_obj_create(parent);
    lv_obj_remove_style_all(confirmation_);
    lv_obj_set_size(confirmation_, lv_pct(100), lv_pct(100));
    ui::skin().styleOverlay(confirmation_);
    lv_obj_set_scrollable(confirmation_, false);
    lv_obj_set_flex_flow(confirmation_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(confirmation_, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(confirmation_, 20, 0);

    question_ = lv_label_create(confirmation_);
    lv_obj_set_width(question_, lv_pct(90));
    lv_obj_set_style_text_align(question_, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t* buttons = lv_obj_create(confirmation_);
    lv_obj_remove_style_all(buttons);
    lv_obj_set_size(buttons, 224, 48);
    lv_obj_set_flex_flow(buttons, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(buttons, 10, 0);
    const auto addButton = [&](const char* text, lv_event_cb_t callback) {
        lv_obj_t* button = ui::skin().createButton(buttons, text);
        lv_obj_set_height(button, lv_pct(100));
        lv_obj_set_flex_grow(button, 1);
        lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, this);
        return button;
    };
    ui::skin().makeSecondary(addButton("Annulla", [](lv_event_t* event) {
        static_cast<SdCardApp*>(lv_event_get_user_data(event))->onBack();
    }));
    addButton("Elimina", [](lv_event_t* event) {
        static_cast<SdCardApp*>(lv_event_get_user_data(event))->startErase();
    });
    lv_obj_set_hidden(confirmation_, true);
}

void SdCardApp::askToErase() {
    if (!card_ || erase_) return;
    asked_ = card_->photos.path(index_);
    lv_label_set_text_fmt(question_, "Eliminare questa foto?\n\n%s\n\nNon si può annullare.",
                          card_->photos.name(index_));
    lv_obj_set_hidden(confirmation_, false);
}

void SdCardApp::startErase() {
    lv_obj_set_hidden(confirmation_, true);
    if (erase_) return;
    cancelLoad();
    showMessage("Eliminazione...");
    redraw();
    erase_ = std::make_shared<Erase>();
    erase_->path = asked_;
    hal_.runInBackground([erase = erase_] {
        erase->good = std::remove(erase->path.c_str()) == 0;
        erase->done = true;
    });
}

void SdCardApp::finishErase() {
    const std::shared_ptr<Erase> erase = std::move(erase_);
    erase_.reset();
    if (!card_) return;  // Nel frattempo la scheda è stata tolta.
    if (!erase->good) {
        showMessage("Foto non eliminata: scheda SD protetta o tolta");
        return;
    }
    PhotoList& photos = card_->photos;
    for (size_t i = 0; i < photos.size(); ++i) {
        if (erase->path != photos.path(i)) continue;
        photos.remove(i);
        break;
    }
    if (photos.size() == 0) {
        startScan();
        return;
    }
    // Al suo posto compare la successiva.
    index_ %= photos.size();
    startLoad();
}

// --- Schermo -----------------------------------------------------------------------------

void SdCardApp::showMessage(const char* text) {
    lv_label_set_text(message_, text);
    lv_obj_set_hidden(message_, false);
}

void SdCardApp::showCaption() {
    lv_label_set_text_fmt(caption_, "%u / %u   %s", static_cast<unsigned>(index_ + 1),
                          static_cast<unsigned>(card_->photos.size()), card_->photos.name(index_));
    setCaptionHidden(false);
}

void SdCardApp::setCaptionHidden(bool hidden) {
    lv_obj_set_hidden(caption_, hidden);
    lv_obj_set_hidden(trash_, hidden);
}

void SdCardApp::redraw() {
    if (!pixels_) return;
    if (photoReady()) {
        view_.draw(load_->photo, pixels_.get(), shift_);
    } else {
        std::memset(pixels_.get(), 0, static_cast<size_t>(width_) * height_ * sizeof(uint16_t));
    }
    lv_obj_invalidate(canvas_);
}

// --- Gesti -------------------------------------------------------------------------------

int SdCardApp::readFingers(TouchPoint (&points)[2]) const {
    const int count = hal_.touches(points);
    lv_area_t area;
    lv_obj_get_coords(canvas_, &area);
    for (TouchPoint& point : points) {
        point.x -= area.x1;
        point.y -= area.y1;
    }
    return count;
}

void SdCardApp::onPressed() {
    fingers_ = 0;
    movedX_ = movedY_ = 0;
    moved_ = pinched_ = false;
    startedZoomed_ = photoReady() && view_.zoomed();
}

void SdCardApp::onPressing() {
    TouchPoint points[2]{};
    const int count = readFingers(points);
    if (count == 0) return;
    if (count != fingers_) {
        // Un dito si è aggiunto o alzato: si riparte dalle nuove posizioni.
        fingers_ = count;
        last_[0] = points[0];
        last_[1] = points[1];
        if (count == 2) pinched_ = true;
        if (pinched_ && shift_ != 0) {
            shift_ = 0;
            redraw();
        }
        return;
    }

    if (count == 2) {
        const float before = distance(last_);
        const float after = distance(points);
        const float x = static_cast<float>(points[0].x + points[1].x) / 2;
        const float y = static_cast<float>(points[0].y + points[1].y) / 2;
        const float dx = x - static_cast<float>(last_[0].x + last_[1].x) / 2;
        const float dy = y - static_cast<float>(last_[0].y + last_[1].y) / 2;
        if (photoReady() && before > 10 && after > 10) {
            view_.moveBy(dx, dy);
            view_.zoomBy(after / before, x, y);
            redraw();
        }
    } else {
        const int dx = points[0].x - last_[0].x;
        const int dy = points[0].y - last_[0].y;
        if (dx == 0 && dy == 0) return;
        movedX_ += dx;
        movedY_ += dy;
        if (std::abs(movedX_) > kTapSlop || std::abs(movedY_) > kTapSlop) moved_ = true;
        if (photoReady() && view_.zoomed()) {
            view_.moveBy(static_cast<float>(dx), static_cast<float>(dy));
            redraw();
        } else if (!pinched_ && moved_) {
            shift_ = movedX_;
            redraw();
        }
    }
    last_[0] = points[0];
    last_[1] = points[1];
}

void SdCardApp::onReleased() {
    const bool dragged = shift_ != 0;
    shift_ = 0;
    if (pinched_) return;
    if (!moved_) {
        onTap();
    } else if (!startedZoomed_ && std::abs(movedX_) >= kSwipeDistance &&
               std::abs(movedX_) > std::abs(movedY_)) {
        go(movedX_ < 0 ? 1 : -1);
    }
    if (dragged) redraw();
}

void SdCardApp::onTap() {
    if (!card_) return;
    // Un tocco mostra o nasconde nome e cestino; due, di conseguenza, lo lasciano com'era.
    setCaptionHidden(!lv_obj_is_hidden(caption_));

    const TouchPoint at = last_[0];
    const uint32_t now = lv_tick_get();
    const bool twice = lastTapMs_ != 0 && now - lastTapMs_ < kDoubleTapMs &&
                       std::abs(at.x - lastTap_.x) < kDoubleTapDistance &&
                       std::abs(at.y - lastTap_.y) < kDoubleTapDistance;
    lastTapMs_ = twice ? 0 : now;
    lastTap_ = at;
    if (!twice || !photoReady()) return;
    if (view_.zoomed()) {
        view_.fit();
    } else {
        view_.zoomBy(kDoubleTapZoom, static_cast<float>(at.x), static_cast<float>(at.y));
    }
    redraw();
}

void SdCardApp::onTouch(lv_event_t* event) {
    auto* self = static_cast<SdCardApp*>(lv_event_get_user_data(event));
    switch (lv_event_get_code(event)) {
        case LV_EVENT_PRESSED: self->onPressed(); break;
        case LV_EVENT_PRESSING: self->onPressing(); break;
        default: self->onReleased(); break;
    }
}
