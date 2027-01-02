#include "Alerts.h"

#include "Skin.h"

namespace {
/// Arancione se Claude aspetta l'utente, verde se ha finito.
constexpr LedLight kWaiting{true, 24, 100, 70};
constexpr LedLight kDone{true, 120, 100, 50};

const char* titleOf(AlertKind kind) {
    switch (kind) {
        case AlertKind::Permission: return "Claude chiede permesso";
        case AlertKind::Question: return "Claude aspetta te";
        case AlertKind::Done: break;
    }
    return "Claude ha finito";
}
}  // namespace

void Alerts::update(uint32_t nowMs) {
    if (revision_ != pc_.alertRevision()) show(nowMs);
    if (!banner_) return;
    const uint32_t elapsed = nowMs - startMs_;
    if (touched_ || elapsed >= (waiting_ ? kMaxMs : kDoneMs)) {
        hide();
        return;
    }
    const bool lit = elapsed / kBlinkMs % 2 == 0;
    if (lit == lit_) return;
    lit_ = lit;
    hal_.setLed(lit ? (waiting_ ? kWaiting : kDone).output() : Rgb{0, 0, 0});
}

void Alerts::show(uint32_t nowMs) {
    if (banner_) lv_obj_delete(banner_);
    revision_ = pc_.alertRevision();
    const PcAlert& alert = pc_.alert();
    waiting_ = alert.kind != AlertKind::Done;
    banner_ = ui::skin().createBanner(lv_layer_top(), waiting_ ? LV_SYMBOL_BELL : LV_SYMBOL_OK,
                                      titleOf(alert.kind), alert.folder.c_str(), waiting_);
    lv_obj_add_event_cb(banner_, onTouched, LV_EVENT_RELEASED, this);
    touched_ = lit_ = false;
    startMs_ = nowMs;
}

void Alerts::hide() {
    lv_obj_delete(banner_);
    banner_ = nullptr;
    settings_.restoreLed();
}

void Alerts::onTouched(lv_event_t* event) {
    static_cast<Alerts*>(lv_event_get_user_data(event))->touched_ = true;
}
