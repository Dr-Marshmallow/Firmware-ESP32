#include "PcDeckApp.h"

#include <iterator>
#include <string>
#include <utility>

#include "Draw.h"
#include "PhotoDecoder.h"
#include "UiIcons.h"
#include "UiLayout.h"

namespace {
constexpr uint32_t kSendIntervalMs = 60;
constexpr uint32_t kHoldMs = 1500;
constexpr uint32_t kNoticeMs = 4000;
constexpr int kMinBrightness = 5;
/// Lettura del touch mentre si usa il trackpad: quella normale darebbe un puntatore a scatti.
constexpr uint32_t kPadReadMs = 8;

}  // namespace

// --- Costruzione dell'interfaccia -------------------------------------------

void PcDeckApp::onStart(lv_obj_t* parent) {
    lv_obj_set_style_pad_all(parent, 0, 0);

    ui::Skin& skin = ui::skin();
    waiting_ = skin.createNotice(parent, LV_SYMBOL_USB, "In attesa del PC",
                                 "Collega la scheda via USB. Su un PC nuovo apri l'unità "
                                 "PC Deck e avvia l'installazione.");

    tabs_ = skin.createTabs(parent);
    buildMonitor(lv_tabview_add_tab(tabs_, "Monitor"));
    buildMedia(lv_tabview_add_tab(tabs_, "Media"));
    appsPage_ = lv_tabview_add_tab(tabs_, "App");
    buildTrackpad(lv_tabview_add_tab(tabs_, "Trackpad"));
    skin.finishTabs(tabs_);

    notice_ = lv_label_create(parent);
    lv_obj_set_width(notice_, 220);
    lv_obj_set_style_text_align(notice_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_pad_all(notice_, 8, 0);
    skin.styleAlert(notice_);
    lv_obj_align(notice_, LV_ALIGN_BOTTOM_MID, 0, -skin.metrics.tabs - 6);
    lv_obj_set_hidden(notice_, true);

    if (ui::isLandscape()) {
        trackNote_ = skin.createHeaderNote(lv_obj_get_screen(parent), skin.fonts.small, 210);
    }

    // Gli errori precedenti all'apertura non interessano più; il resto va mostrato subito.
    errorRevision_ = pc_.errorRevision();
    rebuildApps();
    showClaude();
    showTrack();
    onTick(lv_tick_get());
}

void PcDeckApp::buildMonitor(lv_obj_t* page) {
    ui::Skin& skin = ui::skin();
    const ui::MonitorPage monitor = skin.fillMonitor(page);
    cpu_ = skin.createGauge(monitor.gauges, "CPU");
    gpu_ = skin.createGauge(monitor.gauges, "GPU");
    ram_ = skin.createGauge(monitor.gauges, "RAM");
    claudeTitle_ = monitor.limitsTitle;
    claudeTitleColor_ = lv_obj_get_style_text_color(claudeTitle_, LV_PART_MAIN);
    session_ = skin.createLimit(monitor.limits, "5 ore");
    week_ = skin.createLimit(monitor.limits, "Settimana");
}

void PcDeckApp::buildMedia(lv_obj_t* page) {
    ui::Skin& skin = ui::skin();
    lv_obj_set_scrollable(page, false);
    lv_obj_t* sliders = skin.fillMedia(page);
    createSlider(volume_, sliders, "Volume", LV_SYMBOL_VOLUME_MAX, 0, &PcLink::setVolume);
    // A zero alcuni schermi si spengono del tutto.
    createSlider(brightness_, sliders, "Luminosità", UI_SYMBOL_SUN, kMinBrightness,
                 &PcLink::setBrightness);

    track_ = skin.createTrack(page);
    lv_obj_t* keys = mediaKeys_ = skin.createMediaKeys(page);
    const auto addKey = [&](const char* symbol, bool main, lv_event_cb_t onClicked) {
        lv_obj_t* icon = skin.createMediaKey(keys, symbol, main);
        lv_obj_add_event_cb(lv_obj_get_parent(icon), onClicked, LV_EVENT_CLICKED, this);
        return icon;
    };
    muteIcon_ = addKey(LV_SYMBOL_VOLUME_MAX, false, onMuteClicked);
    // Finché non si sa se qualcosa è in riproduzione, il tasto centrale mostra entrambi.
    const char* const symbols[] = {LV_SYMBOL_PREV, skin.playPauseSymbol(), LV_SYMBOL_NEXT};
    for (size_t i = 0; i < 3; ++i) {
        lv_obj_t* icon = addKey(symbols[i], i == 1, onMediaClicked);
        lv_obj_set_user_data(lv_obj_get_parent(icon), reinterpret_cast<void*>(i));
        if (i == 1) playIcon_ = icon;
    }
}

void PcDeckApp::buildTrackpad(lv_obj_t* page) {
    lv_obj_set_scrollable(page, false);
    pad_ = ui::skin().createPad(page);
    lv_obj_set_scrollable(pad_, false);
    for (const lv_event_code_t code :
         {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST}) {
        lv_obj_add_event_cb(pad_, onPadTouched, code, this);
    }
}

void PcDeckApp::rebuildApps() {
    ui::Skin& skin = ui::skin();
    appsRevision_ = pc_.appsRevision();
    lv_obj_clean(appsPage_);
    lv_obj_set_flex_flow(appsPage_, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_all(appsPage_, skin.appPadding(), 0);
    lv_obj_set_style_pad_gap(appsPage_, skin.appGap(), 0);

    if (pc_.apps().empty()) {
        skin.createText(appsPage_, 
                        "Scegli le applicazioni dal menu di PC Deck, accanto all'orologio di "
                        "Windows.");
        return;
    }
    lv_obj_update_layout(appsPage_);
    const auto count = static_cast<int32_t>(pc_.apps().size());
    const int32_t columns = skin.appColumns();
    const int32_t rows = (count + columns - 1) / columns;
    const int32_t gap = skin.appGap();
    const int32_t width =
        (lv_obj_get_content_width(appsPage_) - (columns - 1) * gap) / columns;
    const int32_t height =
        skin.appHeight((lv_obj_get_content_height(appsPage_) - (rows - 1) * gap) / rows);
    for (size_t i = 0; i < pc_.apps().size(); ++i) {
        lv_obj_t* button = skin.createAppButton(appsPage_, pc_.apps()[i].name.c_str(), i);
        lv_obj_set_size(button, width, height);
        static constexpr const char* kSymbols[] = {LV_SYMBOL_DIRECTORY, LV_SYMBOL_KEYBOARD,
                                                   LV_SYMBOL_CHARGE};
        skin.addCornerSymbol(button, kSymbols[static_cast<size_t>(pc_.apps()[i].kind)]);
        lv_obj_set_user_data(button, reinterpret_cast<void*>(i));
        lv_obj_add_event_cb(button, onAppClicked, LV_EVENT_CLICKED, this);
    }
}

void PcDeckApp::createSlider(Slider& slider, lv_obj_t* parent, const char* name,
                             const char* symbol, int min, bool (PcLink::*send)(int)) {
    slider.view = ui::skin().createSlider(parent, name, symbol, min, 100, true);
    slider.send = send;
    lv_obj_set_user_data(slider.view.slider, &slider);
    lv_obj_add_event_cb(slider.view.slider, onSliderChanged, LV_EVENT_VALUE_CHANGED, this);
    ui::skin().showSlider(slider.view, kUnknown);
}

// --- Aggiornamento ----------------------------------------------------------

void PcDeckApp::onStop() { trackpad_.cancel(); }

bool PcDeckApp::keepsAwake() const {
    // Chi lascia aperta la scheda Monitor la vuole vedere, se non ha scelto diversamente.
    return pc_.connected() && !settings_.rest().overMonitor &&
           lv_tabview_get_tab_active(tabs_) == 0;
}

void PcDeckApp::onTick(uint32_t nowMs) {
    trackpad_.update(nowMs);
    showPadHint();
    lv_obj_set_hidden(tabs_, !pc_.connected());
    lv_obj_set_hidden(waiting_, pc_.connected());

    for (Slider* slider : {&volume_, &brightness_}) {
        if (slider->pending != kUnknown && nowMs - slider->sentMs >= kSendIntervalMs) {
            (pc_.*slider->send)(slider->pending);
            slider->pending = kUnknown;
            slider->sentMs = nowMs;
        }
    }

    if (stateRevision_ != pc_.stateRevision()) showState(nowMs);
    if (appsRevision_ != pc_.appsRevision()) rebuildApps();
    if (claudeRevision_ != pc_.claudeRevision()) showClaude();
    if (trackRevision_ != pc_.trackRevision()) showTrack();
    if (coverRevision_ != pc_.coverRevision() || nextCover_) showCover();
    if (trackNote_) {
        const bool media = pc_.connected() && lv_tabview_get_tab_active(tabs_) == 1;
        if (media == lv_obj_is_hidden(trackNote_)) lv_obj_set_hidden(trackNote_, !media);
    }
    if (errorRevision_ != pc_.errorRevision()) {
        errorRevision_ = pc_.errorRevision();
        showNotice(pc_.error().c_str(), nowMs);
    }
    if (!lv_obj_is_hidden(notice_) && nowMs - noticeMs_ >= kNoticeMs) {
        lv_obj_set_hidden(notice_, true);
    }
}

void PcDeckApp::showState(uint32_t nowMs) {
    stateRevision_ = pc_.stateRevision();
    const PcState& state = pc_.state();
    updateSlider(volume_, state.volume, nowMs);
    updateSlider(brightness_, state.brightness, nowMs);
    lv_label_set_text(muteIcon_, state.mute ? LV_SYMBOL_MUTE : LV_SYMBOL_VOLUME_MAX);
    ui::Skin& skin = ui::skin();
    skin.showMeter(cpu_, state.cpu, state.temperature);
    skin.showMeter(gpu_, state.gpu, state.gpuTemperature);
    skin.showMeter(ram_, state.ram);
}

void PcDeckApp::updateSlider(Slider& slider, int value, uint32_t nowMs) {
    if (lv_slider_is_dragged(slider.view.slider)) return;
    if (slider.touched && nowMs - slider.touchedMs < kHoldMs) return;
    slider.touched = false;
    ui::skin().showSlider(slider.view, value);
}

void PcDeckApp::showPadHint() {
    static constexpr ui::Hint kOutdated[] = {
        {"Per usare il trackpad aggiorna PC Deck sul PC", nullptr}};
    static constexpr ui::Hint kTwoFingers[] = {{"Due dita", nullptr}};
    static constexpr ui::Hint kGestures[] = {
        {"Un dito", "sposta il puntatore, tocca per il clic sinistro"},
        {"Tocca, ritocca subito e muovi", "trascina"},
        {"Due dita", "scorri la pagina, tocca per il clic destro"}};
    const ui::Hint* hints = kOutdated;
    size_t count = 1;
    if (trackpad_.twoFingers()) {
        hints = kTwoFingers;  // Conferma che il touch le distingue.
    } else if (pc_.state().mouse) {
        hints = kGestures;
        count = std::size(kGestures);
    }
    if (hints == shownHints_) return;  // Ridisegnare a ogni giro rallenterebbe il puntatore.
    shownHints_ = hints;
    ui::skin().showHints(pad_, hints, count);
}

void PcDeckApp::showClaude() {
    claudeRevision_ = pc_.claudeRevision();
    const ClaudeUsage& usage = pc_.claude();
    // Un errore prende il posto del titolo: i valori restano quelli precedenti.
    const bool failed = !usage.error.empty();
    std::string title = failed ? usage.error : "Limiti di Claude";
    if (title.find("Claude") == std::string::npos) title = "Claude: " + title;
    lv_label_set_text(claudeTitle_, title.c_str());
    lv_obj_set_style_text_color(
        claudeTitle_, failed ? ui::skin().colors.highlight : claudeTitleColor_, 0);

    const auto show = [](const ui::Meter& meter, const UsageWindow& window) {
        ui::skin().showMeter(meter, window.percent);
        ui::skin().showNote(meter,
                            window.reset.empty() ? "" : ("Reset: " + window.reset).c_str());
    };
    show(session_, usage.session);
    show(week_, usage.week);
}

void PcDeckApp::showTrack() {
    trackRevision_ = pc_.trackRevision();
    const PcTrack& track = pc_.track();
    ui::Skin& skin = ui::skin();
    lv_label_set_text(playIcon_, !track.known    ? skin.playPauseSymbol()
                                 : track.playing ? LV_SYMBOL_PAUSE
                                                 : LV_SYMBOL_PLAY);
    if (trackNote_) {
        const bool both = !track.title.empty() && !track.artist.empty();
        lv_label_set_text(trackNote_, (track.title + (both ? " - " : "") + track.artist).c_str());
    }
    if (!track_.row) return;
    lv_label_set_text(track_.title, track.title.c_str());
    lv_label_set_text(track_.artist, track.artist.c_str());
    lv_obj_set_hidden(track_.artist, track.artist.empty());
    const bool shown = !track.title.empty() || !track.artist.empty() || pc_.cover();
    skin.showTrack(track_, mediaKeys_, shown);
}

void PcDeckApp::showCover() {
    if (!track_.row) {
        coverRevision_ = pc_.coverRevision();
        return;
    }
    if (coverRevision_ != pc_.coverRevision()) {
        coverRevision_ = pc_.coverRevision();
        nextCover_.reset();  // Se si stava aprendo la precedente, il risultato non serve più.
        lv_image_set_src(track_.cover, nullptr);
        cover_.reset();
        showTrack();
        if (!pc_.cover()) return;
        nextCover_ = std::make_shared<Cover>();
        nextCover_->image = pc_.cover();
        hal_.runInBackground([cover = nextCover_] {
            cover->good = decodePhoto(cover->image->data.get(), cover->image->size,
                                      cover->photo) == PhotoError::None;
            cover->done = true;
        });
    }
    if (!nextCover_ || !nextCover_->done) return;
    cover_ = std::exchange(nextCover_, nullptr);
    if (!cover_->good) return;
    const Photo::Level& photo = cover_->photo.levels[0];
    lv_image_header_t& header = cover_->picture.header;
    header.magic = LV_IMAGE_HEADER_MAGIC;
    header.cf = LV_COLOR_FORMAT_RGB565;
    header.w = static_cast<uint32_t>(photo.width);
    header.h = static_cast<uint32_t>(photo.height);
    header.stride = static_cast<uint32_t>(photo.width) * sizeof(uint16_t);
    cover_->picture.data = reinterpret_cast<const uint8_t*>(photo.pixels.get());
    cover_->picture.data_size = header.stride * header.h;
    lv_image_set_src(track_.cover, &cover_->picture);
    lv_image_set_inner_align(track_.cover, LV_IMAGE_ALIGN_CENTER);
}

void PcDeckApp::showNotice(const char* text, uint32_t nowMs) {
    lv_label_set_text(notice_, text);
    lv_obj_set_hidden(notice_, false);
    noticeMs_ = nowMs;
}

// --- Eventi -----------------------------------------------------------------

void PcDeckApp::onSliderChanged(lv_event_t* event) {
    lv_obj_t* object = lv_event_get_target_obj(event);
    auto* slider = static_cast<Slider*>(lv_obj_get_user_data(object));
    slider->pending = lv_slider_get_value(object);
    slider->touched = true;
    slider->touchedMs = lv_tick_get();
    ui::skin().showSlider(slider->view, slider->pending);
}

void PcDeckApp::onMuteClicked(lv_event_t* event) {
    PcLink& pc = static_cast<PcDeckApp*>(lv_event_get_user_data(event))->pc_;
    pc.setMute(!pc.state().mute);
}

void PcDeckApp::onMediaClicked(lv_event_t* event) {
    const auto key = reinterpret_cast<uintptr_t>(
        lv_obj_get_user_data(lv_event_get_current_target_obj(event)));
    static_cast<PcDeckApp*>(lv_event_get_user_data(event))
        ->pc_.pressMedia(static_cast<MediaKey>(key));
}

void PcDeckApp::onAppClicked(lv_event_t* event) {
    auto* self = static_cast<PcDeckApp*>(lv_event_get_user_data(event));
    lv_obj_t* button = lv_event_get_current_target_obj(event);
    self->pc_.launch(reinterpret_cast<size_t>(lv_obj_get_user_data(button)));
}

void PcDeckApp::onPadTouched(lv_event_t* event) {
    auto* self = static_cast<PcDeckApp*>(lv_event_get_user_data(event));
    lv_timer_t* reading = lv_indev_get_read_timer(lv_indev_active());
    const uint32_t now = lv_tick_get();
    switch (lv_event_get_code(event)) {
        case LV_EVENT_PRESSED:
            lv_timer_set_period(reading, kPadReadMs);
            self->trackpad_.begin(now);
            break;
        case LV_EVENT_PRESSING: {
            TouchPoint points[2]{};
            const int count = self->hal_.touches(points);
            self->trackpad_.track({{points[0].x, points[0].y}, {points[1].x, points[1].y}}, count,
                                  now);
            break;
        }
        default:
            lv_timer_set_period(reading, LV_DEF_REFR_PERIOD);
            if (lv_event_get_code(event) == LV_EVENT_RELEASED) {
                self->trackpad_.end(now);
            } else {
                self->trackpad_.cancel();
            }
            break;
    }
}
