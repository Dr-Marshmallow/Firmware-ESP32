#include "PcDeckApp.h"

#include <string>

#include "UiFonts.h"
#include "UiLayout.h"

namespace {
constexpr uint32_t kSendIntervalMs = 60;
constexpr uint32_t kHoldMs = 1500;
constexpr uint32_t kNoticeMs = 4000;
constexpr int32_t kTabBarHeight = 38;
constexpr int kMinBrightness = 5;
/// Lettura del touch mentre si usa il trackpad: quella normale darebbe un puntatore a scatti.
constexpr uint32_t kPadReadMs = 8;

void makeColumn(lv_obj_t* page, int32_t gap) {
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(page, gap, 0);
    lv_obj_set_style_pad_all(page, 10, 0);
}

lv_obj_t* createRow(lv_obj_t* parent) {
    lv_obj_t* row = lv_obj_create(parent);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    return row;
}

/// Blocco della scheda Monitor: un titolo e le sue barre.
lv_obj_t* createBlock(lv_obj_t* page) {
    lv_obj_t* block = lv_obj_create(page);
    lv_obj_remove_style_all(block);
    lv_obj_set_size(block, lv_pct(100), LV_SIZE_CONTENT);
    if (ui::isLandscape()) lv_obj_set_flex_grow(block, 1);
    lv_obj_set_flex_flow(block, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(block, 5, 0);
    return block;
}

/// Tonalità scure, su cui il testo bianco resta leggibile.
lv_color_t levelColor(int value) {
    if (value >= 80) return lv_palette_darken(LV_PALETTE_RED, 2);
    if (value >= 50) return lv_palette_darken(LV_PALETTE_ORANGE, 3);
    return lv_palette_darken(LV_PALETTE_GREEN, 2);
}
}  // namespace

// --- Costruzione dell'interfaccia -------------------------------------------

void PcDeckApp::onStart(lv_obj_t* parent) {
    lv_obj_set_style_pad_all(parent, 0, 0);

    waiting_ = lv_label_create(parent);
    lv_label_set_text(waiting_,
                      LV_SYMBOL_USB
                      "\n\nIn attesa del PC\n\nCollega la scheda via USB. Su un PC nuovo apri l'unità PC Deck e avvia l'installazione.");
    lv_obj_set_width(waiting_, 200);
    lv_obj_set_style_text_align(waiting_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(waiting_);

    tabs_ = lv_tabview_create(parent);
    lv_tabview_set_tab_bar_position(tabs_, LV_DIR_BOTTOM);
    lv_tabview_set_tab_bar_size(tabs_, kTabBarHeight);
    // Lo scorrimento laterale tra le schede si confonderebbe con i cursori.
    lv_obj_set_scrollable(lv_tabview_get_content(tabs_), false);

    buildMonitor(lv_tabview_add_tab(tabs_, "Monitor"));
    buildMedia(lv_tabview_add_tab(tabs_, "Media"));
    appsPage_ = lv_tabview_add_tab(tabs_, "App");
    buildTrackpad(lv_tabview_add_tab(tabs_, "Trackpad"));
    // In verticale quattro schede uguali non bastano per "Trackpad": ognuna segue il suo nome.
    lv_obj_t* bar = lv_tabview_get_tab_bar(tabs_);
    lv_obj_update_layout(bar);
    for (uint32_t i = 0; i < lv_obj_get_child_count(bar); ++i) {
        lv_obj_t* tab = lv_obj_get_child(bar, static_cast<int32_t>(i));
        lv_obj_set_style_pad_hor(tab, 0, 0);
        lv_obj_set_flex_grow(tab,
                             static_cast<uint8_t>(lv_obj_get_width(lv_obj_get_child(tab, 0)) + 12));
    }

    notice_ = lv_label_create(parent);
    lv_obj_set_width(notice_, 220);
    lv_obj_set_style_text_align(notice_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(notice_, lv_palette_darken(LV_PALETTE_RED, 3), 0);
    lv_obj_set_style_bg_opa(notice_, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(notice_, 8, 0);
    lv_obj_set_style_radius(notice_, 6, 0);
    lv_obj_align(notice_, LV_ALIGN_BOTTOM_MID, 0, -kTabBarHeight - 6);
    lv_obj_set_hidden(notice_, true);

    // Gli errori precedenti all'apertura non interessano più; il resto va mostrato subito.
    errorRevision_ = pc_.errorRevision();
    rebuildApps();
    showClaude();
    onTick(lv_tick_get());
}

void PcDeckApp::buildMonitor(lv_obj_t* page) {
    // Due blocchi divisi da una linea: uno sotto l'altro in verticale, affiancati in orizzontale.
    const bool landscape = ui::isLandscape();
    lv_obj_set_flex_flow(page, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_gap(page, landscape ? 8 : 10, 0);
    lv_obj_set_style_pad_hor(page, 10, 0);
    lv_obj_set_style_pad_ver(page, 8, 0);

    lv_obj_t* computer = createBlock(page);
    lv_label_set_text(lv_label_create(computer), "PC");
    cpu_ = createMeter(computer, "CPU", false);
    gpu_ = createMeter(computer, "GPU", false);
    ram_ = createMeter(computer, "RAM", false);

    lv_obj_t* line = lv_obj_create(page);
    lv_obj_remove_style_all(line);
    lv_obj_set_size(line, landscape ? 1 : lv_pct(100), landscape ? lv_pct(100) : 1);
    lv_obj_set_style_bg_color(line, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);

    lv_obj_t* claude = createBlock(page);
    claudeTitle_ = lv_label_create(claude);
    lv_obj_set_width(claudeTitle_, lv_pct(100));
    session_ = createMeter(claude, "5 ore", true);
    week_ = createMeter(claude, "Settimana", true);
}

void PcDeckApp::buildMedia(lv_obj_t* page) {
    makeColumn(page, 10);
    lv_obj_set_scrollable(page, false);

    createSlider(volume_, page, "Volume", &PcLink::setVolume);
    createSlider(brightness_, page, "Luminosità", &PcLink::setBrightness);
    // A zero alcuni schermi si spengono del tutto.
    lv_slider_set_range(brightness_.slider, kMinBrightness, 100);

    lv_obj_t* keys = createRow(page);
    lv_obj_set_style_pad_column(keys, 6, 0);
    const auto addKey = [&](const char* symbol, lv_event_cb_t onClicked) {
        lv_obj_t* key = lv_button_create(keys);
        lv_obj_set_flex_grow(key, 1);
        lv_obj_set_height(key, ui::isLandscape() ? 46 : 60);
        lv_obj_set_style_pad_hor(key, 0, 0);
        lv_obj_add_event_cb(key, onClicked, LV_EVENT_CLICKED, this);
        lv_obj_t* icon = lv_label_create(key);
        lv_label_set_text(icon, symbol);
        lv_obj_set_style_text_font(icon, &ui_font_20, 0);
        lv_obj_center(icon);
        return icon;
    };
    muteIcon_ = addKey(LV_SYMBOL_VOLUME_MAX, onMuteClicked);
    // Il PC non comunica se qualcosa è in riproduzione: il tasto centrale mostra entrambi.
    constexpr const char* kSymbols[] = {LV_SYMBOL_PREV, LV_SYMBOL_PLAY LV_SYMBOL_PAUSE,
                                        LV_SYMBOL_NEXT};
    for (size_t i = 0; i < 3; ++i) {
        lv_obj_t* icon = addKey(kSymbols[i], onMediaClicked);
        lv_obj_set_user_data(lv_obj_get_parent(icon), reinterpret_cast<void*>(i));
    }
}

void PcDeckApp::buildTrackpad(lv_obj_t* page) {
    lv_obj_set_style_pad_all(page, 8, 0);
    lv_obj_set_scrollable(page, false);
    lv_obj_t* pad = lv_obj_create(page);
    lv_obj_remove_style_all(pad);
    lv_obj_set_size(pad, lv_pct(100), lv_pct(100));
    lv_obj_set_scrollable(pad, false);
    lv_obj_set_style_radius(pad, 10, 0);
    lv_obj_set_style_bg_color(pad, lv_palette_darken(LV_PALETTE_BLUE_GREY, 4), 0);
    lv_obj_set_style_bg_opa(pad, LV_OPA_COVER, 0);
    for (const lv_event_code_t code :
         {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST}) {
        lv_obj_add_event_cb(pad, onPadTouched, code, this);
    }
    padHint_ = lv_label_create(pad);
    lv_obj_set_width(padHint_, lv_pct(90));
    lv_obj_set_style_text_align(padHint_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(padHint_, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_center(padHint_);
}

void PcDeckApp::rebuildApps() {
    appsRevision_ = pc_.appsRevision();
    lv_obj_clean(appsPage_);
    lv_obj_set_flex_flow(appsPage_, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_all(appsPage_, ui::gridGap(), 0);
    lv_obj_set_style_pad_gap(appsPage_, ui::gridGap(), 0);

    if (pc_.apps().empty()) {
        lv_obj_t* label = lv_label_create(appsPage_);
        lv_obj_set_width(label, lv_pct(100));
        lv_label_set_text(label, "Aggiungi le applicazioni nel file config.toml sul PC.");
        return;
    }
    for (size_t i = 0; i < pc_.apps().size(); ++i) {
        lv_obj_t* button = lv_button_create(appsPage_);
        lv_obj_set_size(button, ui::gridItemWidth(), 52);
        lv_obj_set_style_bg_color(button, lv_palette_darken(LV_PALETTE_BLUE_GREY, 3), 0);
        lv_obj_set_style_pad_all(button, 4, 0);
        lv_obj_set_user_data(button, reinterpret_cast<void*>(i));
        lv_obj_add_event_cb(button, onAppClicked, LV_EVENT_CLICKED, this);
        lv_obj_t* name = lv_label_create(button);
        lv_label_set_text(name, pc_.apps()[i].c_str());
        lv_obj_set_width(name, lv_pct(100));
        lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(name);
    }
}

void PcDeckApp::createSlider(Slider& slider, lv_obj_t* parent, const char* name,
                             bool (PcLink::*send)(int)) {
    slider.name = name;
    slider.send = send;
    // Una barra alta e larga quanto la pagina, con il nome all'interno: si regola con il dito
    // in un punto qualsiasi.
    slider.slider = lv_slider_create(parent);
    lv_obj_set_size(slider.slider, lv_pct(100), ui::isLandscape() ? 38 : 50);
    for (const lv_part_t part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
        lv_obj_set_style_radius(slider.slider, 8, part);
    }
    lv_obj_set_style_bg_opa(slider.slider, LV_OPA_TRANSP, LV_PART_KNOB);
    slider.label = lv_label_create(slider.slider);
    lv_obj_set_style_text_color(slider.label, lv_color_white(), 0);
    lv_obj_align(slider.label, LV_ALIGN_LEFT_MID, 12, 0);
    lv_obj_set_user_data(slider.slider, &slider);
    lv_obj_add_event_cb(slider.slider, onSliderChanged, LV_EVENT_VALUE_CHANGED, this);
    showSlider(slider, kUnknown);
}

PcDeckApp::Meter PcDeckApp::createMeter(lv_obj_t* parent, const char* name, bool withNote) {
    // Il nome e il valore stanno dentro la barra, come nei cursori della scheda Media.
    Meter meter;
    meter.bar = lv_bar_create(parent);
    lv_obj_set_size(meter.bar, lv_pct(100), ui::isLandscape() && !withNote ? 32 : 20);
    for (const lv_part_t part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
        lv_obj_set_style_radius(meter.bar, 6, part);
    }
    const auto addText = [&meter](const char* text, lv_align_t align, int32_t x) {
        lv_obj_t* label = lv_label_create(meter.bar);
        lv_label_set_text(label, text);
        lv_obj_set_style_text_color(label, lv_color_white(), 0);
        lv_obj_align(label, align, x, 0);
        return label;
    };
    addText(name, LV_ALIGN_LEFT_MID, 6);
    meter.value = addText("n/d", LV_ALIGN_RIGHT_MID, -6);
    if (withNote) {
        meter.note = lv_label_create(parent);
        lv_obj_set_width(meter.note, lv_pct(100));
        lv_label_set_text(meter.note, "");
        lv_obj_set_style_margin_top(meter.note, -3, 0);
    }
    return meter;
}

// --- Aggiornamento ----------------------------------------------------------

void PcDeckApp::onStop() { trackpad_.cancel(); }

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
    showMeter(cpu_, state.cpu, state.temperature);
    showMeter(gpu_, state.gpu, state.gpuTemperature);
    showMeter(ram_, state.ram);
}

void PcDeckApp::updateSlider(Slider& slider, int value, uint32_t nowMs) {
    if (lv_slider_is_dragged(slider.slider)) return;
    if (slider.touched && nowMs - slider.touchedMs < kHoldMs) return;
    slider.touched = false;
    showSlider(slider, value);
}

void PcDeckApp::showSlider(const Slider& slider, int value) {
    lv_obj_set_disabled(slider.slider, value == kUnknown);
    if (value == kUnknown) {
        lv_label_set_text_fmt(slider.label, "%s: n/d", slider.name);
        return;
    }
    lv_label_set_text_fmt(slider.label, "%s: %d%%", slider.name, value);
    lv_slider_set_value(slider.slider, value, LV_ANIM_OFF);
}

void PcDeckApp::showMeter(const Meter& meter, int percent, int temperature) {
    std::string text = percent == kUnknown ? "n/d" : std::to_string(percent) + "%";
    if (temperature != kUnknown) text = std::to_string(temperature) + " °C   " + text;
    lv_label_set_text(meter.value, text.c_str());
    lv_bar_set_value(meter.bar, percent == kUnknown ? 0 : percent, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(meter.bar, levelColor(percent), LV_PART_INDICATOR);
}

void PcDeckApp::showPadHint() {
    const char* text = "Per usare il trackpad aggiorna PC Deck sul PC";
    if (trackpad_.twoFingers()) {
        text = "Due dita";  // Conferma che il touch le distingue.
    } else if (pc_.state().mouse) {
        text = "Un dito: sposta il puntatore, tocca per il clic sinistro\n\n"
               "Tocca, ritocca subito e muovi: trascina\n\n"
               "Due dita: scorri la pagina, tocca per il clic destro";
    }
    if (text == padText_) return;  // Ridisegnare a ogni giro rallenterebbe il puntatore.
    padText_ = text;
    lv_label_set_text_static(padHint_, text);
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
        claudeTitle_, failed ? lv_palette_main(LV_PALETTE_AMBER) : lv_color_white(), 0);

    const auto show = [](const Meter& meter, const UsageWindow& window) {
        showMeter(meter, window.percent);
        if (window.reset.empty()) {
            lv_label_set_text(meter.note, "");
        } else {
            lv_label_set_text_fmt(meter.note, "Reset: %s", window.reset.c_str());
        }
    };
    show(session_, usage.session);
    show(week_, usage.week);
}

void PcDeckApp::showNotice(const char* text, uint32_t nowMs) {
    lv_label_set_text(notice_, text);
    lv_obj_set_hidden(notice_, false);
    noticeMs_ = nowMs;
}

// --- Eventi -----------------------------------------------------------------

void PcDeckApp::onSliderChanged(lv_event_t* event) {
    auto* self = static_cast<PcDeckApp*>(lv_event_get_user_data(event));
    lv_obj_t* object = lv_event_get_target_obj(event);
    auto* slider = static_cast<Slider*>(lv_obj_get_user_data(object));
    slider->pending = lv_slider_get_value(object);
    slider->touched = true;
    slider->touchedMs = lv_tick_get();
    self->showSlider(*slider, slider->pending);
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
