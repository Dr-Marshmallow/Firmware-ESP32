#include "CameraApp.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <utility>

#include "PhotoDecoder.h"
#include "PhotoStore.h"
#include "UiFonts.h"
#include "UiLayout.h"

namespace {
constexpr uint32_t kRequestMs = 1000;  ///< Il PC spegne la webcam dopo 3 secondi di silenzio.
constexpr uint32_t kFrozenMs = 5000;   ///< Oltre, l'ultima immagine non è più un'anteprima.
constexpr uint32_t kShotTimeoutMs = 15000;
constexpr uint32_t kResultMs = 5000;
constexpr int32_t kShutterSize = 56;
constexpr int32_t kShutterSpace = 72;
constexpr int32_t kStatusHeight = 40;
}  // namespace

void CameraApp::onStart(lv_obj_t* parent) {
    lv_obj_set_style_pad_all(parent, 0, 0);
    lv_obj_set_scrollable(parent, false);
    lv_obj_update_layout(parent);
    const bool landscape = ui::isLandscape();
    const int32_t fullWidth = lv_obj_get_content_width(parent);
    const int32_t fullHeight = lv_obj_get_content_height(parent);
    width_ = fullWidth - (landscape ? kShutterSpace : 0);
    height_ = fullHeight - kStatusHeight - (landscape ? 0 : kShutterSpace);

    pixels_.reset(new (std::nothrow) uint16_t[static_cast<size_t>(width_) * height_]());
    canvas_ = lv_canvas_create(parent);
    lv_obj_set_pos(canvas_, 0, 0);
    if (pixels_) {
        lv_canvas_set_buffer(canvas_, pixels_.get(), width_, height_, LV_COLOR_FORMAT_RGB565);
    }

    message_ = lv_label_create(parent);
    lv_obj_set_width(message_, width_ - 20);
    lv_obj_set_style_text_align(message_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align_to(message_, canvas_, LV_ALIGN_CENTER, 0, 0);

    status_ = lv_label_create(parent);
    lv_obj_set_size(status_, width_ - 12, kStatusHeight);
    lv_obj_set_pos(status_, 6, height_);
    lv_obj_set_style_pad_top(status_, 3, 0);
    lv_obj_set_style_text_align(status_, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(status_, "");

    // Come nelle fotocamere: un cerchio bianco con un anello intorno.
    shutter_ = lv_button_create(parent);
    lv_obj_remove_style_all(shutter_);
    lv_obj_set_size(shutter_, kShutterSize, kShutterSize);
    lv_obj_set_style_radius(shutter_, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(shutter_, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(shutter_, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(shutter_, lv_palette_main(LV_PALETTE_RED), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(shutter_, LV_OPA_30, LV_STATE_DISABLED);
    lv_obj_set_style_outline_width(shutter_, 3, 0);
    lv_obj_set_style_outline_pad(shutter_, 3, 0);
    lv_obj_set_style_outline_color(shutter_, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_align(shutter_, landscape ? LV_ALIGN_RIGHT_MID : LV_ALIGN_BOTTOM_MID,
                 landscape ? -(kShutterSpace - kShutterSize) / 2 : 0,
                 landscape ? 0 : -(kShutterSpace - kShutterSize) / 2);
    lv_obj_add_event_cb(
        shutter_,
        [](lv_event_t* event) {
            static_cast<CameraApp*>(lv_event_get_user_data(event))->onShutter();
        },
        LV_EVENT_CLICKED, this);

    pc_.clearImages();
    showStatus();
}

void CameraApp::onTick(uint32_t nowMs) {
    keepCameraOn(nowMs);
    receivePhoto(nowMs);
    if (save_ && save_->done) finishSave(nowMs);
    if (frame_ && frame_->done) {
        showFrame();
        frameMs_ = nowMs;
    }
    receivePreview();

    if (step_ == Step::Shooting && nowMs - shotMs_ >= kShotTimeoutMs) {
        step_ = Step::Idle;
        setResult("La foto non è arrivata. Riprova.", nowMs);
    }
    // Durante uno scatto l'anteprima si ferma: non è un guasto.
    if (live_ && step_ == Step::Idle && nowMs - frameMs_ >= kFrozenMs) live_ = false;
    if (!pc_.connected()) {
        live_ = requested_ = false;
        if (step_ == Step::Shooting) step_ = Step::Idle;
    }
    if (!result_.empty() && nowMs - resultMs_ >= kResultMs) result_.clear();
    showStatus();
}

void CameraApp::onStop() {
    pc_.stopCamera();
    pc_.clearImages();
}

// --- Anteprima ---------------------------------------------------------------------------

void CameraApp::keepCameraOn(uint32_t nowMs) {
    if (!pixels_ || !pc_.connected() || !pc_.state().camera) return;
    if (requested_ && nowMs - requestMs_ < kRequestMs) return;
    if (!pc_.requestCamera(width_, height_)) return;
    requested_ = true;
    requestMs_ = nowMs;
}

void CameraApp::receivePreview() {
    if (frame_ || !pixels_) return;
    std::unique_ptr<PcImage> image = pc_.takePreview();
    if (!image) return;
    frame_ = std::make_shared<Frame>();
    frame_->image = std::move(image);
    hal_.runInBackground([frame = frame_] {
        frame->good = decodePhoto(frame->image->data.get(), frame->image->size, frame->photo) ==
                      PhotoError::None;
        frame->done = true;
    });
}

void CameraApp::showFrame() {
    const std::shared_ptr<Frame> frame = std::exchange(frame_, nullptr);
    if (!frame->good) return;
    const Photo::Level& photo = frame->photo.levels[0];
    const int columns = std::min(photo.width, width_);
    const int rows = std::min(photo.height, height_);
    const int left = (width_ - columns) / 2;
    const int top = (height_ - rows) / 2;
    if (!live_) std::fill_n(pixels_.get(), static_cast<size_t>(width_) * height_, uint16_t{0});
    for (int y = 0; y < rows; ++y) {
        std::memcpy(&pixels_[static_cast<size_t>(top + y) * width_ + left],
                    &photo.pixels[static_cast<size_t>(y) * photo.width],
                    static_cast<size_t>(columns) * sizeof(uint16_t));
    }
    live_ = true;
    lv_obj_invalidate(canvas_);
}

// --- Scatto ------------------------------------------------------------------------------

void CameraApp::onShutter() {
    if (step_ != Step::Idle || !live_ || !pc_.shoot()) return;
    step_ = Step::Shooting;
    shotMs_ = lv_tick_get();
    result_.clear();
}

void CameraApp::receivePhoto(uint32_t nowMs) {
    std::unique_ptr<PcImage> image = pc_.takePhoto();
    if (!image || step_ != Step::Shooting) return;
    step_ = Step::Saving;
    frameMs_ = nowMs;
    save_ = std::make_shared<Save>();
    save_->image = std::move(image);
    Hal& hal = hal_;
    hal.runInBackground([&hal, save = save_] {
        if (const char* root = hal.openSdCard()) {
            save->card = true;
            save->name = savePhoto(root, save->image->name, save->image->data.get(),
                                   save->image->size);
        }
        hal.closeSdCard();
        save->image.reset();
        save->done = true;
    });
}

void CameraApp::finishSave(uint32_t nowMs) {
    const std::shared_ptr<Save> save = std::exchange(save_, nullptr);
    step_ = Step::Idle;
    frameMs_ = nowMs;
    if (!save->name.empty()) {
        setResult("Foto salvata\n" + save->name, nowMs);
    } else if (save->card) {
        setResult("Foto non salvata: scheda SD piena o protetta", nowMs);
    } else {
        setResult("Foto non salvata: nessuna scheda SD", nowMs);
    }
}

// --- Messaggi ----------------------------------------------------------------------------

const char* CameraApp::problem() const {
    if (!pixels_) return "Memoria insufficiente per l'anteprima";
    if (!pc_.connected()) return "Collega la scheda al PC e avvia PC Deck";
    if (!pc_.state().camera) return "Per usare la fotocamera aggiorna PC Deck sul PC";
    if (live_) return nullptr;
    return pc_.cameraError().empty() ? "Accendo la webcam..." : pc_.cameraError().c_str();
}

void CameraApp::showStatus() {
    const char* text = problem();
    lv_obj_set_hidden(canvas_, text != nullptr);
    lv_obj_set_hidden(message_, text == nullptr);
    if (text && std::strcmp(text, lv_label_get_text(message_)) != 0) {
        lv_label_set_text(message_, text);
        lv_obj_align_to(message_, canvas_, LV_ALIGN_CENTER, 0, 0);
    }
    const char* status = step_ == Step::Shooting ? "Scatto..."
                         : step_ == Step::Saving ? "Salvataggio..."
                                                 : result_.c_str();
    if (std::strcmp(status, lv_label_get_text(status_)) != 0) lv_label_set_text(status_, status);
    const bool ready = text == nullptr && step_ == Step::Idle;
    if (ready == lv_obj_has_state(shutter_, LV_STATE_DISABLED)) {
        lv_obj_set_state(shutter_, LV_STATE_DISABLED, !ready);
    }
}

void CameraApp::setResult(const std::string& text, uint32_t nowMs) {
    result_ = text;
    resultMs_ = nowMs;
}
