#include "Skin.h"

#include <cstring>
#include <iterator>
#include <string>
#include <utility>

#include "Draw.h"
#include "UiFonts.h"
#include "UiIcons.h"
#include "UiLayout.h"

namespace {
ui::Style current = ui::Style::Classic;
std::function<void()> styleHandler;

lv_color_t darkGrey() { return lv_palette_darken(LV_PALETTE_BLUE_GREY, 3); }

/// Le icone della schermata principale riempiono lo schermo entro questi limiti; se sono
/// troppe, si scorre.
constexpr int32_t kMinTileHeight = 54;
constexpr int32_t kMaxTileHeight = 80;
}  // namespace

namespace ui {

// --- Scelta dello stile ------------------------------------------------------------------

Skin& skinOf(Style style) {
    static Skin classic;
    switch (style) {
        case Style::Mosaic: return mosaicSkin();
        case Style::Dashboard: return dashboardSkin();
        case Style::Metro: return metroSkin();
        case Style::Pocket: return pocketSkin();
        case Style::Classic: break;
    }
    return classic;
}

Skin& skin() { return skinOf(current); }

Style style() { return current; }

void setStyle(Style style) {
    if (style == current) return;
    current = style;
    if (styleHandler) styleHandler();
}

Style styleFromInt(int value) {
    return value > 0 && value < static_cast<int>(kStyleCount) ? static_cast<Style>(value)
                                                              : Style::Classic;
}

void onStyleChanged(std::function<void()> handler) { styleHandler = std::move(handler); }

Level levelOf(int percent) {
    return percent >= 80 ? Level::High : percent >= 50 ? Level::Medium : Level::Normal;
}

Level soundLevel(int decibels) {
    return decibels >= 85 ? Level::High : decibels >= 70 ? Level::Medium : Level::Normal;
}

const char* const kOrientationSymbols[4] = {UI_SYMBOL_PORTRAIT, UI_SYMBOL_LANDSCAPE,
                                            UI_SYMBOL_PORTRAIT_FLIPPED,
                                            UI_SYMBOL_LANDSCAPE_FLIPPED};

const char* appSymbol(const AppDescriptor& app) {
    if (current == Style::Classic) return app.icon;
    struct Symbol {
        const char* id;
        const char* symbol;
    };
    static constexpr Symbol kSymbols[] = {
        {"pc-deck", UI_SYMBOL_KEYBOARD}, {"screen-saver", UI_SYMBOL_IMAGE},
        {"games", UI_SYMBOL_GAMEPAD},    {"settings", UI_SYMBOL_SLIDERS},
        {"led", UI_SYMBOL_DROP},         {"sd-card", UI_SYMBOL_CARD},
        {"camera", UI_SYMBOL_CAMERA},    {"sound-meter", UI_SYMBOL_WAVE},
        {"piano", UI_SYMBOL_PIANO},
    };
    for (const Symbol& symbol : kSymbols) {
        if (std::strcmp(symbol.id, app.id) == 0) return symbol.symbol;
    }
    return app.icon;  // Lo disegna il carattere di riserva.
}

// --- Griglie -----------------------------------------------------------------------------

void setGrid(lv_obj_t* obj, int columns, int rows, int32_t gap) {
    constexpr int kMax = 6;
    static int32_t tracks[kMax + 1][kMax + 1];
    for (const int count : {columns, rows}) {
        for (int i = 0; i < count; ++i) tracks[count][i] = LV_GRID_FR(1);
        tracks[count][count] = LV_GRID_TEMPLATE_LAST;
    }
    lv_obj_set_grid_dsc_array(obj, tracks[columns], tracks[rows]);
    lv_obj_set_layout(obj, LV_LAYOUT_GRID);
    lv_obj_set_style_pad_gap(obj, gap, 0);
}

int32_t textWidth(const char* text, const lv_font_t* font) {
    lv_point_t size;
    lv_text_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

void placeInGrid(lv_obj_t* obj, size_t index, int columns) {
    const auto at = static_cast<int32_t>(index);
    lv_obj_set_grid_cell(obj, LV_GRID_ALIGN_STRETCH, at % columns, 1, LV_GRID_ALIGN_STRETCH,
                         at / columns, 1);
}

// --- Classica ----------------------------------------------------------------------------

Skin::Skin(const char* name, const Fonts& fonts, const Colors& colors, const Metrics& metrics)
    : name(name), fonts(fonts), colors(colors), metrics(metrics) {}

Skin::Skin()
    : Skin("Classica",
           {&ui_font_14, &ui_font_14, &ui_font_20, &ui_font_20, &lv_font_montserrat_48,
            &ui_font_14, &ui_font_20, &lv_font_montserrat_28},
           {lv_color_hex(0x15171A), lv_color_hex(0xFAFAFA), lv_palette_main(LV_PALETTE_GREY),
            lv_palette_main(LV_PALETTE_GREY), lv_palette_darken(LV_PALETTE_BLUE_GREY, 4),
            lv_palette_main(LV_PALETTE_AMBER), lv_color_white()},
           {40, 38, 10, 10, 8}) {
    swatch[0] = lv_color_hex(0x101418);
    swatch[1] = accent();
    swatch[2] = swatch[3] = darkGrey();
}

void Skin::activate() {
    lv_display_t* display = lv_display_get_default();
    lv_display_set_theme(display, lv_theme_default_init(display, lv_palette_main(LV_PALETTE_BLUE),
                                                        lv_palette_main(LV_PALETTE_TEAL), true,
                                                        &ui_font_14));
}

/// Tonalità scure, su cui il testo bianco resta leggibile.
lv_color_t Skin::levelColor(Level level) const {
    switch (level) {
        case Level::High: return lv_palette_darken(LV_PALETTE_RED, 2);
        case Level::Medium: return lv_palette_darken(LV_PALETTE_ORANGE, 3);
        case Level::Normal: break;
    }
    return lv_palette_darken(LV_PALETTE_GREEN, 2);
}

lv_obj_t* Skin::createHeader(lv_obj_t* screen, const char* title, bool back) {
    lv_obj_t* header = createPlain(screen, lv_pct(100), metrics.header);
    lv_obj_set_scrollable(header, false);
    lv_obj_t* button = nullptr;
    if (back) {
        button = lv_button_create(header);
        lv_obj_set_size(button, 48, metrics.header - 4);
        lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
        lv_obj_set_style_shadow_width(button, 0, 0);
        lv_obj_center(createLabel(button, LV_SYMBOL_LEFT, &ui_font_20, lv_color_white()));
        lv_obj_align(button, LV_ALIGN_LEFT_MID, 2, 0);
    }
    lv_obj_t* label = lv_label_create(header);
    lv_label_set_text(label, title);
    lv_obj_set_style_text_font(label, &ui_font_20, 0);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, back ? 56 : kPadding, 0);
    return button;
}

void Skin::fillHome(lv_obj_t* content, const AppDescriptor* apps, size_t count,
                    const TileFactory& newTile) {
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_style_pad_all(content, gridGap(), 0);
    lv_obj_set_style_pad_gap(content, gridGap(), 0);
    const int32_t rows = (static_cast<int32_t>(count) + gridColumns() - 1) / gridColumns();
    const int32_t space = screenHeight() - metrics.header - (rows + 1) * gridGap();
    const int32_t height = LV_CLAMP(kMinTileHeight, space / LV_MAX(rows, 1), kMaxTileHeight);
    for (size_t i = 0; i < count; ++i) {
        lv_obj_t* tile = newTile(content, i);
        lv_obj_set_size(tile, gridItemWidth(), height);
        lv_obj_set_style_pad_ver(tile, 4, 0);
        lv_obj_set_style_pad_hor(tile, 0, 0);
        lv_obj_set_style_bg_color(tile, darkGrey(), 0);

        lv_obj_t* icon = lv_label_create(tile);
        lv_label_set_text(icon, apps[i].icon);
        lv_obj_set_style_text_font(icon, &lv_font_montserrat_28, 0);
        lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 0);

        lv_obj_t* label = lv_label_create(tile);
        lv_label_set_text(label, apps[i].name);
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_size(label, lv_pct(100), lv_font_get_line_height(&ui_font_14));
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, 0);
    }
}

lv_obj_t* Skin::createSection(lv_obj_t* parent, const char* title, bool framed,
                              lv_obj_t** titleLabel) {
    lv_obj_t* section =
        createFlow(parent, LV_FLEX_FLOW_COLUMN, lv_pct(100), LV_SIZE_CONTENT, 4);
    if (!framed) {
        // Una linea lo distingue da ciò che precede.
        lv_obj_set_style_border_side(section, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_width(section, 1, 0);
        lv_obj_set_style_border_color(section, colors.line, 0);
        lv_obj_set_style_pad_top(section, 4, 0);
    }
    lv_obj_t* label = lv_label_create(section);
    lv_label_set_text(label, title);
    lv_obj_set_width(label, lv_pct(100));
    if (titleLabel) *titleLabel = label;
    lv_obj_t* body = createPlain(section, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_scrollable(body, false);
    return body;
}

lv_obj_t* Skin::createText(lv_obj_t* parent, const char* text) {
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_width(label, lv_pct(100));
    return label;
}

lv_obj_t* Skin::createNotice(lv_obj_t* parent, const char* symbol, const char* title,
                             const char* text) {
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text_fmt(label, "%s\n\n%s\n\n%s", symbol, title, text);
    lv_obj_set_width(label, 200);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(label);
    return label;
}

lv_obj_t* Skin::createButton(lv_obj_t* parent, const char* text) {
    lv_obj_t* button = lv_button_create(parent);
    lv_obj_set_style_pad_hor(button, 2, 0);
    lv_obj_set_style_pad_ver(button, 0, 0);
    lv_obj_t* label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_set_width(label, lv_pct(100));
    lv_obj_set_style_text_line_space(label, -2, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(label);
    return button;
}

void Skin::makeSecondary(lv_obj_t* button) {
    lv_obj_set_style_bg_color(button, darkGrey(), 0);
    lv_obj_set_style_bg_color(button, lv_palette_main(LV_PALETTE_BLUE), LV_STATE_CHECKED);
}

lv_obj_t* Skin::createTool(lv_obj_t* parent, const char* text) {
    lv_obj_t* button = createButton(parent, text);
    makeSecondary(button);
    return button;
}

lv_obj_t* Skin::createAppButton(lv_obj_t* parent, const char* text, size_t) {
    return createTool(parent, text);
}

int32_t Skin::appGap() const { return gridGap(); }

int Skin::appColumns() const { return gridColumns(); }

void Skin::createOrientations(lv_obj_t* parent, const char* const (&names)[4],
                              lv_obj_t* (&buttons)[4]) {
    const int columns = isLandscape() ? 1 : 2;
    setGrid(parent, columns, 4 / columns, 6);
    for (size_t i = 0; i < 4; ++i) {
        buttons[i] = createTool(parent, names[i]);
        placeInGrid(buttons[i], i, columns);
    }
}

lv_obj_t* Skin::createChoice(lv_obj_t* parent, const char* text, size_t, bool) {
    lv_obj_t* choice = lv_button_create(parent);
    lv_obj_set_size(choice, lv_pct(100), isLandscape() ? 38 : 50);
    makeSecondary(choice);
    lv_obj_t* label = lv_label_create(choice);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &ui_font_20, 0);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);
    return choice;
}

lv_obj_t* Skin::createStyleRow(lv_obj_t* parent, const Skin& style, bool checked) {
    lv_obj_t* row = lv_button_create(parent);
    lv_obj_set_width(row, lv_pct(100));
    lv_obj_set_flex_grow(row, 1);
    lv_obj_set_style_min_height(row, 30, 0);
    lv_obj_set_style_pad_ver(row, 0, 0);
    makeSecondary(row);
    lv_obj_set_state(row, LV_STATE_CHECKED, checked);

    lv_obj_t* preview = createFlow(row, LV_FLEX_FLOW_ROW, 44, 28, 2);
    lv_obj_set_clickable(preview, false);
    lv_obj_set_style_pad_all(preview, 4, 0);
    lv_obj_set_style_bg_color(preview, style.swatch[0], 0);
    lv_obj_set_style_bg_opa(preview, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(preview, 1, 0);
    lv_obj_set_style_border_color(preview, lv_color_hex(0x161B22), 0);
    for (int i = 1; i < 4; ++i) {
        lv_obj_t* bar = createPlain(preview, 0, lv_pct(100));
        lv_obj_set_flex_grow(bar, 1);
        lv_obj_set_clickable(bar, false);
        lv_obj_set_style_bg_color(bar, style.swatch[i], 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    }
    lv_obj_align(preview, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t* label = lv_label_create(row);
    lv_label_set_text(label, style.name);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 56, 0);
    if (checked) {
        lv_obj_t* mark = lv_label_create(row);
        lv_label_set_text(mark, LV_SYMBOL_OK);
        lv_obj_set_style_text_font(mark, fonts.icon, 0);
        lv_obj_align(mark, LV_ALIGN_RIGHT_MID, 0, 0);
    }
    lv_obj_set_style_pad_hor(row, 12, 0);
    return row;
}

/// Come nelle fotocamere: un cerchio bianco con un anello intorno.
lv_obj_t* Skin::createShutter(lv_obj_t* parent) {
    lv_obj_t* shutter = lv_button_create(parent);
    lv_obj_remove_style_all(shutter);
    lv_obj_set_style_radius(shutter, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(shutter, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(shutter, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(shutter, lv_palette_main(LV_PALETTE_RED), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(shutter, LV_OPA_30, LV_STATE_DISABLED);
    lv_obj_set_style_outline_width(shutter, 3, 0);
    lv_obj_set_style_outline_pad(shutter, 3, 0);
    lv_obj_set_style_outline_color(shutter, lv_palette_main(LV_PALETTE_GREY), 0);
    return shutter;
}

lv_obj_t* Skin::createTabs(lv_obj_t* parent) {
    lv_obj_t* tabs = lv_tabview_create(parent);
    lv_tabview_set_tab_bar_position(tabs, tabsSide());
    lv_tabview_set_tab_bar_size(tabs, tabsSide() == LV_DIR_BOTTOM ? metrics.tabs : sideTabsWidth());
    // Lo scorrimento laterale tra le schede si confonderebbe con i cursori.
    lv_obj_set_scrollable(lv_tabview_get_content(tabs), false);
    return tabs;
}

void Skin::finishTabs(lv_obj_t* tabs) {
    // In verticale quattro schede uguali non bastano per "Trackpad": ognuna segue il suo nome.
    lv_obj_t* bar = lv_tabview_get_tab_bar(tabs);
    lv_obj_update_layout(bar);
    for (uint32_t i = 0; i < lv_obj_get_child_count(bar); ++i) {
        lv_obj_t* tab = lv_obj_get_child(bar, static_cast<int32_t>(i));
        lv_obj_set_style_pad_hor(tab, 0, 0);
        lv_obj_set_flex_grow(
            tab, static_cast<uint8_t>(lv_obj_get_width(lv_obj_get_child(tab, 0)) + 12));
    }
}

MonitorPage Skin::fillMonitor(lv_obj_t* page) {
    // Due blocchi divisi da una linea: uno sotto l'altro in verticale, affiancati in orizzontale.
    const bool landscape = isLandscape();
    lv_obj_set_flex_flow(page, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_gap(page, landscape ? 8 : 10, 0);
    lv_obj_set_style_pad_hor(page, 10, 0);
    lv_obj_set_style_pad_ver(page, 8, 0);
    const auto createBlock = [&] {
        lv_obj_t* block = createFlow(page, LV_FLEX_FLOW_COLUMN, lv_pct(100), LV_SIZE_CONTENT, 5);
        if (landscape) lv_obj_set_flex_grow(block, 1);
        return block;
    };

    MonitorPage result;
    result.gauges = createBlock();
    lv_label_set_text(lv_label_create(result.gauges), "PC");
    lv_obj_t* line =
        createPlain(page, landscape ? 1 : lv_pct(100), landscape ? lv_pct(100) : 1);
    lv_obj_set_style_bg_color(line, colors.line, 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
    result.limits = createBlock();
    result.limitsTitle = lv_label_create(result.limits);
    lv_obj_set_width(result.limitsTitle, lv_pct(100));
    return result;
}

Meter Skin::createGauge(lv_obj_t* parent, const char* name) {
    // Il nome e il valore stanno dentro la barra, come nei cursori della scheda Media.
    Meter meter;
    meter.bar = lv_bar_create(parent);
    lv_obj_set_size(meter.bar, lv_pct(100), isLandscape() ? 32 : 20);
    for (const lv_part_t part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
        lv_obj_set_style_radius(meter.bar, 6, part);
    }
    lv_obj_t* label = createLabel(meter.bar, name, fonts.text, lv_color_white());
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 6, 0);
    meter.value = createLabel(meter.bar, "n/d", fonts.text, lv_color_white());
    lv_obj_align(meter.value, LV_ALIGN_RIGHT_MID, -6, 0);
    return meter;
}

Meter Skin::createLimit(lv_obj_t* parent, const char* name) {
    Meter meter = createGauge(parent, name);
    lv_obj_set_height(meter.bar, 20);
    meter.note = lv_label_create(parent);
    lv_obj_set_width(meter.note, lv_pct(100));
    lv_label_set_text(meter.note, "");
    lv_obj_set_style_margin_top(meter.note, -3, 0);
    return meter;
}

void Skin::showMeter(const Meter& meter, int percent, int temperature) {
    std::string text = percent == kNoValue ? "n/d" : std::to_string(percent) + "%";
    if (temperature != kNoValue) text = std::to_string(temperature) + " °C   " + text;
    lv_label_set_text(meter.value, text.c_str());
    lv_bar_set_value(meter.bar, percent == kNoValue ? 0 : percent, LV_ANIM_OFF);
    lv_obj_set_style_bg_color(meter.bar, levelColor(levelOf(percent)), LV_PART_INDICATOR);
}

void Skin::showNote(const Meter& meter, const char* text) {
    lv_label_set_text(meter.note, text);
}

lv_obj_t* Skin::fillMedia(lv_obj_t* page) {
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(page, 10, 0);
    lv_obj_set_style_pad_row(page, 10, 0);
    return page;
}

TrackView Skin::createTrack(lv_obj_t* page) {
    TrackView view;
    if (isLandscape()) return view;
    view.row = createFlow(page, LV_FLEX_FLOW_ROW, lv_pct(100), TrackView::kCover, 8);
    lv_obj_set_flex_align(view.row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_move_to_index(view.row, 0);
    view.cover = lv_image_create(view.row);
    lv_obj_set_size(view.cover, TrackView::kCover, TrackView::kCover);
    lv_obj_t* column = createFlow(view.row, LV_FLEX_FLOW_COLUMN, 0, LV_SIZE_CONTENT, 0);
    lv_obj_set_flex_grow(column, 1);
    view.title = createLabel(column, "", fonts.text, colors.text);
    view.artist = createLabel(column, "", fonts.small, colors.muted);
    for (lv_obj_t* label : {view.title, view.artist}) {
        const lv_font_t* font = lv_obj_get_style_text_font(label, LV_PART_MAIN);
        lv_obj_set_size(label, lv_pct(100), lv_font_get_line_height(font));
        lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    }
    lv_obj_set_hidden(view.row, true);
    return view;
}

void Skin::showTrack(const TrackView& track, lv_obj_t* keys, bool shown) {
    if (!track.row) return;
    lv_obj_set_hidden(track.row, !shown);
    lv_obj_set_style_pad_row(lv_obj_get_parent(track.row), shown ? 6 : 10, 0);
    lv_obj_set_height(keys, shown ? 52 : 60);
}

lv_obj_t* Skin::createMediaKeys(lv_obj_t* page) {
    return createFlow(page, LV_FLEX_FLOW_ROW, lv_pct(100), isLandscape() ? 46 : 60, 6);
}

lv_obj_t* Skin::createMediaKey(lv_obj_t* keys, const char* symbol, bool) {
    lv_obj_t* key = lv_button_create(keys);
    lv_obj_set_flex_grow(key, 1);
    lv_obj_set_height(key, lv_pct(100));
    lv_obj_set_style_pad_hor(key, 0, 0);
    lv_obj_t* icon = lv_label_create(key);
    lv_label_set_text(icon, symbol);
    lv_obj_set_style_text_font(icon, fonts.icon, 0);
    lv_obj_center(icon);
    return icon;
}

lv_obj_t* Skin::createPad(lv_obj_t* page) {
    lv_obj_set_style_pad_all(page, 8, 0);
    lv_obj_t* pad = createPlain(page, lv_pct(100), lv_pct(100));
    lv_obj_set_style_radius(pad, 10, 0);
    lv_obj_set_style_bg_color(pad, colors.surface, 0);
    lv_obj_set_style_bg_opa(pad, LV_OPA_COVER, 0);
    return pad;
}

void Skin::showHints(lv_obj_t* pad, const Hint* hints, size_t count) {
    lv_obj_clean(pad);
    std::string text;
    for (size_t i = 0; i < count; ++i) {
        if (i) text += "\n\n";
        text += hints[i].title;
        if (hints[i].text) text += std::string(": ") + hints[i].text;
    }
    lv_obj_t* label = createLabel(pad, text.c_str(), fonts.text, colors.muted);
    lv_obj_set_width(label, lv_pct(90));
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(label);
}

Slider Skin::createSlider(lv_obj_t* parent, const char* name, const char*, int32_t min,
                          int32_t max, bool media) {
    // Una barra alta e larga quanto la pagina: si regola con il dito in un punto qualsiasi.
    Slider result;
    result.name = name;
    if (!media) {
        parent = createFlow(parent, LV_FLEX_FLOW_COLUMN, lv_pct(100), LV_SIZE_CONTENT, 4);
        result.value = createText(parent, "");
    }
    result.slider = lv_slider_create(parent);
    lv_slider_set_range(result.slider, min, max);
    lv_obj_set_size(result.slider, lv_pct(100), !media ? 30 : isLandscape() ? 38 : 50);
    for (const lv_part_t part : {LV_PART_MAIN, LV_PART_INDICATOR}) {
        lv_obj_set_style_radius(result.slider, 8, part);
    }
    lv_obj_set_style_bg_opa(result.slider, LV_OPA_TRANSP, LV_PART_KNOB);
    if (media) {
        result.value = createLabel(result.slider, "", fonts.text, lv_color_white());
        lv_obj_align(result.value, LV_ALIGN_LEFT_MID, 12, 0);
    }
    return result;
}

void Skin::showSlider(const Slider& slider, int value) {
    lv_obj_set_disabled(slider.slider, value == kNoValue);
    if (value == kNoValue) {
        lv_label_set_text_fmt(slider.value, "%s: n/d", slider.name);
        return;
    }
    lv_label_set_text_fmt(slider.value, "%s: %d%%", slider.name, value);
    lv_slider_set_value(slider.slider, value, LV_ANIM_OFF);
}

void Skin::styleColorSlider(lv_obj_t* slider) {
    // Il cursore è un anello che resta dentro la barra anche agli estremi.
    constexpr int32_t kHeight = 36;
    lv_obj_set_height(slider, kHeight);
    lv_obj_set_style_radius(slider, kHeight / 2, 0);
    lv_obj_set_style_border_width(slider, 1, 0);
    lv_obj_set_style_border_color(slider, lv_palette_main(LV_PALETTE_GREY), 0);
    lv_obj_set_style_pad_hor(slider, kHeight / 2, 0);
    lv_obj_set_style_bg_opa(slider, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, -2, LV_PART_KNOB);
    lv_obj_set_style_border_width(slider, 4, LV_PART_KNOB);
    lv_obj_set_style_border_color(slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_border_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_outline_width(slider, 1, LV_PART_KNOB);
    lv_obj_set_style_outline_color(slider, lv_color_black(), LV_PART_KNOB);
    lv_obj_set_style_outline_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
}

void Skin::styleSwatch(lv_obj_t* swatch) {
    lv_obj_set_style_radius(swatch, metrics.radius, 0);
    lv_obj_set_style_border_width(swatch, 1, 0);
    lv_obj_set_style_border_color(swatch, colors.line, 0);
}

void Skin::styleOverlay(lv_obj_t* label) {
    lv_obj_set_style_bg_color(label, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(label, LV_OPA_80, 0);
}

void Skin::styleAlert(lv_obj_t* label) {
    lv_obj_set_style_bg_color(label, lv_palette_darken(LV_PALETTE_RED, 3), 0);
    lv_obj_set_style_bg_opa(label, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(label, 6, 0);
}

lv_obj_t* Skin::createHeaderNote(lv_obj_t* screen, const lv_font_t* font, int32_t width) {
    lv_obj_t* header = lv_obj_get_child(screen, 0);
    lv_obj_t* title = lv_obj_get_child(header, -1);
    const int32_t margin = LV_MAX(metrics.padding, 10);
    lv_obj_update_layout(header);
    lv_area_t used, all;
    lv_obj_get_coords(title, &used);
    lv_obj_get_coords(header, &all);
    // Il titolo può occupare tutta la riga: conta solo il testo.
    const int32_t text = textWidth(lv_label_get_text(title),
                                   lv_obj_get_style_text_font(title, LV_PART_MAIN));
    width = LV_MIN(width, all.x2 - margin - (used.x1 + text + 10));
    lv_obj_t* note =
        createLabel(header, "", font, lv_obj_get_style_text_color(title, LV_PART_MAIN));
    lv_obj_set_size(note, width, lv_font_get_line_height(font));
    lv_label_set_long_mode(note, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(note, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(note, LV_ALIGN_RIGHT_MID, -margin, 0);
    return note;
}

void Skin::addCornerSymbol(lv_obj_t* button, const char* symbol) const {
    lv_obj_t* label = lv_label_create(button);
    lv_label_set_text(label, symbol);
    lv_obj_set_style_text_font(label, &ui_font_14, 0);
    lv_obj_set_style_text_opa(label, LV_OPA_70, 0);
    lv_obj_set_ignore_layout(label, true);
    lv_obj_align(label, LV_ALIGN_BOTTOM_RIGHT, lv_obj_get_style_pad_right(button, LV_PART_MAIN) - 3,
                 2 + lv_obj_get_style_pad_bottom(button, LV_PART_MAIN));
}

lv_obj_t* Skin::createBanner(lv_obj_t* parent, const char* symbol, const char* title,
                             const char* text, bool urgent) {
    const lv_color_t ink = lv_color_hex(0x10151A);
    lv_obj_t* banner = createFlow(parent, LV_FLEX_FLOW_ROW, lv_pct(100), 56, 10);
    lv_obj_set_flex_align(banner, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(banner, 10, 0);
    lv_obj_set_style_bg_color(banner, lv_color_hex(urgent ? 0xFF9F2E : 0x5FD08A), 0);
    lv_obj_set_style_bg_opa(banner, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(banner, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(banner, 2, 0);
    lv_obj_set_style_border_color(banner, ink, 0);
    createLabel(banner, symbol, fonts.icon, ink);
    lv_obj_t* column = createFlow(banner, LV_FLEX_FLOW_COLUMN, 0, LV_SIZE_CONTENT, 0);
    lv_obj_set_flex_grow(column, 1);
    lv_obj_set_clickable(column, false);
    lv_obj_t* lines[] = {createLabel(column, title, fonts.text, ink),
                         createLabel(column, text, fonts.small, ink)};
    for (lv_obj_t* line : lines) {
        lv_obj_set_size(line, lv_pct(100),
                        lv_font_get_line_height(lv_obj_get_style_text_font(line, LV_PART_MAIN)));
        lv_label_set_long_mode(line, LV_LABEL_LONG_MODE_DOTS);
    }
    return banner;
}

lv_obj_t* Skin::createFacts(lv_obj_t* parent) {
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(parent, 4, 0);
    return parent;
}

lv_obj_t* Skin::createFact(lv_obj_t* parent, const char* name, size_t) {
    return createText(parent, name);
}

void Skin::showFact(lv_obj_t* fact, const char* name, const char* value) {
    lv_label_set_text_fmt(fact, "%s: %s", name, value);
}

SoundView Skin::createSoundView(lv_obj_t* parent) {
    constexpr int32_t kHeadWidth = 104;  // In orizzontale.
    constexpr int32_t kHeadHeight = 78;  // In verticale.
    constexpr int32_t kSummaryHeight = 20;
    lv_obj_set_style_pad_all(parent, 8, 0);
    lv_obj_update_layout(parent);
    const bool landscape = isLandscape();
    const int32_t width = lv_obj_get_content_width(parent);
    const int32_t height = lv_obj_get_content_height(parent);

    SoundView view;
    lv_obj_t* head = createPlain(parent, landscape ? kHeadWidth : width,
                                 landscape ? height : kHeadHeight);
    view.level = createLabel(head, "--", fonts.huge, colors.text);
    view.unit = createLabel(head, "dB", fonts.title, colors.text);
    view.description = createLabel(head, "Ascolto...", fonts.text, colors.text);
    view.low = createLabel(landscape ? head : parent, "", fonts.text, colors.text);
    if (landscape) {
        lv_obj_align(view.level, LV_ALIGN_TOP_MID, 0, 6);
        lv_obj_align(view.unit, LV_ALIGN_TOP_MID, 0, 58);
        lv_obj_align(view.description, LV_ALIGN_TOP_MID, 0, 86);
        lv_obj_align(view.low, LV_ALIGN_BOTTOM_LEFT, 6, 0);
        view.plot = createPlain(parent, width - kHeadWidth, height);
        lv_obj_align(view.plot, LV_ALIGN_RIGHT_MID, 0, 0);
    } else {
        lv_obj_align(view.level, LV_ALIGN_TOP_MID, -14, 0);
        lv_obj_align(view.description, LV_ALIGN_BOTTOM_MID, 0, -4);
        lv_obj_align(view.low, LV_ALIGN_BOTTOM_MID, 0, 0);
        view.plot = createPlain(parent, width, height - kHeadHeight - kSummaryHeight - 4);
        lv_obj_align(view.plot, LV_ALIGN_TOP_MID, 0, kHeadHeight);
    }
    return view;
}

void Skin::showSoundRange(const SoundView& view, int low, int high) {
    lv_label_set_text_fmt(view.low, isLandscape() ? "Min %d\nMax %d" : "Min %d     Max %d", low,
                          high);
}

void Skin::showSound(const SoundView& view, int decibels, const char* description) {
    const lv_palette_t color = decibels < 55   ? LV_PALETTE_GREEN
                               : decibels < 70 ? LV_PALETTE_LIGHT_GREEN
                               : decibels < 85 ? LV_PALETTE_AMBER
                                               : LV_PALETTE_RED;
    lv_label_set_text_fmt(view.level, "%d", decibels);
    lv_obj_set_style_text_color(view.level, lv_palette_main(color), 0);
    lv_label_set_text(view.description, description);
    if (!isLandscape()) lv_obj_align_to(view.unit, view.level, LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -6);
}

void Skin::styleCaption(lv_obj_t* label) {
    lv_obj_set_style_bg_color(label, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(label, LV_OPA_60, 0);
}
}  // namespace ui
