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

/// Gruppo di controlli: in orizzontale due gruppi stanno fianco a fianco.
lv_obj_t* createGroup(lv_obj_t* page) {
    lv_obj_t* group = lv_obj_create(page);
    lv_obj_remove_style_all(group);
    lv_obj_set_size(group, ui::isLandscape() ? 140 : lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(group, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(group, 6, 0);
    return group;
}

lv_color_t levelColor(int value) {
    if (value >= 80) return lv_palette_main(LV_PALETTE_RED);
    if (value >= 50) return lv_palette_main(LV_PALETTE_AMBER);
    return lv_palette_main(LV_PALETTE_GREEN);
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
    buildClaude(lv_tabview_add_tab(tabs_, "Claude"));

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
    makeColumn(page, ui::isLandscape() ? 14 : 24);
    lv_obj_set_scrollable(page, false);
    cpu_ = createMeter(page, "CPU", false);
    gpu_ = createMeter(page, "GPU", false);
    ram_ = createMeter(page, "RAM", false);
}

void PcDeckApp::buildMedia(lv_obj_t* page) {
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_all(page, ui::kPadding, 0);
    lv_obj_set_style_pad_row(page, 18, 0);
    lv_obj_set_style_pad_column(page, 20, 0);
    lv_obj_set_scrollable(page, false);

    lv_obj_t* controls = createGroup(page);
    createSlider(volume_, controls, "Volume", &PcLink::setVolume);
    lv_obj_t* mute = lv_button_create(lv_obj_get_parent(volume_.slider));
    lv_obj_set_size(mute, 38, 30);
    lv_obj_add_event_cb(mute, onMuteClicked, LV_EVENT_CLICKED, this);
    muteIcon_ = lv_label_create(mute);
    lv_label_set_text(muteIcon_, LV_SYMBOL_VOLUME_MAX);
    lv_obj_center(muteIcon_);

    createSlider(brightness_, controls, "Luminosità", &PcLink::setBrightness);
    // A zero alcuni schermi si spengono del tutto.
    lv_slider_set_range(brightness_.slider, kMinBrightness, 100);

    lv_obj_t* keys = createRow(createGroup(page));
    lv_obj_set_style_pad_column(keys, 6, 0);
    // Il PC non comunica se qualcosa è in riproduzione: il tasto centrale mostra entrambi.
    constexpr const char* kSymbols[] = {LV_SYMBOL_PREV, LV_SYMBOL_PLAY LV_SYMBOL_PAUSE,
                                        LV_SYMBOL_NEXT};
    for (size_t i = 0; i < 3; ++i) {
        lv_obj_t* key = lv_button_create(keys);
        lv_obj_set_flex_grow(key, 1);
        lv_obj_set_height(key, ui::isLandscape() ? 104 : 60);
        lv_obj_set_style_pad_hor(key, 0, 0);
        lv_obj_set_user_data(key, reinterpret_cast<void*>(i));
        lv_obj_add_event_cb(key, onMediaClicked, LV_EVENT_CLICKED, this);
        lv_obj_t* icon = lv_label_create(key);
        lv_label_set_text(icon, kSymbols[i]);
        lv_obj_set_style_text_font(icon, &ui_font_20, 0);
        lv_obj_center(icon);
    }
}

void PcDeckApp::buildClaude(lv_obj_t* page) {
    makeColumn(page, 22);
    claudeError_ = lv_label_create(page);
    lv_obj_set_width(claudeError_, lv_pct(100));
    session_ = createMeter(page, "Limite di 5 ore", true);
    week_ = createMeter(page, "Limite settimanale", true);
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
    slider.label = lv_label_create(parent);

    lv_obj_t* row = createRow(parent);
    lv_obj_set_height(row, 30);
    lv_obj_set_style_pad_left(row, 10, 0);
    lv_obj_set_style_pad_column(row, 18, 0);
    slider.slider = lv_slider_create(row);
    lv_obj_set_flex_grow(slider.slider, 1);
    lv_obj_set_user_data(slider.slider, &slider);
    lv_obj_add_event_cb(slider.slider, onSliderChanged, LV_EVENT_VALUE_CHANGED, this);
    showSlider(slider, kUnknown);
}

PcDeckApp::Meter PcDeckApp::createMeter(lv_obj_t* parent, const char* name, bool withNote) {
    lv_obj_t* box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(box, 4, 0);

    Meter meter;
    lv_obj_t* row = createRow(box);
    lv_label_set_text(lv_label_create(row), name);
    meter.value = lv_label_create(row);
    lv_label_set_text(meter.value, "n/d");
    meter.bar = lv_bar_create(box);
    lv_obj_set_size(meter.bar, lv_pct(100), 12);
    if (withNote) {
        meter.note = lv_label_create(box);
        lv_label_set_text(meter.note, "");
    }
    return meter;
}

// --- Aggiornamento ----------------------------------------------------------

void PcDeckApp::onTick(uint32_t nowMs) {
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

void PcDeckApp::showClaude() {
    claudeRevision_ = pc_.claudeRevision();
    const ClaudeUsage& usage = pc_.claude();
    lv_label_set_text(claudeError_, usage.error.c_str());
    lv_obj_set_hidden(claudeError_, usage.error.empty());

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
