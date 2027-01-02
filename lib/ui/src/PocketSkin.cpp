#include "Draw.h"
#include "Skin.h"
#include "UiFonts.h"
#include "UiLayout.h"

// Tascabile: quattro tonalità e caratteri a pixel, come le console portatili di una volta.
namespace ui {
namespace {
const lv_color_t kLight = lv_color_hex(0xD6DFB4);
const lv_color_t kMid = lv_color_hex(0xAAB884);
const lv_color_t kDim = lv_color_hex(0x4B5A34);
const lv_color_t kDark = lv_color_hex(0x18220F);
constexpr int32_t kBorder = 2;

class PocketSkin : public FlatSkin {
public:
    PocketSkin()
        : FlatSkin("Tascabile",
                   {&ui_pocket_text, &ui_pocket_text, &ui_pocket_title, &ui_pocket_text,
                    &ui_pocket_huge, &ui_pocket_icons, &ui_pocket_icons, &ui_pocket_icons_large},
                   {kLight, kDark, kDark, kMid, kMid, kDark, kLight}, {40, 40, 7, 6, 0}) {
        swatch[0] = kLight;
        swatch[1] = kDark;
        swatch[2] = kDim;
        swatch[3] = kMid;
    }

    lv_color_t accent() const override { return kDark; }
    lv_color_t levelColor(Level) const override { return kDark; }

    void fillHome(lv_obj_t* content, const AppDescriptor* apps, size_t count,
                  const TileFactory& newTile) override {
        const int32_t columns = gridColumns();
        const int32_t rows = LV_MAX((static_cast<int32_t>(count) + columns - 1) / columns,
                                    isLandscape() ? 3 : 4);
        const int32_t space =
            screenHeight() - metrics.header - 2 * metrics.padding - (rows - 1) * metrics.gap;
        const int32_t height = LV_MAX(space / rows, 56);
        const int32_t width =
            (screenWidth() - 2 * metrics.padding - (columns - 1) * metrics.gap) / columns;
        lv_obj_set_flex_flow(content, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_style_pad_all(content, metrics.padding, 0);
        lv_obj_set_style_pad_gap(content, metrics.gap, 0);
        for (size_t i = 0; i < static_cast<size_t>(rows * columns); ++i) {
            if (i >= count) {
                // Posti liberi: un riquadro punteggiato.
                lv_obj_t* slot = createPlain(content, width, height);
                lv_obj_add_event_cb(slot, drawSlot, LV_EVENT_DRAW_MAIN, nullptr);
                continue;
            }
            lv_obj_t* tile = newTile(content, i);
            lv_obj_set_size(tile, width, height);
            lv_obj_t* icon = lv_label_create(tile);
            lv_label_set_text(icon, appSymbol(apps[i]));
            lv_obj_set_style_text_font(icon, fonts.icon, 0);
            lv_obj_align(icon, LV_ALIGN_CENTER, 0, -10);
            lv_obj_t* label = lv_label_create(tile);
            lv_label_set_text(label, apps[i].name);
            lv_obj_align(label, LV_ALIGN_CENTER, 0, 14);
        }
    }

    /// Riquadro con il titolo in una fascia, oppure il solo titolo.
    lv_obj_t* createSection(lv_obj_t* parent, const char* title, bool framed,
                            lv_obj_t** titleLabel) override {
        lv_obj_t* label = nullptr;
        lv_obj_t* body = FlatSkin::createSection(parent, title, framed, &label);
        if (titleLabel) *titleLabel = label;
        if (!framed) return body;
        frame(lv_obj_get_parent(body));
        styleBand(label);
        return body;
    }

    lv_obj_t* createNotice(lv_obj_t* parent, const char* symbol, const char* title,
                           const char* text) override {
        lv_obj_t* notice = FlatSkin::createNotice(parent, symbol, title, text);
        lv_obj_set_style_text_line_space(lv_obj_get_child(notice, 2), 3, 0);
        return notice;
    }

    /// Le voci si toccano, divise da linee; quella attiva è scura e ha un cursore.
    void createOrientations(lv_obj_t* parent, const char* const (&names)[4],
                            lv_obj_t* (&buttons)[4]) override {
        const int columns = isLandscape() ? 1 : 2;
        setGrid(parent, columns, 4 / columns, kBorder);
        lv_obj_set_style_bg_color(parent, kDark, 0);
        lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);
        for (size_t i = 0; i < 4; ++i) {
            lv_obj_t* button = buttons[i] = createButton(parent, names[i]);
            placeInGrid(button, i, columns);
            lv_obj_set_style_border_width(button, 0, 0);
            lv_obj_set_style_pad_left(button, 16, 0);
            lv_obj_t* label = lv_obj_get_child(button, 0);
            lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, 0);
            lv_obj_set_style_text_line_space(label, -3, 0);
            lv_obj_add_event_cb(button, drawCursor, LV_EVENT_DRAW_MAIN, nullptr);
        }
    }

    lv_obj_t* createShutter(lv_obj_t* parent) override {
        lv_obj_t* shutter = lv_button_create(parent);
        lv_obj_set_style_bg_color(shutter, kMid, 0);
        lv_obj_set_style_bg_color(shutter, kLight, LV_STATE_DISABLED);
        lv_obj_t* icon = lv_label_create(shutter);
        lv_label_set_text(icon, appSymbol({"camera", "", "", nullptr}));
        lv_obj_set_style_text_font(icon, fonts.icon, 0);
        lv_obj_center(icon);
        return shutter;
    }

    MonitorPage fillMonitor(lv_obj_t* page) override {
        const bool landscape = isLandscape();
        lv_obj_set_flex_flow(page, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_hor(page, metrics.padding, 0);
        lv_obj_set_style_pad_ver(page, landscape ? 4 : 6, 0);
        lv_obj_set_style_pad_gap(page, metrics.gap, 0);
        MonitorPage result;
        result.gauges = createSection(page, "PC", true, nullptr);
        result.limits = createSection(page, "", true, &result.limitsTitle);
        for (lv_obj_t* body : {result.gauges, result.limits}) {
            lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_flex_align(body, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START,
                                  LV_FLEX_ALIGN_START);
            lv_obj_set_style_pad_hor(body, 6, 0);
            lv_obj_set_style_pad_row(body, 0, 0);
            lv_obj_t* section = lv_obj_get_parent(body);
            if (landscape) lv_obj_set_height(section, lv_pct(100));
            lv_obj_set_flex_grow(section, landscape ? 1 : body == result.gauges ? 9 : 13);
        }
        return result;
    }

    Meter createGauge(lv_obj_t* parent, const char* name) override {
        const bool landscape = isLandscape();
        Meter meter;
        lv_obj_t* column = parent;
        if (landscape) {
            column = createFlow(parent, LV_FLEX_FLOW_COLUMN, lv_pct(100), LV_SIZE_CONTENT, 1);
        }
        lv_obj_t* row = createFlow(column, LV_FLEX_FLOW_ROW, lv_pct(100), LV_SIZE_CONTENT, 6);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_t* label = createLabel(row, name, fonts.text);
        lv_obj_set_width(label, 30);
        if (landscape) lv_obj_set_flex_grow(label, 1);
        meter.bar = createBar(landscape ? column : row, lv_pct(100), landscape ? 8 : 10);
        if (!landscape) {
            lv_obj_set_width(meter.bar, 0);
            lv_obj_set_flex_grow(meter.bar, 1);
        }
        meter.temperature = createLabel(row, " ", fonts.text);
        meter.value = createLabel(row, "n/d", fonts.text);
        lv_obj_set_width(meter.temperature, 36);
        lv_obj_set_width(meter.value, 38);
        for (lv_obj_t* text : {meter.temperature, meter.value}) {
            lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_RIGHT, 0);
        }
        return meter;
    }

    Meter createLimit(lv_obj_t* parent, const char* name) override {
        const Meter meter = FlatSkin::createLimit(parent, name);
        if (isLandscape()) {
            lv_obj_t* column = lv_obj_get_parent(meter.bar);
            lv_obj_set_flex_grow(column, 0);
            lv_obj_set_style_pad_gap(column, 1, 0);
            lv_obj_set_height(meter.bar, 6);
            lv_obj_set_style_text_line_space(meter.note, -4, 0);
        }
        return meter;
    }

    void showMeter(const Meter& meter, int percent, int temperature) override {
        FlatSkin::showMeter(meter, percent, temperature);
        // Dalla metà in su il valore è in negativo.
        const bool notable = levelOf(percent) != Level::Normal;
        lv_obj_set_style_bg_color(meter.value, kDark, 0);
        lv_obj_set_style_bg_opa(meter.value, notable ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_text_color(meter.value, notable ? kLight : kDark, 0);
        lv_obj_set_style_pad_hor(meter.value, 4, 0);
    }

    void showTrack(const TrackView& track, lv_obj_t* keys, bool shown) override {
        FlatSkin::showTrack(track, keys, shown);
        if (track.row) lv_obj_set_height(keys, shown ? 46 : 62);
    }

    lv_obj_t* createMediaKeys(lv_obj_t* page) override {
        return createFlow(page, LV_FLEX_FLOW_ROW, lv_pct(100), isLandscape() ? 46 : 62,
                          metrics.gap);
    }

    lv_obj_t* createPad(lv_obj_t* page) override {
        lv_obj_t* pad = FlatSkin::createPad(page);
        lv_obj_set_style_bg_color(pad, kLight, 0);
        lv_obj_set_style_border_width(pad, kBorder, 0);
        lv_obj_set_style_border_color(pad, kDark, 0);
        lv_obj_add_event_cb(
            pad,
            [](lv_event_t* event) {
                lv_area_t area = areaOf(lv_event_get_current_target_obj(event));
                lv_area_increase(&area, -4, -4);
                drawFrame(lv_event_get_layer(event), area, kMid, kBorder);
            },
            LV_EVENT_DRAW_MAIN, nullptr);
        return pad;
    }

    Slider createSlider(lv_obj_t* parent, const char* name, const char* symbol, int32_t min,
                        int32_t max, bool media) override {
        Slider result;
        result.name = name;
        if (media && isLandscape()) {
            // Una riga sola: nome, cursore e valore.
            lv_obj_t* row = createFlow(parent, LV_FLEX_FLOW_ROW, lv_pct(100), 40, 6);
            frame(row);
            lv_obj_set_style_pad_hor(row, 6, 0);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                                  LV_FLEX_ALIGN_CENTER);
            lv_obj_set_width(createLabel(row, name, fonts.text), 76);
            result.slider = createSliderObject(row, min, max);
            lv_obj_set_height(result.slider, 32);
            lv_obj_set_flex_grow(result.slider, 1);
            result.value = createLabel(row, "n/d", fonts.text);
            lv_obj_set_width(result.value, 36);
            lv_obj_set_style_text_align(result.value, LV_TEXT_ALIGN_RIGHT, 0);
            return result;
        }
        (void)symbol;
        lv_obj_t* panel =
            createFlow(parent, LV_FLEX_FLOW_COLUMN, lv_pct(100), LV_SIZE_CONTENT, 0);
        frame(panel);
        result.value = createValueRow(panel, name, fonts.text, fonts.text);
        styleBand(lv_obj_get_parent(result.value));
        const int32_t margin = media ? 4 : 2;
        result.slider = createSliderObject(panel, min, max);
        lv_obj_set_size(result.slider, lv_pct(100), 34);
        lv_obj_set_style_margin_ver(result.slider, margin, 0);
        lv_obj_set_style_pad_hor(result.slider, sliderInset() + 6, 0);
        return result;
    }

    /// Chi aspetta l'utente è in negativo.
    lv_obj_t* createBanner(lv_obj_t* parent, const char* symbol, const char* title,
                           const char* text, bool urgent) override {
        lv_obj_t* banner = FlatSkin::createBanner(parent, symbol, title, text, urgent);
        lv_obj_set_style_bg_color(banner, urgent ? kDark : kMid, 0);
        lv_obj_set_style_border_color(banner, urgent ? kLight : kDark, 0);
        lv_obj_t* column = lv_obj_get_child(banner, 1);
        for (lv_obj_t* label : {lv_obj_get_child(banner, 0), lv_obj_get_child(column, 0),
                                lv_obj_get_child(column, 1)}) {
            lv_obj_set_style_text_color(label, urgent ? kLight : kDark, 0);
        }
        return banner;
    }

    lv_obj_t* createFacts(lv_obj_t* parent) override {
        lv_obj_t* body = createSection(parent, "Sistema", true, nullptr);
        lv_obj_set_height(lv_obj_get_parent(body), lv_pct(100));
        lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
        return body;
    }

    lv_obj_t* createFact(lv_obj_t* parent, const char* name, size_t index) override {
        lv_obj_t* value = FlatSkin::createFact(parent, name, index);
        lv_obj_t* row = lv_obj_get_parent(value);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_min_height(row, 18, 0);
        lv_obj_set_style_pad_hor(row, 6, 0);
        lv_obj_set_style_bg_color(row, index % 2 ? kLight : kMid, 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        return value;
    }

    SoundView createSoundView(lv_obj_t* parent) override {
        const bool landscape = isLandscape();
        lv_obj_set_flex_flow(parent, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_gap(parent, metrics.gap, 0);
        SoundView view;
        lv_obj_t* head = createSection(parent, "Livello", true, nullptr);
        lv_obj_t* chart = createSection(parent, "Ultimi 3 minuti", true, nullptr);
        if (landscape) {
            lv_obj_set_size(lv_obj_get_parent(head), 116, lv_pct(100));
            lv_obj_set_height(lv_obj_get_parent(chart), lv_pct(100));
        } else {
            lv_obj_set_height(lv_obj_get_parent(head), 90);
        }
        lv_obj_set_flex_grow(lv_obj_get_parent(chart), 1);

        view.level = createLabel(head, "--", fonts.huge);
        view.unit = createLabel(head, "dB", fonts.title);
        view.description = createLabel(head, "Ascolto...", fonts.text);
        lv_obj_set_style_bg_color(view.description, kDark, 0);
        lv_obj_set_style_bg_opa(view.description, LV_OPA_COVER, 0);
        lv_obj_set_style_text_color(view.description, kLight, 0);
        lv_obj_set_style_pad_hor(view.description, 6, 0);
        lv_obj_set_style_pad_ver(view.description, 2, 0);
        if (landscape) {
            lv_obj_align(view.level, LV_ALIGN_TOP_LEFT, 12, 6);
            lv_obj_align(view.description, LV_ALIGN_TOP_MID, 0, 76);
        } else {
            lv_obj_align(view.level, LV_ALIGN_LEFT_MID, 12, 0);
            lv_obj_align(view.description, LV_ALIGN_RIGHT_MID, -10, 0);
        }
        lv_obj_set_flex_flow(chart, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_all(chart, 5, 0);
        view.plot = createPlain(chart, lv_pct(100), 0);
        lv_obj_set_flex_grow(view.plot, 1);
        view.low = createLabel(landscape ? head : chart, "", fonts.text);
        if (landscape) {
            lv_obj_align(view.low, LV_ALIGN_BOTTOM_MID, 0, -3);
        } else {
            lv_obj_set_width(view.low, lv_pct(100));
            lv_obj_set_style_text_align(view.low, LV_TEXT_ALIGN_CENTER, 0);
        }
        placeUnit(view);
        return view;
    }

    void showSound(const SoundView& view, int decibels, const char* description) override {
        lv_label_set_text_fmt(view.level, "%d", decibels);
        lv_label_set_text(view.description, description);
        placeUnit(view);
    }
    bool barPlot() const override { return true; }

    /// I titoli dei suggerimenti stanno su una fascia.
    void showHints(lv_obj_t* pad, const Hint* hints, size_t count) override {
        FlatSkin::showHints(pad, hints, count);
        for (uint32_t i = 0; i < lv_obj_get_child_count(pad); ++i) {
            if (count > 1 && i % 2) continue;
            lv_obj_t* title = lv_obj_get_child(pad, static_cast<int32_t>(i));
            lv_obj_set_style_bg_color(title, kMid, 0);
            lv_obj_set_style_bg_opa(title, LV_OPA_COVER, 0);
            lv_obj_set_style_pad_hor(title, 6, 0);
        }
    }

protected:
    void styleButtons(lv_style_t& normal, lv_style_t& pressed, lv_style_t& checked,
                      lv_style_t& disabled) override {
        lv_style_set_bg_color(&normal, kLight);
        lv_style_set_border_width(&normal, kBorder);
        lv_style_set_border_color(&normal, kDark);
        lv_style_set_text_color(&normal, kDark);
        lv_style_set_bg_color(&pressed, kMid);
        lv_style_set_bg_color(&checked, kDark);
        lv_style_set_text_color(&checked, kLight);
        lv_style_set_bg_color(&disabled, kMid);
        lv_style_set_text_color(&disabled, kDim);
    }

    /// Ombra interna a destra e in basso.
    void decorateButton(lv_obj_t* button) override {
        lv_obj_add_event_cb(
            button,
            [](lv_event_t* event) {
                lv_obj_t* target = lv_event_get_current_target_obj(event);
                if (lv_obj_get_state(target) &
                    (LV_STATE_CHECKED | LV_STATE_PRESSED | LV_STATE_DISABLED)) {
                    return;
                }
                if (lv_obj_get_style_border_width(target, LV_PART_MAIN) == 0) return;
                lv_layer_t* layer = lv_event_get_layer(event);
                const lv_area_t area = areaOf(target);
                drawBox(layer, {area.x1 + 4, area.y2 - 3, area.x2 - 2, area.y2 - 2}, kMid);
                drawBox(layer, {area.x2 - 3, area.y1 + 4, area.x2 - 2, area.y2 - 2}, kMid);
            },
            LV_EVENT_DRAW_MAIN, nullptr);
    }

    lv_color_t headerColor() const override { return kDark; }
    lv_color_t headerTextColor() const override { return kLight; }
    int32_t sliderInset() const override { return 11; }
    KnobLook knobLook() const override { return {26, 20, 40, 2, 2, 0, kLight, kDark}; }

    lv_color_t tabTextColor(bool active) const override { return active ? kLight : kDark; }

    void styleTabBar(lv_obj_t* bar) override {
        lv_obj_set_style_bg_color(bar, kDark, 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_top(bar, kBorder, 0);
        lv_obj_set_style_pad_column(bar, kBorder, 0);
    }

    void drawTab(lv_layer_t* layer, const lv_area_t& area, bool active, bool, bool) override {
        drawBox(layer, area, active ? kDark : kMid);
    }

    void drawBar(lv_layer_t* layer, const lv_area_t& area, int percent) override {
        const int count = lv_area_get_width(&area) / 10;
        drawSegments(layer, area, LV_MAX(count, 1), percent, kDark, kMid);
    }

    void drawSlider(lv_layer_t* layer, lv_obj_t* slider, const lv_area_t& area,
                    int32_t at) override {
        const int32_t y = (area.y1 + area.y2) / 2;
        const int32_t margin = lv_obj_get_style_pad_left(slider, LV_PART_MAIN) - sliderInset();
        const int32_t left = area.x1 + margin;
        drawFrame(layer, {left, y - 5, area.x2 - margin, y + 4}, kDark, kBorder);
        drawBox(layer, {left, y - 5, at, y + 4}, kDark);
        const lv_area_t thumb = {at - 11, y - 16, at + 10, y + 15};
        drawBox(layer, thumb, kLight);
        drawFrame(layer, thumb, kDark, kBorder);
        for (const int32_t x : {at - 5, at - 1, at + 3}) {
            drawBox(layer, {x, y - 7, x + 1, y + 6}, kDark);
        }
    }

private:
    static void frame(lv_obj_t* obj) {
        lv_obj_set_style_border_width(obj, kBorder, 0);
        lv_obj_set_style_border_color(obj, kDark, 0);
        lv_obj_set_style_pad_gap(obj, 0, 0);
    }

    /// Fascia con il titolo di un riquadro.
    static void styleBand(lv_obj_t* obj) {
        lv_obj_set_height(obj, 21);
        lv_obj_set_style_bg_color(obj, kMid, 0);
        lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_hor(obj, 6, 0);
        lv_obj_set_style_border_side(obj, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(obj, kBorder, 0);
        lv_obj_set_style_border_color(obj, kDark, 0);
    }

    static void drawSlot(lv_event_t* event) {
        lv_layer_t* layer = lv_event_get_layer(event);
        const lv_area_t area = areaOf(lv_event_get_current_target_obj(event));
        for (int32_t x = area.x1; x < area.x2; x += 6) {
            drawBox(layer, {x, area.y1, x + 1, area.y1 + 1}, kMid);
            drawBox(layer, {x, area.y2 - 1, x + 1, area.y2}, kMid);
        }
        for (int32_t y = area.y1; y < area.y2; y += 6) {
            drawBox(layer, {area.x1, y, area.x1 + 1, y + 1}, kMid);
            drawBox(layer, {area.x2 - 1, y, area.x2, y + 1}, kMid);
        }
    }

    static void drawCursor(lv_event_t* event) {
        lv_obj_t* button = lv_event_get_current_target_obj(event);
        if (!lv_obj_has_state(button, LV_STATE_CHECKED)) return;
        const lv_area_t area = areaOf(button);
        const int32_t x = area.x1 + 5;
        const int32_t y = (area.y1 + area.y2) / 2;
        for (int32_t i = 0; i < 3; ++i) {
            drawBox(lv_event_get_layer(event),
                    {x + 2 * i, y - 5 + 2 * i, x + 2 * i + 1, y + 4 - 2 * i}, kLight);
        }
    }
};
}  // namespace

Skin& pocketSkin() {
    static PocketSkin instance;
    return instance;
}
}  // namespace ui
