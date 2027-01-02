#include <cstring>

#include "Draw.h"
#include "Skin.h"
#include "UiFonts.h"
#include "UiLayout.h"

// Metropolitana: linee, fermate e un colore per ogni sezione.
namespace ui {
namespace {
const lv_color_t kPaper = lv_color_hex(0xF6F7F4);
const lv_color_t kInk = lv_color_hex(0x161B22);
const lv_color_t kGrey = lv_color_hex(0x545C66);
const lv_color_t kTrack = lv_color_hex(0xCDD2D4);
const lv_color_t kBlue = lv_color_hex(0x0B57C2);
const lv_color_t kWhite = lv_color_hex(0xFFFFFF);

lv_color_t lineColor(const char* appId) {
    struct Line {
        const char* id;
        uint32_t color;
    };
    static constexpr Line kLines[] = {
        {"pc-deck", 0x0B57C2},  {"screen-saver", 0x00705F}, {"games", 0xB01657},
        {"settings", 0x48515E}, {"led", 0xB84A00},          {"sd-card", 0x6338AE},
        {"camera", 0x006F92},   {"sound-meter", 0x7A4A21},
        {"piano", 0xB3152B},
    };
    for (const Line& line : kLines) {
        if (std::strcmp(line.id, appId) == 0) return lv_color_hex(line.color);
    }
    return lv_color_hex(0x48515E);
}

class MetroSkin : public FlatSkin {
public:
    MetroSkin()
        : FlatSkin("Metropolitana",
                   {&ui_metro_small, &ui_metro_text, &ui_metro_title, &ui_metro_value,
                    &ui_metro_huge, &ui_metro_icons, &ui_metro_icons, &ui_metro_icons_large},
                   {kPaper, kInk, kGrey, kTrack, kWhite, lv_color_hex(0xB3152B), kWhite},
                   {40, 44, 12, 6, 6}) {
        swatch[0] = kWhite;
        swatch[1] = lineColor("pc-deck");
        swatch[2] = lineColor("screen-saver");
        swatch[3] = lineColor("games");
        sliderSymbols_ = true;
    }

    void enter(const char* appId) override {
        accent_ = appId ? lineColor(appId) : kInk;
        lv_style_set_bg_color(&normal_, accent_);
        lv_style_set_border_color(&normal_, accent_);
        lv_style_set_bg_color(&checked_, accent_);
        lv_style_set_bg_color(&pressed_, lv_color_mix(kInk, accent_, 100));
    }
    lv_color_t accent() const override { return accent_; }
    lv_color_t levelColor(Level level) const override {
        return level == Level::High     ? lv_color_hex(0xB3152B)
               : level == Level::Medium ? lv_color_hex(0xB84A00)
                                        : kBlue;
    }

    /// Le fermate sono su una linea a serpentina: le righe pari vanno da destra a sinistra.
    void fillHome(lv_obj_t* content, const AppDescriptor* apps, size_t count,
                  const TileFactory& newTile) override {
        const bool landscape = isLandscape();
        const int32_t columns = landscape ? 3 : 2;
        const int32_t rows = LV_MAX((static_cast<int32_t>(count) + columns - 1) / columns, 1);
        const int32_t height = LV_MAX((screenHeight() - metrics.header) / rows, 64);
        const int32_t width = screenWidth() / columns;
        lv_obj_t* map = createPlain(content, lv_pct(100), rows * height);
        lv_obj_set_scrollable(map, false);
        lv_obj_set_clickable(map, false);
        lv_obj_add_event_cb(map, drawMap, LV_EVENT_DRAW_MAIN, nullptr);
        for (size_t i = 0; i < count; ++i) {
            const int32_t row = static_cast<int32_t>(i) / columns;
            const int32_t step = static_cast<int32_t>(i) % columns;
            lv_obj_t* tile = newTile(map, i);
            lv_obj_remove_style_all(tile);
            lv_obj_set_size(tile, width, height);
            lv_obj_set_pos(tile, (row % 2 ? columns - 1 - step : step) * width, row * height);
            lv_obj_t* stop = createPlain(tile, kStop, kStop);
            lv_obj_set_clickable(stop, false);
            lv_obj_set_scrollable(stop, false);
            lv_obj_align(stop, LV_ALIGN_TOP_MID, 0, kStopTop);
            lv_obj_set_style_radius(stop, LV_RADIUS_CIRCLE, 0);
            lv_obj_set_style_bg_color(stop, lineColor(apps[i].id), 0);
            lv_obj_set_style_bg_opa(stop, LV_OPA_COVER, 0);
            lv_obj_center(ui::createLabel(stop, appSymbol(apps[i]), fonts.icon, kWhite));
            lv_obj_t* label = createLabel(tile, apps[i].name, fonts.text);
            lv_obj_align(label, LV_ALIGN_TOP_MID, 0, kStopTop + kStop + 3);
        }
    }

    lv_obj_t* createNotice(lv_obj_t* parent, const char* symbol, const char* title,
                           const char* text) override {
        lv_obj_t* notice = FlatSkin::createNotice(parent, symbol, title, text);
        lv_obj_t* icon = lv_obj_get_child(notice, 0);
        lv_obj_set_style_radius(icon, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(icon, accent_, 0);
        lv_obj_set_style_bg_opa(icon, LV_OPA_COVER, 0);
        lv_obj_set_style_text_color(lv_obj_get_child(icon, 0), kWhite, 0);
        return notice;
    }

    void makeSecondary(lv_obj_t* button) override {
        lv_obj_set_style_bg_color(button, kWhite, 0);
        lv_obj_set_style_border_width(button, 2, 0);
        lv_obj_set_style_text_color(button, kInk, 0);
    }

    lv_obj_t* createAppButton(lv_obj_t* parent, const char* text, size_t index) override {
        lv_obj_t* button = FlatSkin::createAppButton(parent, text, index);
        makeSecondary(button);
        lv_obj_set_style_pad_left(button, 10, 0);
        lv_obj_set_style_text_align(lv_obj_get_child(button, 0), LV_TEXT_ALIGN_LEFT, 0);
        return button;
    }

    void createOrientations(lv_obj_t* parent, const char* const (&names)[4],
                            lv_obj_t* (&buttons)[4]) override {
        const int columns = isLandscape() ? 1 : 2;
        setGrid(parent, columns, 4 / columns, 0);
        for (size_t i = 0; i < 4; ++i) {
            lv_obj_t* button = buttons[i] = createButton(parent, names[i]);
            placeInGrid(button, i, columns);
            lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
            lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, LV_STATE_PRESSED);
            lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, LV_STATE_CHECKED);
            lv_obj_set_style_text_color(button, kInk, 0);
            lv_obj_set_style_text_color(button, kBlue, LV_STATE_CHECKED);
            lv_obj_set_style_pad_all(button, 0, 0);
            lv_obj_set_style_pad_left(button, 27, 0);
            lv_obj_t* label = lv_obj_get_child(button, 0);
            lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
            lv_obj_set_style_text_line_space(label, -3, 0);
            lv_obj_add_event_cb(button, drawRadio, LV_EVENT_DRAW_MAIN, nullptr);
        }
    }

    /// Le voci sono fermate unite da una linea.
    lv_obj_t* createChoice(lv_obj_t* parent, const char* text, size_t index, bool last) override {
        lv_obj_t* choice = FlatSkin::createChoice(parent, text, index, last);
        lv_obj_remove_style_all(choice);
        lv_obj_set_size(choice, lv_pct(100), isLandscape() ? 42 : 54);
        lv_obj_set_style_opa(choice, LV_OPA_60, LV_STATE_PRESSED);
        lv_obj_align(lv_obj_get_child(choice, 0), LV_ALIGN_LEFT_MID, isLandscape() ? 28 : 36, 0);
        const bool first = index == 0 || lv_obj_get_index(choice) == 0;
        lv_obj_set_style_text_color(lv_obj_get_child(choice, 1), kGrey, 0);
        lv_obj_add_event_cb(choice, drawChoice, LV_EVENT_DRAW_MAIN,
                            reinterpret_cast<void*>((first ? 1U : 0U) | (last ? 2U : 0U)));
        return choice;
    }

    int32_t choiceGap() const override { return 0; }

    lv_obj_t* createShutter(lv_obj_t* parent) override {
        lv_obj_t* shutter = lv_button_create(parent);
        lv_obj_remove_style_all(shutter);
        lv_obj_set_style_radius(shutter, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(shutter, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(shutter, kWhite, 0);
        lv_obj_set_style_bg_color(shutter, kTrack, LV_STATE_PRESSED);
        lv_obj_set_style_border_width(shutter, 6, 0);
        lv_obj_set_style_border_color(shutter, accent_, 0);
        lv_obj_set_style_opa(shutter, LV_OPA_40, LV_STATE_DISABLED);
        lv_obj_center(ui::createLabel(shutter, appSymbol({"camera", "", "", nullptr}), fonts.icon,
                                      accent_));
        return shutter;
    }

    lv_dir_t tabsSide() const override { return isLandscape() ? LV_DIR_LEFT : LV_DIR_BOTTOM; }
    int32_t sideTabsWidth() const override { return 94; }

    MonitorPage fillMonitor(lv_obj_t* page) override {
        MonitorPage result = FlatSkin::fillMonitor(page);
        lv_obj_set_flex_flow(result.gauges, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_row(result.gauges, 2, 0);
        if (isLandscape()) {
            lv_obj_set_style_pad_hor(page, 8, 0);
            lv_obj_set_style_pad_gap(result.limits, 4, 0);
        }
        return result;
    }

    Meter createLimit(lv_obj_t* parent, const char* name) override {
        const Meter meter = FlatSkin::createLimit(parent, name);
        if (isLandscape()) {
            // Accanto alle schede il posto è poco.
            lv_obj_t* row = lv_obj_get_parent(meter.value);
            lv_obj_set_style_pad_gap(row, 2, 0);
            lv_obj_set_style_text_font(lv_obj_get_child(row, 0), fonts.small, 0);
        }
        return meter;
    }

    Meter createGauge(lv_obj_t* parent, const char* name) override {
        lv_obj_t* row = createFlow(parent, LV_FLEX_FLOW_ROW, lv_pct(100), LV_SIZE_CONTENT, 6);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        Meter meter;
        lv_obj_set_width(createLabel(row, name, fonts.text), 34);
        meter.bar = createBar(row, 0, 8);
        lv_obj_set_flex_grow(meter.bar, 1);
        meter.temperature = ui::createLabel(row, " ", fonts.text, kGrey);
        meter.value = createLabel(row, "n/d", fonts.value);
        for (lv_obj_t* label : {meter.temperature, meter.value}) {
            lv_obj_set_width(label, 42);
            lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
        }
        return meter;
    }

    void showMeter(const Meter& meter, int percent, int temperature) override {
        FlatSkin::showMeter(meter, percent, temperature);
        lv_obj_set_style_text_color(meter.value, levelColor(levelOf(percent)), 0);
    }

    lv_obj_t* createMediaKeys(lv_obj_t* page) override {
        lv_obj_t* keys = FlatSkin::createMediaKeys(page);
        lv_obj_set_flex_align(keys, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_gap(keys, 0, 0);
        lv_obj_add_event_cb(
            keys,
            [](lv_event_t* event) {
                const lv_area_t area = areaOf(lv_event_get_current_target_obj(event));
                const int32_t y = (area.y1 + area.y2) / 2;
                drawBox(lv_event_get_layer(event), {area.x1 + 20, y - 2, area.x2 - 20, y + 1},
                        kBlue);
            },
            LV_EVENT_DRAW_MAIN, nullptr);
        return keys;
    }

    lv_obj_t* createMediaKey(lv_obj_t* keys, const char* symbol, bool main) override {
        lv_obj_t* icon = FlatSkin::createMediaKey(keys, symbol, main);
        lv_obj_t* key = lv_obj_get_parent(icon);
        lv_obj_set_flex_grow(key, 0);
        lv_obj_set_size(key, 48, 48);
        lv_obj_set_style_radius(key, LV_RADIUS_CIRCLE, 0);
        if (!main) {
            lv_obj_set_style_bg_color(key, kWhite, 0);
            lv_obj_set_style_bg_color(key, kTrack, LV_STATE_PRESSED);
            lv_obj_set_style_border_width(key, 4, 0);
            lv_obj_set_style_text_color(key, accent_, 0);
        }
        return icon;
    }

    lv_obj_t* createPad(lv_obj_t* page) override {
        lv_obj_t* pad = FlatSkin::createPad(page);
        lv_obj_set_style_border_width(pad, 4, 0);
        lv_obj_set_style_border_color(pad, accent_, 0);
        return pad;
    }

protected:
    static constexpr int32_t kStop = 40;
    static constexpr int32_t kStopTop = 3;

    void styleButtons(lv_style_t& normal, lv_style_t&, lv_style_t& checked,
                      lv_style_t& disabled) override {
        lv_style_set_text_color(&normal, kWhite);
        lv_style_set_text_color(&checked, kWhite);
        lv_style_set_bg_color(&disabled, lv_color_hex(0xE4E8E8));
        lv_style_set_border_width(&disabled, 2);
        lv_style_set_border_color(&disabled, kTrack);
        lv_style_set_text_color(&disabled, lv_color_hex(0x8A9299));
    }

    lv_color_t headerColor() const override { return accent_; }
    lv_color_t headerTextColor() const override { return kWhite; }
    int32_t sliderInset() const override { return 17; }
    KnobLook knobLook() const override {
        return {18, 34, 34, 4, 2, LV_RADIUS_CIRCLE, kWhite, kInk};
    }

    lv_color_t tabTextColor(bool active) const override { return active ? kBlue : kInk; }

    void styleTabBar(lv_obj_t* bar) override {
        const bool side = isLandscape();
        lv_obj_set_style_bg_color(bar, kWhite, 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_set_style_border_side(bar, side ? LV_BORDER_SIDE_RIGHT : LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_width(bar, 1, 0);
        lv_obj_set_style_border_color(bar, kTrack, 0);
    }

    void placeTabLabel(lv_obj_t* label) override {
        if (isLandscape()) {
            lv_obj_align(label, LV_ALIGN_LEFT_MID, 26, 0);
        } else {
            lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, -3);
        }
    }

    void drawTab(lv_layer_t* layer, const lv_area_t& area, bool active, bool first,
                 bool last) override {
        const bool side = isLandscape();
        const int32_t x = side ? area.x1 + 14 : (area.x1 + area.x2) / 2;
        const int32_t y = side ? (area.y1 + area.y2) / 2 : area.y1 + 12;
        if (side) {
            drawBox(layer, {x - 2, first ? y : area.y1, x + 1, last ? y : area.y2}, kBlue);
        } else {
            drawBox(layer, {first ? x : area.x1, y - 2, last ? x : area.x2, y + 1}, kBlue);
        }
        drawStation(layer, x, y, active ? 16 : 10, active ? 4 : 2, kBlue, kWhite);
    }

    void drawBar(lv_layer_t* layer, const lv_area_t& area, int percent) override {
        drawBox(layer, area, kTrack);
        lv_area_t fill = area;
        fill.x2 = area.x1 + lv_area_get_width(&area) * percent / 100 - 1;
        drawBox(layer, fill, levelColor(levelOf(percent)));
    }

    void drawSlider(lv_layer_t* layer, lv_obj_t*, const lv_area_t& area, int32_t at) override {
        const int32_t y = (area.y1 + area.y2) / 2;
        drawBox(layer, {area.x1, y - 5, area.x2, y + 4}, kTrack, 5);
        drawBox(layer, {area.x1, y - 5, at, y + 4}, accent_, 5);
        drawStation(layer, at, y, 34, 7, accent_, kWhite);
    }

private:
    static void drawMap(lv_event_t* event) {
        lv_layer_t* layer = lv_event_get_layer(event);
        lv_obj_t* map = lv_event_get_current_target_obj(event);
        const lv_area_t area = areaOf(map);
        const auto count = static_cast<int32_t>(lv_obj_get_child_count(map));
        if (count == 0) return;
        const lv_obj_t* tile = lv_obj_get_child(map, 0);
        const int32_t width = lv_obj_get_width(tile);
        const int32_t height = lv_obj_get_height(tile);
        const int32_t columns = lv_area_get_width(&area) / width;
        const int32_t rows = (count + columns - 1) / columns;
        constexpr int32_t kRadius = 12;
        constexpr int32_t kEdge = 6;
        const auto centerX = [&](int32_t index) {
            const int32_t step = index % columns;
            return area.x1 + width * (index / columns % 2 ? columns - 1 - step : step) + width / 2;
        };
        for (int32_t row = 0; row < rows; ++row) {
            const int32_t y = area.y1 + row * height + kStopTop + kStop / 2;
            const int32_t firstX = centerX(row * columns);
            const int32_t lastIndex = LV_MIN((row + 1) * columns, count) - 1;
            const int32_t lastX = centerX(lastIndex);
            drawBox(layer, {LV_MIN(firstX, lastX), y - 2, LV_MAX(firstX, lastX), y + 1}, kInk);
            if (row + 1 == rows) break;
            // Curva verso la riga seguente, lungo il bordo dello schermo.
            const bool right = row % 2 == 0;
            const int32_t edge = right ? area.x2 - kEdge : area.x1 + kEdge;
            const int32_t bend = right ? edge - kRadius : edge + kRadius;
            const int32_t next = y + height;
            for (const int32_t at : {y, next}) {
                drawBox(layer, {LV_MIN(lastX, bend), at - 2, LV_MAX(lastX, bend), at + 1}, kInk);
            }
            drawBox(layer, {edge - 2, y + kRadius, edge + 1, next - kRadius}, kInk);
            const int32_t top = y + kRadius;
            const int32_t bottom = next - kRadius;
            drawArc(layer, bend, top, kRadius + 2, 4, right ? 270 : 180, right ? 360 : 270, kInk);
            drawArc(layer, bend, bottom, kRadius + 2, 4, right ? 0 : 90, right ? 90 : 180, kInk);
        }
        // Un po' di spazio intorno a ogni fermata.
        for (int32_t i = 0; i < count; ++i) {
            const int32_t y = area.y1 + i / columns * height + kStopTop + kStop / 2;
            drawStation(layer, centerX(i), y, kStop + 6, 0, kPaper, kPaper);
        }
    }

    static void drawRadio(lv_event_t* event) {
        lv_obj_t* button = lv_event_get_current_target_obj(event);
        const lv_area_t area = areaOf(button);
        const bool checked = lv_obj_has_state(button, LV_STATE_CHECKED);
        drawStation(lv_event_get_layer(event), area.x1 + 10, (area.y1 + area.y2) / 2, 20,
                    checked ? 6 : 3, checked ? kBlue : lineColor("settings"), kWhite);
    }

    static void drawChoice(lv_event_t* event) {
        const auto ends = reinterpret_cast<uintptr_t>(lv_event_get_user_data(event));
        const lv_color_t color = skin().accent();
        lv_obj_t* choice = lv_event_get_current_target_obj(event);
        lv_layer_t* layer = lv_event_get_layer(event);
        const lv_area_t area = areaOf(choice);
        const int32_t x = area.x1 + 12;
        const int32_t y = (area.y1 + area.y2) / 2;
        drawBox(layer, {x - 2, ends & 1 ? y : area.y1, x + 1, ends & 2 ? y : area.y2}, color);
        drawStation(layer, x, y, 22, 5, color, kWhite);
    }

    lv_color_t accent_ = kInk;
};
}  // namespace

Skin& metroSkin() {
    static MetroSkin instance;
    return instance;
}
}  // namespace ui
