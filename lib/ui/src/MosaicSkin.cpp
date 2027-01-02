#include <cstring>
#include <iterator>

#include "Draw.h"
#include "Skin.h"
#include "UiFonts.h"
#include "UiLayout.h"

// Mosaico: riquadri colorati a tutto schermo, che si riempiono con i valori.
namespace ui {
namespace {
const lv_color_t kNight = lv_color_hex(0x14202B);
const lv_color_t kTab = lv_color_hex(0x2B3B49);
const lv_color_t kWhite = lv_color_hex(0xFFFFFF);
const lv_color_t kPlain = lv_color_hex(0xE7EBE6);
const lv_color_t kBlue = lv_color_hex(0x7FBDEB);
const lv_color_t kCoral = lv_color_hex(0xF47B62);
const lv_color_t kYellow = lv_color_hex(0xF6C643);
const lv_color_t kViolet = lv_color_hex(0xBBA6EA);
const lv_color_t kGreen = lv_color_hex(0x7CCBA2);
constexpr int32_t kGap = 3;

lv_color_t tileColor(const char* appId) {
    struct Tile {
        const char* id;
        lv_color_t color;
    };
    static const Tile kTiles[] = {
        {"pc-deck", kBlue},    {"screen-saver", kCoral}, {"games", kYellow},
        {"settings", kPlain},  {"led", kViolet},         {"sd-card", kGreen},
        {"camera", lv_color_hex(0xF5A35C)},              {"sound-meter", lv_color_hex(0xF0A3C0)},
        {"piano", lv_color_hex(0xC5D86D)},
    };
    for (const Tile& tile : kTiles) {
        if (std::strcmp(tile.id, appId) == 0) return tile.color;
    }
    return kPlain;
}

/// Versione chiara di un colore, per la parte vuota dei riquadri.
lv_color_t tint(lv_color_t color) { return lv_color_mix(color, kWhite, 97); }

class MosaicSkin : public FlatSkin {
public:
    MosaicSkin()
        : FlatSkin("Mosaico",
                   {&ui_mosaic_small, &ui_mosaic_text, &ui_mosaic_title, &ui_mosaic_value,
                    &ui_mosaic_huge, &ui_mosaic_icons, &ui_mosaic_icons, &ui_mosaic_icons_large},
                   {kNight, kWhite, lv_color_hex(0xB4C0CA), lv_color_hex(0x3D4F5E),
                    lv_color_hex(0x22313F), kYellow, kWhite},
                   {38, 42, 0, kGap, 0}) {
        swatch[0] = kNight;
        swatch[1] = kBlue;
        swatch[2] = kCoral;
        swatch[3] = kYellow;
    }

    void enter(const char* appId) override {
        // Il colore delle impostazioni è quello dei pulsanti neutri: i suoi strumenti sono viola.
        accent_ = !appId || std::strcmp(appId, "settings") == 0 ? kViolet : tileColor(appId);
        lv_style_set_bg_color(&normal_, accent_);
        lv_style_set_bg_color(&pressed_, tint(accent_));
    }
    lv_color_t accent() const override { return accent_; }
    lv_color_t levelColor(Level level) const override {
        return level == Level::High ? kCoral : level == Level::Medium ? kYellow : kGreen;
    }

    void fillHome(lv_obj_t* content, const AppDescriptor* apps, size_t count,
                  const TileFactory& newTile) override {
        constexpr int32_t kMinRow = 56;
        const auto fillTile = [&](lv_obj_t* tile, size_t index) {
            const bool large = index == 0;
            lv_obj_set_style_bg_color(tile, tileColor(apps[index].id), 0);
            lv_obj_set_style_text_color(tile, kNight, 0);
            lv_obj_t* icon = lv_label_create(tile);
            lv_label_set_text(icon, appSymbol(apps[index]));
            lv_obj_set_style_text_font(icon, large ? fonts.largeIcon : fonts.icon, 0);
            lv_obj_align(icon, LV_ALIGN_TOP_LEFT, 8, large ? 8 : 9);
            lv_obj_t* label = lv_label_create(tile);
            lv_label_set_text(label, apps[index].name);
            lv_obj_set_style_text_font(label, !large          ? fonts.text
                                              : isLandscape() ? fonts.title
                                                              : fonts.value,
                                       0);
            lv_obj_align(label, LV_ALIGN_BOTTOM_LEFT, 8, -4);
            lv_obj_update_layout(label);
            return lv_obj_get_width(label) + 18;
        };

        if (isLandscape()) {
            // Tre colonne: il primo riquadro occupa due righe.
            static constexpr int32_t kLeft[] = {0, 111, 228};
            static constexpr int32_t kWidth[] = {108, 114, 92};
            const int32_t rows = LV_MAX((static_cast<int32_t>(count) + 3) / 3, 2);
            const int32_t height =
                LV_MAX((screenHeight() - metrics.header - kGap * (rows - 1)) / rows, kMinRow);
            for (size_t i = 0; i < count; ++i) {
                // I primi cinque riempiono le prime due righe, gli altri si susseguono.
                const int32_t place = i == 0 ? 0 : static_cast<int32_t>(i) + (i < 3 ? 0 : 1);
                lv_obj_t* tile = newTile(content, i);
                lv_obj_set_pos(tile, kLeft[place % 3], place / 3 * (height + kGap));
                lv_obj_set_size(tile, place % 3 == 2 ? screenWidth() - kLeft[2] : kWidth[place % 3],
                                i == 0 ? 2 * height + kGap : height);
                fillTile(tile, i);
            }
            return;
        }

        // Righe di due e tre riquadri, larghi in proporzione ai nomi.
        lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(content, kGap, 0);
        lv_obj_t* row = nullptr;
        size_t left = 1;
        size_t size = 3;
        for (size_t i = 0; i < count; ++i) {
            if (left == 0) {
                size = 5 - size;
                left = size;
                row = nullptr;
            }
            if (i == 0) {
                lv_obj_t* tile = newTile(content, i);
                lv_obj_set_size(tile, lv_pct(100), 88);
                fillTile(tile, i);
            } else {
                if (!row) {
                    row = createFlow(content, LV_FLEX_FLOW_ROW, lv_pct(100), kMinRow, kGap);
                    lv_obj_set_flex_grow(row, 1);
                    lv_obj_set_style_min_height(row, kMinRow, 0);
                }
                lv_obj_t* tile = newTile(row, i);
                lv_obj_set_height(tile, lv_pct(100));
                lv_obj_set_flex_grow(tile, static_cast<uint8_t>(fillTile(tile, i)));
            }
            --left;
        }
    }

    lv_obj_t* createSection(lv_obj_t* parent, const char* title, bool framed,
                            lv_obj_t** titleLabel) override {
        lv_obj_t* label = nullptr;
        lv_obj_t* body = FlatSkin::createSection(parent, title, framed, &label);
        lv_obj_set_style_pad_gap(lv_obj_get_parent(body), 0, 0);
        lv_obj_set_style_pad_left(label, 9, 0);
        lv_obj_set_style_pad_top(label, 1, 0);
        lv_obj_set_height(label, 20);
        if (titleLabel) *titleLabel = label;
        return body;
    }

    lv_obj_t* createNotice(lv_obj_t* parent, const char* symbol, const char* title,
                           const char* text) override {
        lv_obj_t* notice = FlatSkin::createNotice(parent, symbol, title, text);
        lv_obj_set_style_bg_color(notice, accent_, 0);
        lv_obj_set_style_bg_opa(notice, LV_OPA_COVER, 0);
        lv_obj_set_style_text_color(lv_obj_get_child(lv_obj_get_child(notice, 0), 0), kNight, 0);
        for (const int i : {1, 2}) {
            lv_obj_set_style_text_color(lv_obj_get_child(notice, i), kNight, 0);
        }
        return notice;
    }

    void makeSecondary(lv_obj_t* button) override {
        lv_obj_set_style_bg_color(button, kPlain, 0);
        lv_obj_set_style_bg_color(button, kBlue, LV_STATE_CHECKED);
    }

    lv_obj_t* createTool(lv_obj_t* parent, const char* text) override {
        lv_obj_t* button = createButton(parent, text);
        alignLeft(button);
        return button;
    }

    lv_obj_t* createAppButton(lv_obj_t* parent, const char* text, size_t index) override {
        lv_obj_t* button = createTool(parent, text);
        const size_t columns = gridColumns();
        if ((index % columns + index / columns) % 2) {
            lv_obj_set_style_bg_color(button, kPlain, 0);
            lv_obj_set_style_bg_color(button, kWhite, LV_STATE_PRESSED);
        }
        return button;
    }

    void createOrientations(lv_obj_t* parent, const char* const (&names)[4],
                            lv_obj_t* (&buttons)[4]) override {
        const int columns = isLandscape() ? 1 : 2;
        setGrid(parent, columns, 4 / columns, kGap);
        for (size_t i = 0; i < 4; ++i) {
            buttons[i] = createOption(parent, kOrientationSymbols[i], names[i]);
            lv_obj_set_style_text_font(lv_obj_get_child(buttons[i], 1), fonts.small, 0);
            makeSecondary(buttons[i]);
            placeInGrid(buttons[i], i, columns);
        }
    }

    lv_obj_t* createChoice(lv_obj_t* parent, const char* text, size_t index, bool last) override {
        static const lv_color_t kColors[] = {kCoral, kYellow, kBlue, kGreen, kViolet};
        const lv_color_t color = kColors[index % std::size(kColors)];
        lv_obj_t* choice = FlatSkin::createChoice(parent, text, index, last);
        lv_obj_delete(lv_obj_get_child(choice, 1));
        lv_obj_set_style_min_height(choice, lv_obj_get_style_height(choice, LV_PART_MAIN), 0);
        lv_obj_set_flex_grow(choice, 1);
        lv_obj_set_style_bg_color(choice, color, 0);
        lv_obj_set_style_bg_color(choice, tint(color), LV_STATE_PRESSED);
        return choice;
    }

    lv_obj_t* createShutter(lv_obj_t* parent) override {
        lv_obj_t* shutter = lv_button_create(parent);
        lv_obj_t* icon = lv_label_create(shutter);
        lv_label_set_text(icon, appSymbol({"camera", "", "", nullptr}));
        lv_obj_set_style_text_font(icon, fonts.largeIcon, 0);
        lv_obj_center(icon);
        return shutter;
    }
    bool wideShutter() const override { return true; }

    MonitorPage fillMonitor(lv_obj_t* page) override {
        const bool landscape = isLandscape();
        lv_obj_set_flex_flow(page, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_all(page, 0, 0);
        lv_obj_set_style_pad_gap(page, landscape ? kGap : 0, 0);
        MonitorPage result;
        result.gauges = createSection(page, "PC", true, nullptr);
        lv_obj_set_flex_flow(result.gauges, LV_FLEX_FLOW_ROW);
        result.limits = createSection(page, "", true, &result.limitsTitle);
        lv_obj_set_flex_flow(result.limits, LV_FLEX_FLOW_COLUMN);
        for (lv_obj_t* body : {result.gauges, result.limits}) {
            lv_obj_set_style_pad_gap(body, kGap, 0);
            lv_obj_t* section = lv_obj_get_parent(body);
            if (landscape) lv_obj_set_height(section, lv_pct(100));
            lv_obj_set_flex_grow(section, landscape && body == result.gauges ? 8 : 7);
        }
        return result;
    }

    Meter createGauge(lv_obj_t* parent, const char* name) override {
        Meter meter;
        meter.bar = createBar(parent, 0, lv_pct(100));
        lv_obj_set_flex_grow(meter.bar, 1);
        place(meter.bar, name, fonts.text, LV_ALIGN_TOP_LEFT, 7, 6);
        meter.temperature = place(meter.bar, " ", fonts.small, LV_ALIGN_TOP_LEFT, 7, 25);
        const bool landscape = isLandscape();
        meter.value = place(meter.bar, "n/d", landscape ? fonts.title : fonts.value,
                            LV_ALIGN_BOTTOM_LEFT, landscape ? 4 : 7, -4);
        return meter;
    }

    Meter createLimit(lv_obj_t* parent, const char* name) override {
        Meter meter;
        meter.bar = createBar(parent, lv_pct(100), 0);
        lv_obj_set_flex_grow(meter.bar, 1);
        const int32_t top = isLandscape() ? 7 : 3;
        place(meter.bar, name, fonts.text, LV_ALIGN_TOP_LEFT, 9, top);
        meter.note = place(meter.bar, "", fonts.small, LV_ALIGN_TOP_LEFT, 9, top + 18);
        lv_obj_set_style_text_line_space(meter.note, -2, 0);
        meter.value = place(meter.bar, "n/d", fonts.title, LV_ALIGN_TOP_RIGHT, -8, top - 1);
        return meter;
    }

    lv_obj_t* createMediaKeys(lv_obj_t* page) override {
        return createFlow(page, LV_FLEX_FLOW_ROW, lv_pct(100), isLandscape() ? 50 : 76, kGap);
    }

    lv_obj_t* createMediaKey(lv_obj_t* keys, const char* symbol, bool main) override {
        lv_obj_t* icon = FlatSkin::createMediaKey(keys, symbol, main);
        const lv_color_t color = main ? kCoral : kPlain;
        lv_obj_set_style_bg_color(lv_obj_get_parent(icon), color, 0);
        lv_obj_set_style_bg_color(lv_obj_get_parent(icon), tint(color), LV_STATE_PRESSED);
        return icon;
    }

    lv_obj_t* createPad(lv_obj_t* page) override {
        lv_obj_t* pad = FlatSkin::createPad(page);
        lv_obj_set_style_pad_all(page, 0, 0);
        return pad;
    }

    /// Il cursore è un riquadro intero, con il nome e il valore sopra il riempimento.
    Slider createSlider(lv_obj_t* parent, const char* name, const char* symbol, int32_t min,
                        int32_t max, bool media) override {
        Slider result;
        result.name = name;
        result.slider = createSliderObject(parent, min, max);
        lv_obj_set_size(result.slider, lv_pct(100), 62);
        if (media) lv_obj_set_flex_grow(result.slider, 1);
        // Il colore viaggia con il cursore: lo legge drawSlider().
        const bool volume = std::strcmp(name, "Volume") == 0;
        lv_obj_set_style_bg_color(result.slider, volume ? kViolet : kYellow, 0);
        const bool row = media && isLandscape();
        const bool withSymbol = media || !isLandscape();
        const int32_t margin = 10 - sliderInset();
        const lv_align_t left = row ? LV_ALIGN_LEFT_MID : LV_ALIGN_TOP_LEFT;
        if (withSymbol) place(result.slider, symbol, fonts.icon, left, margin, row ? 0 : 8);
        place(result.slider, name, withSymbol ? fonts.text : fonts.small, left,
              withSymbol ? margin + 32 : margin, row ? 0 : 11);
        result.value = place(result.slider, "n/d", withSymbol ? fonts.value : fonts.title,
                             row ? LV_ALIGN_RIGHT_MID : LV_ALIGN_TOP_RIGHT, -margin,
                             withSymbol ? (row ? 0 : 4) : 7);
        return result;
    }

    void styleSwatch(lv_obj_t* swatch) override { lv_obj_set_style_radius(swatch, 0, 0); }

    lv_obj_t* createFact(lv_obj_t* parent, const char* name, size_t index) override {
        lv_obj_t* value = FlatSkin::createFact(parent, name, index);
        lv_obj_t* row = lv_obj_get_parent(value);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_hor(row, 10, 0);
        lv_obj_set_style_bg_color(row, index % 2 ? kPlain : lv_color_hex(0xD3D9D5), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        for (int i = 0; i < 2; ++i) {
            lv_obj_set_style_text_color(lv_obj_get_child(row, i), kNight, 0);
        }
        return value;
    }

    /// Un riquadro del colore del livello, due per minimo e massimo e uno per il grafico.
    SoundView createSoundView(lv_obj_t* parent) override {
        const bool landscape = isLandscape();
        SoundView view;
        const auto tile = [&](lv_obj_t* box, lv_color_t color) {
            lv_obj_t* obj = createPlain(box, lv_pct(100), lv_pct(100));
            lv_obj_set_scrollable(obj, false);
            lv_obj_set_flex_grow(obj, 1);
            lv_obj_set_style_bg_color(obj, color, 0);
            lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
            return obj;
        };
        lv_obj_set_flex_flow(parent, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_gap(parent, kGap, 0);
        lv_obj_t* head = createFlow(parent, landscape ? LV_FLEX_FLOW_COLUMN : LV_FLEX_FLOW_ROW,
                                    landscape ? 122 : lv_pct(100), landscape ? lv_pct(100) : 102,
                                    kGap);
        lv_obj_t* main = tile(head, kGreen);
        view.level = place(main, "--", fonts.huge, LV_ALIGN_TOP_LEFT, 10, landscape ? 26 : 8);
        view.unit = place(main, "dB", fonts.title, LV_ALIGN_TOP_LEFT, 0, 0);
        view.description =
            place(main, "Ascolto...", fonts.text, LV_ALIGN_TOP_LEFT, 10, landscape ? 86 : 70);
        lv_obj_t* side = createFlow(head, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN,
                                    landscape ? lv_pct(100) : 70, landscape ? 62 : lv_pct(100),
                                    kGap);
        lv_obj_t* low = tile(side, kPlain);
        lv_obj_t* high = tile(side, kPlain);
        place(low, "Min", fonts.small, LV_ALIGN_TOP_LEFT, 10, 5);
        place(high, "Max", fonts.small, LV_ALIGN_TOP_LEFT, 10, 5);
        view.low = place(low, "", fonts.title, LV_ALIGN_BOTTOM_LEFT, 10, -2);
        view.high = place(high, "", fonts.title, LV_ALIGN_BOTTOM_LEFT, 10, -2);
        view.plot = tile(parent, colors.surface);
        lv_obj_set_style_pad_all(view.plot, 8, 0);
        placeUnit(view);
        return view;
    }

    void showSound(const SoundView& view, int decibels, const char* description) override {
        lv_label_set_text_fmt(view.level, "%d", decibels);
        lv_label_set_text(view.description, description);
        lv_obj_set_style_bg_color(lv_obj_get_parent(view.level),
                                  levelColor(soundLevel(decibels)), 0);
        placeUnit(view);
    }
    void showSoundRange(const SoundView& view, int low, int high) override {
        lv_label_set_text_fmt(view.low, "%d", low);
        lv_label_set_text_fmt(view.high, "%d", high);
    }
    bool barPlot() const override { return true; }

    void styleCaption(lv_obj_t* label) override {
        lv_obj_set_style_bg_color(label, kGreen, 0);
        lv_obj_set_style_bg_opa(label, LV_OPA_COVER, 0);
        lv_obj_set_style_text_color(label, kNight, 0);
    }

protected:
    void styleButtons(lv_style_t& normal, lv_style_t&, lv_style_t& checked,
                      lv_style_t& disabled) override {
        lv_style_set_text_color(&normal, kNight);
        lv_style_set_bg_color(&checked, kBlue);
        lv_style_set_bg_color(&disabled, lv_color_hex(0xA9B3BB));
        lv_style_set_text_color(&disabled, lv_color_hex(0x5B6872));
    }

    int32_t sliderInset() const override { return 7; }
    KnobLook knobLook() const override { return {40, 20, 40, 4, 0, 0, kWhite, kNight}; }

    lv_color_t tabTextColor(bool active) const override { return active ? kNight : kWhite; }

    void styleTabBar(lv_obj_t* bar) override {
        lv_obj_set_style_pad_top(bar, kGap, 0);
        lv_obj_set_style_pad_column(bar, kGap, 0);
    }

    void drawTab(lv_layer_t* layer, const lv_area_t& area, bool active, bool, bool) override {
        drawBox(layer, area, active ? kBlue : kTab);
    }

    void drawBar(lv_layer_t* layer, const lv_area_t& area, int percent) override {
        const lv_color_t color = levelColor(levelOf(percent));
        drawBox(layer, area, tint(color));
        lv_area_t fill = area;
        if (lv_area_get_height(&area) > lv_area_get_width(&area)) {
            fill.y1 = area.y2 + 1 - lv_area_get_height(&area) * percent / 100;
        } else {
            fill.x2 = area.x1 - 1 + lv_area_get_width(&area) * percent / 100;
        }
        drawBox(layer, fill, color);
    }

    void drawSlider(lv_layer_t* layer, lv_obj_t* slider, const lv_area_t& area,
                    int32_t at) override {
        const lv_color_t color = lv_obj_get_style_bg_color(slider, LV_PART_MAIN);
        drawBox(layer, area, tint(color));
        drawBox(layer, {area.x1, area.y1, LV_MIN(at + 7, area.x2), area.y2}, color);
        const int32_t height = LV_MIN(lv_area_get_height(&area) * 3 / 10, 24);
        drawBox(layer, {at - 2, area.y2 - 5 - height, at + 2, area.y2 - 5}, kNight, 2);
    }

private:
    static lv_obj_t* place(lv_obj_t* parent, const char* text, const lv_font_t* font,
                           lv_align_t align, int32_t x, int32_t y) {
        lv_obj_t* label = ui::createLabel(parent, text, font, kNight);
        lv_obj_align(label, align, x, y);
        return label;
    }

    static void alignLeft(lv_obj_t* button) {
        lv_obj_set_style_pad_left(button, 9, 0);
        lv_obj_set_style_text_align(lv_obj_get_child(button, 0), LV_TEXT_ALIGN_LEFT, 0);
        lv_obj_set_style_text_line_space(lv_obj_get_child(button, 0), -3, 0);
    }

    lv_color_t accent_ = kViolet;
};
}  // namespace

Skin& mosaicSkin() {
    static MosaicSkin instance;
    return instance;
}
}  // namespace ui
