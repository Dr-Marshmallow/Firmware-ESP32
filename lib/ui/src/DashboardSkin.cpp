#include <cmath>

#include "Draw.h"
#include "Skin.h"
#include "UiFonts.h"
#include "UiLayout.h"

// Cruscotto: quadranti, manopole e cursori da plancia.
namespace ui {
namespace {
const lv_color_t kDark = lv_color_hex(0x15181B);
const lv_color_t kIvory = lv_color_hex(0xF3ECDC);
const lv_color_t kOrange = lv_color_hex(0xFF7A45);
const lv_color_t kPanel = lv_color_hex(0x22272C);
const lv_color_t kTrack = lv_color_hex(0x343B42);
const lv_color_t kBorder = lv_color_hex(0x4B555E);
const lv_color_t kTick = lv_color_hex(0x7C868D);

struct Point {
    float x, y;
};

/// Punto a `radius` dal centro, con l'angolo in gradi in senso orario dalle ore 3.
Point at(float x, float y, float radius, float degrees) {
    const float angle = degrees * 3.14159265F / 180;
    return {x + radius * std::cos(angle), y + radius * std::sin(angle)};
}

class DashboardSkin : public FlatSkin {
public:
    DashboardSkin()
        : FlatSkin("Cruscotto",
                   {&ui_dashboard_small, &ui_dashboard_text, &ui_dashboard_title,
                    &ui_dashboard_value, &ui_dashboard_huge, &ui_dashboard_icons,
                    &ui_dashboard_icons, &ui_dashboard_icons_large},
                   {kDark, kIvory, lv_color_hex(0xA9B0B3), kTrack, kPanel,
                    lv_color_hex(0xFFC24B), kIvory},
                   {38, 42, 10, 6, 6}) {
        swatch[0] = kDark;
        swatch[1] = kIvory;
        swatch[2] = kOrange;
        swatch[3] = kBorder;
    }

    lv_color_t accent() const override { return kOrange; }
    lv_color_t levelColor(Level level) const override {
        return level == Level::High     ? lv_color_hex(0xFF5A4F)
               : level == Level::Medium ? lv_color_hex(0xFFC24B)
                                        : kIvory;
    }

    lv_obj_t* createHeader(lv_obj_t* screen, const char* title, bool back) override {
        lv_obj_t* button = FlatSkin::createHeader(screen, title, back);
        lv_obj_t* header = lv_obj_get_child(screen, -1);
        lv_obj_set_style_border_side(header, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(header, 1, 0);
        lv_obj_set_style_border_color(header, kTrack, 0);
        return button;
    }

    void fillHome(lv_obj_t* content, const AppDescriptor* apps, size_t count,
                  const TileFactory& newTile) override {
        const int32_t columns = isLandscape() ? 4 : 3;
        const int32_t rows = LV_MAX((static_cast<int32_t>(count) + columns - 1) / columns, 1);
        const int32_t height = LV_MAX((screenHeight() - metrics.header - 4) / rows, 84);
        const int32_t size = isLandscape() ? 54 : 56;
        lv_obj_set_flex_flow(content, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_style_pad_top(content, 4, 0);
        for (size_t i = 0; i < count; ++i) {
            lv_obj_t* tile = newTile(content, i);
            lv_obj_remove_style_all(tile);
            lv_obj_set_size(tile, screenWidth() / columns, height);
            lv_obj_t* knob = createPlain(tile, size, size);
            lv_obj_set_clickable(knob, false);
            lv_obj_set_scrollable(knob, false);
            lv_obj_align(knob, LV_ALIGN_TOP_MID, 0, (height - size - 24) / 2);
            lv_obj_set_style_radius(knob, LV_RADIUS_CIRCLE, 0);
            styleFace(knob, 2);
            lv_obj_t* notch = createPlain(knob, 3, 6);
            lv_obj_set_style_bg_color(notch, kOrange, 0);
            lv_obj_set_style_bg_opa(notch, LV_OPA_COVER, 0);
            lv_obj_set_clickable(notch, false);
            lv_obj_align(notch, LV_ALIGN_TOP_MID, 0, 3);
            lv_obj_center(createLabel(knob, appSymbol(apps[i]), fonts.icon));
            lv_obj_t* label = createLabel(tile, apps[i].name, fonts.small);
            lv_obj_align_to(label, knob, LV_ALIGN_OUT_BOTTOM_MID, 0, 3);
        }
    }

    lv_obj_t* createNotice(lv_obj_t* parent, const char* symbol, const char* title,
                           const char* text) override {
        lv_obj_t* notice = FlatSkin::createNotice(parent, symbol, title, text);
        lv_obj_t* icon = lv_obj_get_child(notice, 0);
        lv_obj_set_style_radius(icon, LV_RADIUS_CIRCLE, 0);
        styleFace(icon, 2);
        lv_obj_set_style_text_color(lv_obj_get_child(icon, 0), kOrange, 0);
        return notice;
    }

    void createOrientations(lv_obj_t* parent, const char* const (&names)[4],
                            lv_obj_t* (&buttons)[4]) override {
        const bool landscape = isLandscape();
        if (landscape) {
            setGrid(parent, 1, 4, 4);
        } else {
            lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_ROW);
            lv_obj_set_style_radius(parent, metrics.radius, 0);
            lv_obj_set_style_border_width(parent, 1, 0);
            lv_obj_set_style_border_color(parent, kBorder, 0);
            lv_obj_set_style_bg_color(parent, kPanel, 0);
            lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);
        }
        for (size_t i = 0; i < 4; ++i) {
            lv_obj_t* button = buttons[i] = createOption(parent, kOrientationSymbols[i], names[i]);
            lv_obj_set_style_bg_grad_dir(button, LV_GRAD_DIR_NONE, 0);
            lv_obj_set_style_bg_color(button, kPanel, 0);
            if (landscape) {
                placeInGrid(button, i, 1);
                continue;
            }
            lv_obj_set_style_border_width(button, 0, 0);
            lv_obj_set_style_radius(button, metrics.radius - 1, 0);
            lv_obj_set_height(button, lv_pct(100));
            lv_obj_set_flex_grow(button, i == 1 ? 62 : 52);
            lv_obj_set_flex_flow(button, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_flex_align(button, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                                  LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_hor(button, 0, 0);
            lv_obj_set_style_pad_top(button, 4, 0);
            lv_obj_set_style_pad_gap(button, 0, 0);
            lv_obj_t* label = lv_obj_get_child(button, 1);
            lv_obj_set_width(label, lv_pct(100));
            lv_obj_set_style_text_font(label, fonts.small, 0);
            lv_obj_set_style_text_line_space(label, -4, 0);
            lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        }
    }

    lv_obj_t* createChoice(lv_obj_t* parent, const char* text, size_t index, bool last) override {
        lv_obj_t* choice = FlatSkin::createChoice(parent, text, index, last);
        lv_obj_set_style_text_color(lv_obj_get_child(choice, 1), kOrange, 0);
        return choice;
    }

    lv_obj_t* createShutter(lv_obj_t* parent) override {
        lv_obj_t* shutter = lv_button_create(parent);
        lv_obj_remove_style_all(shutter);
        lv_obj_set_style_radius(shutter, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(shutter, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(shutter, kOrange, 0);
        lv_obj_set_style_bg_color(shutter, lv_color_hex(0xB84A20), LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(shutter, kTrack, LV_STATE_DISABLED);
        lv_obj_set_style_outline_width(shutter, 2, 0);
        lv_obj_set_style_outline_pad(shutter, 4, 0);
        lv_obj_set_style_outline_color(shutter, kBorder, 0);
        return shutter;
    }

    lv_dir_t tabsSide() const override { return isLandscape() ? LV_DIR_RIGHT : LV_DIR_BOTTOM; }
    int32_t sideTabsWidth() const override { return 68; }

    MonitorPage fillMonitor(lv_obj_t* page) override {
        MonitorPage result = FlatSkin::fillMonitor(page);
        lv_obj_set_flex_flow(result.gauges, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(result.gauges, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START,
                              LV_FLEX_ALIGN_START);
        return result;
    }

    Meter createGauge(lv_obj_t* parent, const char* name) override {
        lv_obj_t* column =
            createFlow(parent, LV_FLEX_FLOW_COLUMN, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
        lv_obj_set_flex_align(column, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        constexpr int32_t kSize = 67;
        Meter meter;
        meter.bar = createBar(column, kSize, kSize);
        meter.value = createLabel(meter.bar, "n/d", fonts.value);
        lv_obj_center(meter.value);
        lv_obj_align(ui::createLabel(meter.bar, name, fonts.small, colors.muted),
                     LV_ALIGN_BOTTOM_MID, 0, 0);
        meter.temperature = createLabel(column, " ", fonts.text);
        return meter;
    }

    void showMeter(const Meter& meter, int percent, int temperature) override {
        FlatSkin::showMeter(meter, percent, temperature);
        if (meter.note) {
            lv_obj_set_style_text_color(meter.value, levelColor(levelOf(percent)), 0);
        }
    }

    lv_obj_t* fillMedia(lv_obj_t* page) override {
        FlatSkin::fillMedia(page);
        if (isLandscape()) return page;
        lv_obj_set_style_pad_all(page, 8, 0);
        lv_obj_t* row = createFlow(page, LV_FLEX_FLOW_ROW, lv_pct(100), 0, 0);
        lv_obj_set_flex_grow(row, 1);
        return row;
    }

    /// Nella scheda Media in verticale i cursori sono in piedi, uno accanto all'altro.
    Slider createSlider(lv_obj_t* parent, const char* name, const char* symbol, int32_t min,
                        int32_t max, bool media) override {
        if (!media || isLandscape()) {
            Slider slider = FlatSkin::createSlider(parent, name, symbol, min, max, media);
            lv_obj_t* label = lv_obj_get_child(lv_obj_get_parent(slider.value), 0);
            lv_obj_set_style_text_color(label, media ? colors.muted : kOrange, 0);
            return slider;
        }
        if (lv_obj_get_child_count(parent) > 0) addLine(parent, true);
        lv_obj_t* column = createFlow(parent, LV_FLEX_FLOW_COLUMN, 0, lv_pct(100), 0);
        lv_obj_set_flex_grow(column, 1);
        lv_obj_set_flex_align(column, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        Slider result;
        result.name = name;
        ui::createLabel(column, name, fonts.text, colors.muted);
        result.value = createLabel(column, "", fonts.title);
        result.slider = createSliderObject(column, min, max);
        // Più stretto che alto anche quando sopra c'è il brano: così resta in piedi.
        lv_obj_set_width(result.slider, 76);
        lv_obj_set_flex_grow(result.slider, 1);
        lv_obj_set_style_pad_hor(result.slider, 0, 0);
        lv_obj_set_style_pad_ver(result.slider, 13, 0);
        return result;
    }

    /// Mezzo quadrante con la lancetta accanto al valore.
    SoundView createSoundView(lv_obj_t* parent) override {
        const bool landscape = isLandscape();
        SoundView view = FlatSkin::createSoundView(parent);
        lv_obj_t* head = lv_obj_get_parent(view.level);
        lv_obj_set_size(head, landscape ? 126 : lv_pct(100), landscape ? lv_pct(100) : 78);
        view.dial = createPlain(head, 126, 74);
        lv_obj_add_event_cb(view.dial, drawDial, LV_EVENT_DRAW_MAIN, this);
        lv_obj_set_style_text_font(view.level, &ui_dashboard_huge, 0);
        lv_obj_set_style_bg_opa(view.description, LV_OPA_TRANSP, 0);
        lv_obj_set_style_text_color(view.description, kIvory, 0);
        lv_obj_set_style_pad_all(view.description, 0, 0);
        if (landscape) {
            lv_obj_align(view.level, LV_ALIGN_TOP_LEFT, 22, 84);
            lv_obj_align(view.description, LV_ALIGN_TOP_MID, 0, 130);
        } else {
            lv_obj_align(view.level, LV_ALIGN_TOP_LEFT, 138, 6);
            lv_obj_align(view.description, LV_ALIGN_TOP_LEFT, 138, 50);
        }
        placeUnit(view);
        return view;
    }

    void showSound(const SoundView& view, int decibels, const char* description) override {
        FlatSkin::showSound(view, decibels, description);
        lv_obj_set_user_data(view.dial, reinterpret_cast<void*>(static_cast<intptr_t>(decibels)));
        lv_obj_invalidate(view.dial);
    }

protected:
    void styleButtons(lv_style_t& normal, lv_style_t& pressed, lv_style_t& checked,
                      lv_style_t& disabled) override {
        lv_style_set_bg_color(&normal, lv_color_hex(0x30373E));
        lv_style_set_bg_grad_color(&normal, lv_color_hex(0x1E2327));
        lv_style_set_bg_grad_dir(&normal, LV_GRAD_DIR_VER);
        lv_style_set_border_width(&normal, 1);
        lv_style_set_border_color(&normal, kBorder);
        lv_style_set_text_color(&normal, kIvory);
        lv_style_set_bg_grad_dir(&pressed, LV_GRAD_DIR_NONE);
        lv_style_set_bg_color(&pressed, kBorder);
        lv_style_set_bg_grad_dir(&checked, LV_GRAD_DIR_NONE);
        lv_style_set_bg_color(&checked, kIvory);
        lv_style_set_text_color(&checked, kDark);
        lv_style_set_text_color(&disabled, kTick);
    }

    lv_color_t sectionColor() const override { return kOrange; }
    lv_color_t backColor() const override { return kOrange; }
    int32_t sliderInset() const override { return 13; }
    KnobLook knobLook() const override {
        return {24, 20, 38, 4, 0, 4, kIvory, kIvory};
    }

    lv_color_t tabTextColor(bool active) const override { return active ? kIvory : colors.muted; }

    void styleTabBar(lv_obj_t* bar) override {
        lv_obj_set_style_border_side(
            bar, tabsSide() == LV_DIR_BOTTOM ? LV_BORDER_SIDE_TOP : LV_BORDER_SIDE_LEFT, 0);
        lv_obj_set_style_border_width(bar, 1, 0);
        lv_obj_set_style_border_color(bar, kTrack, 0);
    }

    void drawTab(lv_layer_t* layer, const lv_area_t& area, bool active, bool, bool) override {
        if (!active) return;
        drawBox(layer, area, kPanel);
        lv_area_t mark = area;
        if (tabsSide() == LV_DIR_BOTTOM) {
            mark.y2 = mark.y1 + 2;
        } else {
            mark.x2 = mark.x1 + 2;
        }
        drawBox(layer, mark, kOrange);
    }

    void drawBar(lv_layer_t* layer, const lv_area_t& area, int percent) override {
        const lv_color_t color = levelColor(levelOf(percent));
        if (lv_area_get_height(&area) < 20) {
            drawSegments(layer, area, 20, percent, color, kTrack);
            return;
        }
        // Quadrante: tre quarti di giro, dalle 7 e mezza alle 4 e mezza.
        constexpr float kStart = 135;
        constexpr float kSweep = 270;
        const int32_t size = lv_area_get_width(&area);
        const int32_t x = area.x1 + size / 2;
        const int32_t y = area.y1 + size / 2;
        const int32_t radius = size / 2;
        const float angle = kStart + kSweep * static_cast<float>(percent) / 100;
        drawArc(layer, x, y, radius, 5, kStart, kStart + kSweep, kTrack);
        if (percent > 0) drawArc(layer, x, y, radius, 5, kStart, angle, color);
        for (int i = 0; i <= 10; ++i) {
            const float tick = kStart + kSweep * static_cast<float>(i) / 10;
            const auto from = at(x, y, static_cast<float>(radius) - 9, tick);
            const auto to = at(x, y, static_cast<float>(radius) - (i % 5 ? 12 : 14), tick);
            drawLine(layer, from.x, from.y, to.x, to.y, kTick, 1);
        }
        const auto tip = at(x, y, static_cast<float>(radius), angle);
        const auto tail = at(x, y, static_cast<float>(radius) - 11, angle);
        drawLine(layer, tip.x, tip.y, tail.x, tail.y, kOrange, 3);
    }

    void drawSlider(lv_layer_t* layer, lv_obj_t*, const lv_area_t& area, int32_t at) override {
        if (lv_area_get_height(&area) > lv_area_get_width(&area)) {
            const int32_t x = (area.x1 + area.x2) / 2;
            const int32_t top = area.y1 + 13;
            const int32_t bottom = area.y2 - 13;
            for (int i = 0; i <= 10; ++i) {
                const int32_t y = top + (bottom - top) * i / 10;
                drawBox(layer, {area.x1 + (i % 5 ? 12 : 6), y, area.x1 + 19, y}, kTick);
            }
            drawBox(layer, {x - 4, top, x + 3, bottom}, kTrack, 4);
            drawBox(layer, {x - 4, at, x + 3, bottom}, kOrange, 4);
            drawBox(layer, {x - 24, at - 13, x + 23, at + 12}, kIvory, 4);
            drawBox(layer, {x - 24, at - 2, x + 23, at}, kOrange);
            return;
        }
        const int32_t y = (area.y1 + area.y2) / 2;
        drawBox(layer, {area.x1, y - 4, area.x2, y + 3}, kTrack, 4);
        drawBox(layer, {area.x1, y - 4, at, y + 3}, kOrange, 4);
        drawBox(layer, {at - 13, area.y1, at + 12, area.y2}, kIvory, 4);
        drawBox(layer, {at - 1, area.y1, at + 1, area.y2}, kOrange);
    }

private:
    static void drawDial(lv_event_t* event) {
        constexpr int kMin = 30;
        constexpr int kMax = 110;
        const auto angle = [](int decibels) {
            return 180 + 180 * static_cast<float>(LV_CLAMP(kMin, decibels, kMax) - kMin) /
                             (kMax - kMin);
        };
        lv_obj_t* dial = lv_event_get_current_target_obj(event);
        lv_layer_t* layer = lv_event_get_layer(event);
        const lv_area_t area = areaOf(dial);
        const int32_t x = area.x1 + 63;
        const int32_t y = area.y1 + 65;
        const Skin& look = skin();
        drawArc(layer, x, y, 63, 5, angle(30), angle(69), look.levelColor(Level::Normal));
        drawArc(layer, x, y, 63, 5, angle(70), angle(84), look.levelColor(Level::Medium));
        drawArc(layer, x, y, 63, 5, angle(85), angle(110), look.levelColor(Level::High));
        for (int value = kMin; value <= kMax; value += 10) {
            const auto from = at(x, y, 55, angle(value));
            const auto to = at(x, y, 49, angle(value));
            drawLine(layer, from.x, from.y, to.x, to.y, kTick, 1);
            if ((value - kMin) % 20) continue;
            const auto center = at(x, y, 37, angle(value));
            lv_draw_label_dsc_t dsc;
            lv_draw_label_dsc_init(&dsc);
            char text[4];
            lv_snprintf(text, sizeof(text), "%d", value);
            dsc.text = text;
            dsc.text_local = true;
            dsc.font = look.fonts.small;
            dsc.color = look.colors.muted;
            dsc.align = LV_TEXT_ALIGN_CENTER;
            const auto cx = static_cast<int32_t>(center.x);
            const bool atEnd = value == kMin || value == kMax;
            const auto cy = static_cast<int32_t>(center.y) - (atEnd ? 5 : 0);
            const int32_t half = lv_font_get_line_height(dsc.font) / 2;
            const lv_area_t place = {cx - 14, cy - half, cx + 14, cy + half};
            lv_draw_label(layer, &dsc, &place);
        }
        const auto decibels =
            static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(dial)));
        const auto tip = at(x, y, 48, angle(decibels));
        drawLine(layer, static_cast<float>(x), static_cast<float>(y), tip.x, tip.y, kOrange, 3,
                 true);
        drawBox(layer, {x - 6, y - 6, x + 6, y + 6}, kIvory, LV_RADIUS_CIRCLE);
    }

    static void styleFace(lv_obj_t* obj, int32_t border) {
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(obj, lv_color_hex(0x30373E), 0);
        lv_obj_set_style_bg_grad_color(obj, lv_color_hex(0x1E2327), 0);
        lv_obj_set_style_bg_grad_dir(obj, LV_GRAD_DIR_VER, 0);
        lv_obj_set_style_border_width(obj, border, 0);
        lv_obj_set_style_border_color(obj, kBorder, 0);
    }
};
}  // namespace

Skin& dashboardSkin() {
    static DashboardSkin instance;
    return instance;
}
}  // namespace ui
