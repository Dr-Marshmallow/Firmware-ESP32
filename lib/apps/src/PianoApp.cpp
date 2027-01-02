#include "PianoApp.h"

#include <algorithm>
#include <iterator>

#include "Draw.h"
#include "UiLayout.h"

namespace {
constexpr char kOctaveKey[] = "piano-octave";
constexpr char kVolumeKey[] = "piano-volume";
constexpr int kMinOctave = 2;
constexpr int kMaxOctave = 6;
constexpr int kDefaultOctave = 4;  // Quella del Do centrale.
constexpr int kDefaultVolume = 60;

constexpr int32_t kButtonWidth = 46;
constexpr int32_t kButtonHeight = 40;
constexpr uint32_t kTouchMs = 10;  ///< Tra due letture del tocco: più spesso del solito.

constexpr int kWhites = 8;
constexpr int kOctaveKeys = 12;

struct Key {
    const char* name;  ///< nullptr per i tasti neri.
    int white;         ///< Posizione, o quella del tasto bianco alla sinistra di un nero.
};
constexpr Key kLayout[] = {{"Do", 0}, {nullptr, 0}, {"Re", 1},  {nullptr, 1}, {"Mi", 2},
                           {"Fa", 3}, {nullptr, 3}, {"Sol", 4}, {nullptr, 4}, {"La", 5},
                           {nullptr, 5}, {"Si", 6}, {"Do", 7}};

struct Look {
    uint32_t white, black, line, pressedWhite, pressedBlack;
    int32_t radius;
};
/// Nell'ordine di ui::Style.
constexpr Look kLooks[] = {
    {0xFAFAFA, 0x212121, 0x6B757D, 0x90CAF9, 0x1976D2, 5},
    {0xFFFFFF, 0x14202B, 0x14202B, 0xC5D86D, 0x8FA23A, 0},
    {0xF3ECDC, 0x15181B, 0x7A7263, 0xFF7A45, 0xB84A20, 4},
    {0xFFFFFF, 0x161B22, 0x161B22, 0xF3B8BF, 0xB3152B, 5},
    {0xD6DFB4, 0x18220F, 0x18220F, 0xAAB884, 0x4B5A34, 0},
};
static_assert(std::size(kLooks) == ui::kStyleCount);

const Look& look() { return kLooks[static_cast<size_t>(ui::style())]; }

void setTouchPeriod(uint32_t ms) {
    if (lv_indev_t* indev = lv_indev_get_next(nullptr)) {
        lv_timer_set_period(lv_indev_get_read_timer(indev), ms);
    }
}
}  // namespace

void PianoApp::onStart(lv_obj_t* parent) {
    static_assert(std::size(kLayout) == kKeys);
    lv_obj_set_scrollable(parent, false);
    synth_ = std::make_unique<PianoSynth>(Hal::kSpeakerRate);
    octave_ = std::clamp<int>(hal_.loadInt(kOctaveKey, kDefaultOctave), kMinOctave, kMaxOctave);
    savedOctave_ = octave_;
    volume_ = std::clamp<int>(hal_.loadInt(kVolumeKey, kDefaultVolume), 0, 100);
    savedVolume_ = volume_;
    synth_->setVolume(volume_);
    if (!hal_.startSpeaker(*synth_)) {
        synth_.reset();
        lv_obj_t* label = lv_label_create(parent);
        lv_label_set_text(label, "L'audio della scheda non risponde");
        lv_obj_set_width(label, lv_pct(90));
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(label);
        return;
    }

    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(parent, ui::skin().metrics.gap, 0);
    // I tasti arrivano fino ai bordi dello schermo: più larghi sono, meglio si suona.
    const int32_t padding = ui::skin().metrics.padding;
    lv_obj_set_style_pad_all(parent, 0, 0);
    lv_obj_set_style_pad_top(parent, padding, 0);

    createControls(parent);

    keyboard_ = ui::createPlain(parent, lv_pct(100), 0);
    lv_obj_set_flex_grow(keyboard_, 1);
    lv_obj_set_scrollable(keyboard_, false);
    lv_obj_add_event_cb(
        keyboard_,
        [](lv_event_t* event) {
            static_cast<PianoApp*>(lv_event_get_user_data(event))
                ->drawKeys(lv_event_get_layer(event));
        },
        LV_EVENT_DRAW_MAIN, this);

    showOctave();
    setVolume(volume_);
    setTouchPeriod(kTouchMs);
}

void PianoApp::createControls(lv_obj_t* parent) {
    ui::Skin& skin = ui::skin();
    const int32_t gap = std::max<int32_t>(skin.metrics.gap, 4);
    const bool landscape = ui::isLandscape();
    lv_obj_t* controls =
        ui::createFlow(parent, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN, lv_pct(100),
                       LV_SIZE_CONTENT, gap);
    lv_obj_set_style_pad_hor(controls, skin.metrics.padding, 0);
    lv_obj_set_flex_align(controls, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);

    lv_obj_t* octaves = ui::createFlow(controls, LV_FLEX_FLOW_ROW, landscape ? 166 : lv_pct(100),
                                       LV_SIZE_CONTENT, 0);
    lv_obj_set_flex_align(octaves, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    octaveButtons_[0] = createOctaveButton(octaves, LV_SYMBOL_LEFT, [](lv_event_t* event) {
        static_cast<PianoApp*>(lv_event_get_user_data(event))->changeOctave(-1);
    });
    octaveLabel_ = ui::createLabel(octaves, "", skin.fonts.text, skin.colors.text);
    lv_obj_set_flex_grow(octaveLabel_, 1);
    lv_obj_set_style_text_align(octaveLabel_, LV_TEXT_ALIGN_CENTER, 0);
    octaveButtons_[1] = createOctaveButton(octaves, LV_SYMBOL_RIGHT, [](lv_event_t* event) {
        static_cast<PianoApp*>(lv_event_get_user_data(event))->changeOctave(1);
    });

    lv_obj_t* volume = ui::createPlain(controls, lv_pct(100), LV_SIZE_CONTENT);
    if (landscape) lv_obj_set_flex_grow(volume, 1);
    lv_obj_set_scrollable(volume, false);
    volumeSlider_ = skin.createSlider(volume, "Volume", LV_SYMBOL_VOLUME_MAX, 0, 100, false);
    lv_obj_add_event_cb(
        volumeSlider_.slider,
        [](lv_event_t* event) {
            static_cast<PianoApp*>(lv_event_get_user_data(event))
                ->setVolume(static_cast<int>(lv_slider_get_value(lv_event_get_target_obj(event))));
        },
        LV_EVENT_VALUE_CHANGED, this);
}

lv_obj_t* PianoApp::createOctaveButton(lv_obj_t* parent, const char* symbol,
                                        lv_event_cb_t handler) {
    const ui::Skin& skin = ui::skin();
    lv_obj_t* button = lv_button_create(parent);
    lv_obj_set_size(button, kButtonWidth, kButtonHeight);
    lv_obj_t* label = lv_label_create(button);
    lv_label_set_text(label, symbol);
    lv_obj_set_style_text_font(label, skin.fonts.smallIcon, 0);
    lv_obj_center(label);
    lv_obj_add_event_cb(button, handler, LV_EVENT_CLICKED, this);
    return button;
}

void PianoApp::changeOctave(int step) {
    press({});
    octave_ = std::clamp(octave_ + step, kMinOctave, kMaxOctave);
    showOctave();
}

void PianoApp::showOctave() {
    lv_label_set_text_fmt(octaveLabel_, "Ottava %d", octave_);
    lv_obj_set_disabled(octaveButtons_[0], octave_ == kMinOctave);
    lv_obj_set_disabled(octaveButtons_[1], octave_ == kMaxOctave);
}

void PianoApp::setVolume(int percent) {
    volume_ = percent;
    synth_->setVolume(percent);
    ui::skin().showSlider(volumeSlider_, percent);
}

void PianoApp::onTick(uint32_t) {
    if (!synth_) return;
    Pressed pressed{};
    // Un dito partito dal volume o dal tasto Indietro non suona passando sui tasti.
    if (lv_obj_has_state(keyboard_, LV_STATE_PRESSED)) {
        TouchPoint points[2];
        const int count = hal_.touches(points);
        for (int i = 0; i < count; ++i) {
            const int key = keyAt(points[i].x, points[i].y);
            if (key >= 0) pressed[static_cast<size_t>(key)] = true;
        }
    }
    press(pressed);
}

void PianoApp::press(const Pressed& pressed) {
    for (int key = 0; key < kKeys; ++key) {
        const auto at = static_cast<size_t>(key);
        if (pressed[at] == pressed_[at]) continue;
        const int note = PianoSynth::kMiddleC + (octave_ - kDefaultOctave) * kOctaveKeys + key;
        if (pressed[at]) {
            synth_->press(note);
        } else {
            synth_->release(note);
        }
        pressed_[at] = pressed[at];
        const lv_area_t area = keyArea(key);
        lv_obj_invalidate_area(keyboard_, &area);
    }
}

void PianoApp::onStop() {
    if (!synth_) return;
    setTouchPeriod(LV_DEF_REFR_PERIOD);
    hal_.stopSpeaker();
    if (octave_ != savedOctave_) hal_.saveInt(kOctaveKey, octave_);
    if (volume_ != savedVolume_) hal_.saveInt(kVolumeKey, volume_);
}

lv_area_t PianoApp::keyArea(int key) const {
    const lv_area_t area = ui::areaOf(keyboard_);
    const int32_t width = lv_area_get_width(&area);
    const Key& item = kLayout[key];
    const int32_t right = area.x1 + width * (item.white + 1) / kWhites;
    if (item.name) return {area.x1 + width * item.white / kWhites, area.y1, right - 1, area.y2};
    const int32_t half = width / kWhites * 3 / 10;
    return {right - half, area.y1, right + half - 1,
            area.y1 + lv_area_get_height(&area) * 3 / 5};
}

int PianoApp::keyAt(int x, int y) const {
    const auto contains = [&](const lv_area_t& area, int32_t margin) {
        return x >= area.x1 - margin && x <= area.x2 + margin && y >= area.y1 &&
               y <= area.y2 + margin;
    };
    // I neri stanno sopra i bianchi e, più stretti, si prendono anche appena fuori dal bordo.
    for (int key = 0; key < kKeys; ++key) {
        if (!kLayout[key].name && contains(keyArea(key), 3)) return key;
    }
    for (int key = 0; key < kKeys; ++key) {
        if (kLayout[key].name && contains(keyArea(key), 0)) return key;
    }
    return -1;
}

void PianoApp::drawKeys(lv_layer_t* layer) const {
    const Look& colors = look();
    const lv_font_t* font = ui::skin().fonts.small;
    for (int key = 0; key < kKeys; ++key) {
        const Key& item = kLayout[key];
        if (!item.name) continue;
        lv_area_t area = keyArea(key);
        area.y1 -= colors.radius;  // In alto il tasto continua: si arrotonda solo in basso.
        const bool pressed = pressed_[static_cast<size_t>(key)];
        ui::drawBox(layer, area, lv_color_hex(pressed ? colors.pressedWhite : colors.white),
                    colors.radius);
        ui::drawFrame(layer, area, lv_color_hex(colors.line), 1, colors.radius);
        lv_draw_label_dsc_t text;
        lv_draw_label_dsc_init(&text);
        text.font = font;
        text.color = lv_color_hex(colors.black);
        text.align = LV_TEXT_ALIGN_CENTER;
        text.text = item.name;
        area.y1 = area.y2 - lv_font_get_line_height(font) - 6;
        lv_draw_label(layer, &text, &area);
    }
    for (int key = 0; key < kKeys; ++key) {
        if (kLayout[key].name) continue;
        lv_area_t area = keyArea(key);
        area.y1 -= colors.radius;
        const bool pressed = pressed_[static_cast<size_t>(key)];
        ui::drawBox(layer, area, lv_color_hex(pressed ? colors.pressedBlack : colors.black),
                    colors.radius);
    }
}
