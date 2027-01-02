#include <string>

#include "Draw.h"
#include "Skin.h"
#include "UiLayout.h"

namespace ui {
namespace {
FlatSkin* skinOfEvent(lv_event_t* event) {
    return static_cast<FlatSkin*>(lv_event_get_user_data(event));
}
}  // namespace

// --- Tema --------------------------------------------------------------------------------

void FlatSkin::activate() {
    if (!ready_) {
        ready_ = true;
        for (lv_style_t* style : {&screen_, &scrollbar_, &normal_, &pressed_, &checked_,
                                  &disabled_}) {
            lv_style_init(style);
        }
        lv_style_set_bg_color(&screen_, colors.background);
        lv_style_set_bg_opa(&screen_, LV_OPA_COVER);
        lv_style_set_text_color(&screen_, colors.text);
        lv_style_set_text_font(&screen_, fonts.text);
        lv_style_set_width(&scrollbar_, 3);
        lv_style_set_pad_right(&scrollbar_, 2);
        lv_style_set_pad_ver(&scrollbar_, 2);
        lv_style_set_bg_color(&scrollbar_, colors.muted);
        lv_style_set_bg_opa(&scrollbar_, LV_OPA_70);
        lv_style_set_radius(&scrollbar_, metrics.radius ? 2 : 0);
        for (lv_style_t* style : {&normal_, &pressed_, &checked_, &disabled_}) {
            lv_style_set_bg_opa(style, LV_OPA_COVER);
        }
        lv_style_set_radius(&normal_, metrics.radius);
        styleButtons(normal_, pressed_, checked_, disabled_);
    }
    static lv_theme_t* theme = lv_theme_create();
    lv_theme_set_apply_cb(theme, applyTheme);
    lv_display_set_theme(lv_display_get_default(), theme);
}

void FlatSkin::applyTheme(lv_theme_t*, lv_obj_t* obj) {
    auto& self = static_cast<FlatSkin&>(skin());
    if (lv_obj_check_type(obj, &lv_obj_class)) {
        lv_obj_add_style(obj, &self.scrollbar_, LV_PART_SCROLLBAR);
    }
    if (!lv_obj_get_parent(obj)) {
        lv_obj_add_style(obj, &self.screen_, 0);
    } else if (lv_obj_check_type(obj, &lv_button_class)) {
        lv_obj_add_style(obj, &self.normal_, 0);
        lv_obj_add_style(obj, &self.pressed_, LV_STATE_PRESSED);
        lv_obj_add_style(obj, &self.checked_, LV_STATE_CHECKED);
        lv_obj_add_style(obj, &self.disabled_, LV_STATE_DISABLED);
        self.decorateButton(obj);
    }
}

// --- Struttura ---------------------------------------------------------------------------

lv_obj_t* FlatSkin::createLabel(lv_obj_t* parent, const char* text, const lv_font_t* font) const {
    return ui::createLabel(parent, text, font, colors.text);
}

lv_obj_t* FlatSkin::createHeader(lv_obj_t* screen, const char* title, bool back) {
    lv_obj_t* header = createPlain(screen, lv_pct(100), metrics.header);
    lv_obj_set_scrollable(header, false);
    lv_obj_set_style_bg_color(header, headerColor(), 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_COVER, 0);
    lv_obj_t* button = nullptr;
    if (back) {
        button = lv_button_create(header);
        lv_obj_remove_style_all(button);
        lv_obj_set_size(button, 48, lv_pct(100));
        lv_obj_set_style_opa(button, LV_OPA_60, LV_STATE_PRESSED);
        lv_obj_t* icon = ui::createLabel(button, LV_SYMBOL_LEFT, fonts.icon, backColor());
        lv_obj_align(icon, LV_ALIGN_LEFT_MID, 9, 0);
    }
    lv_obj_t* label = ui::createLabel(header, title, fonts.title, headerTextColor());
    lv_obj_align(label, LV_ALIGN_LEFT_MID, back ? 42 : LV_MAX(metrics.padding, 10), 0);
    return button;
}

void FlatSkin::addLine(lv_obj_t* parent, bool vertical) const {
    lv_obj_t* line = createPlain(parent, vertical ? 1 : lv_pct(100), vertical ? lv_pct(100) : 1);
    lv_obj_set_style_bg_color(line, colors.line, 0);
    lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
}

lv_obj_t* FlatSkin::createSection(lv_obj_t* parent, const char* title, bool,
                                  lv_obj_t** titleLabel) {
    lv_obj_t* section =
        createFlow(parent, LV_FLEX_FLOW_COLUMN, lv_pct(100), LV_SIZE_CONTENT, 3);
    lv_obj_t* label = ui::createLabel(section, title, fonts.small, sectionColor());
    lv_obj_set_size(label, lv_pct(100), lv_font_get_line_height(fonts.small));
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
    if (titleLabel) *titleLabel = label;
    lv_obj_t* body = createPlain(section, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_scrollable(body, false);
    return body;
}

lv_obj_t* FlatSkin::createText(lv_obj_t* parent, const char* text) {
    lv_obj_t* label = ui::createLabel(parent, text, fonts.text, colors.muted);
    lv_obj_set_width(label, lv_pct(100));
    if (metrics.padding == 0) lv_obj_set_style_pad_all(label, 8, 0);
    return label;
}

lv_obj_t* FlatSkin::createNotice(lv_obj_t* parent, const char* symbol, const char* title,
                                 const char* text) {
    lv_obj_t* notice =
        createFlow(parent, LV_FLEX_FLOW_COLUMN, lv_pct(100), lv_pct(100), isLandscape() ? 6 : 12);
    lv_obj_set_flex_align(notice, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_t* icon = createPlain(notice, 68, 68);
    lv_obj_set_scrollable(icon, false);
    lv_obj_center(createLabel(icon, symbol, fonts.largeIcon));
    createLabel(notice, title, fonts.title);
    lv_obj_t* label = ui::createLabel(notice, text, fonts.text, colors.muted);
    lv_obj_set_width(label, isLandscape() ? 280 : 200);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    return notice;
}

// --- Pulsanti ----------------------------------------------------------------------------

lv_obj_t* FlatSkin::createTool(lv_obj_t* parent, const char* text) {
    return createButton(parent, text);
}

lv_obj_t* FlatSkin::createAppButton(lv_obj_t* parent, const char* text, size_t) {
    return createButton(parent, text);
}

lv_obj_t* FlatSkin::createOption(lv_obj_t* parent, const char* symbol, const char* text) const {
    lv_obj_t* option = lv_button_create(parent);
    lv_obj_set_flex_flow(option, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(option, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(option, 7, 0);
    lv_obj_set_style_pad_gap(option, 6, 0);
    if (symbol) {
        lv_obj_t* icon = lv_label_create(option);
        lv_label_set_text(icon, symbol);
        lv_obj_set_style_text_font(icon, fonts.icon, 0);
    }
    lv_obj_t* label = lv_label_create(option);
    lv_label_set_text(label, text);
    lv_obj_set_flex_grow(label, 1);
    return option;
}

lv_obj_t* FlatSkin::createChoice(lv_obj_t* parent, const char* text, size_t, bool) {
    lv_obj_t* choice = lv_button_create(parent);
    lv_obj_set_size(choice, lv_pct(100), isLandscape() ? 42 : 54);
    lv_obj_t* label = lv_label_create(choice);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, fonts.title, 0);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 12, 0);
    lv_obj_t* arrow = lv_label_create(choice);
    lv_label_set_text(arrow, LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_font(arrow, fonts.icon, 0);
    lv_obj_align(arrow, LV_ALIGN_RIGHT_MID, -10, 0);
    return choice;
}

// --- PC Deck -----------------------------------------------------------------------------

void FlatSkin::finishTabs(lv_obj_t* tabs) {
    const bool side = tabsSide() != LV_DIR_BOTTOM;
    lv_obj_t* bar = lv_tabview_get_tab_bar(tabs);
    lv_obj_update_layout(bar);
    styleTabBar(bar);
    const uint32_t count = lv_obj_get_child_count(bar);
    for (uint32_t i = 0; i < count; ++i) {
        lv_obj_t* tab = lv_obj_get_child(bar, static_cast<int32_t>(i));
        lv_obj_t* label = lv_obj_get_child(tab, 0);
        const int32_t width = lv_obj_get_width(label);
        lv_obj_remove_style_all(tab);
        lv_obj_set_size(tab, lv_pct(100), lv_pct(100));
        lv_obj_set_flex_grow(tab, side ? 1 : static_cast<uint8_t>(width + 12));
        lv_obj_add_event_cb(tab, onDrawTab, LV_EVENT_DRAW_MAIN, this);
        lv_obj_set_style_text_color(tab, tabTextColor(false), 0);
        lv_obj_set_style_text_color(tab, tabTextColor(true), LV_STATE_CHECKED);
        placeTabLabel(label);
    }
}

void FlatSkin::onDrawTab(lv_event_t* event) {
    lv_obj_t* tab = lv_event_get_current_target_obj(event);
    const int32_t index = lv_obj_get_index(tab);
    const auto count = static_cast<int32_t>(lv_obj_get_child_count(lv_obj_get_parent(tab)));
    skinOfEvent(event)->drawTab(lv_event_get_layer(event), areaOf(tab),
                                lv_obj_has_state(tab, LV_STATE_CHECKED), index == 0,
                                index == count - 1);
}

MonitorPage FlatSkin::fillMonitor(lv_obj_t* page) {
    const bool landscape = isLandscape();
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(page, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_hor(page, metrics.padding, 0);
    lv_obj_set_style_pad_ver(page, landscape ? 5 : 7, 0);
    lv_obj_set_style_pad_row(page, 0, 0);
    lv_obj_set_scrollable(page, false);
    MonitorPage result;
    result.gauges = createSection(page, "PC", true);
    lv_obj_set_flex_grow(result.gauges, 0);
    addLine(page);
    result.limits = createSection(page, "", true, &result.limitsTitle);
    lv_obj_set_flex_grow(result.limits, 0);
    lv_obj_set_flex_flow(result.limits, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_gap(result.limits, landscape ? 12 : 4, 0);
    return result;
}

lv_obj_t* FlatSkin::createBar(lv_obj_t* parent, int32_t width, int32_t height) {
    lv_obj_t* bar = lv_bar_create(parent);
    lv_obj_set_size(bar, width, height);
    lv_obj_add_event_cb(bar, onDrawBar, LV_EVENT_DRAW_MAIN, this);
    return bar;
}

void FlatSkin::onDrawBar(lv_event_t* event) {
    lv_obj_t* bar = lv_event_get_current_target_obj(event);
    skinOfEvent(event)->drawBar(lv_event_get_layer(event), areaOf(bar), lv_bar_get_value(bar));
}

lv_obj_t* FlatSkin::createValueRow(lv_obj_t* parent, const char* name, const lv_font_t* nameFont,
                                   const lv_font_t* valueFont, const char* symbol) const {
    lv_obj_t* row = createFlow(parent, LV_FLEX_FLOW_ROW, lv_pct(100), LV_SIZE_CONTENT, 6);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (symbol) ui::createLabel(row, symbol, fonts.icon, accent());
    lv_obj_t* label = createLabel(row, name, nameFont);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_flex_grow(label, 1);
    return createLabel(row, "n/d", valueFont);
}

Meter FlatSkin::createLimit(lv_obj_t* parent, const char* name) {
    const bool landscape = isLandscape();
    lv_obj_t* column = createFlow(parent, LV_FLEX_FLOW_COLUMN, lv_pct(100), LV_SIZE_CONTENT, 2);
    if (landscape) lv_obj_set_flex_grow(column, 1);
    Meter meter;
    meter.value = createValueRow(column, name, fonts.text, fonts.value);
    meter.bar = createBar(column, lv_pct(100), 8);
    meter.note = ui::createLabel(column, "", fonts.small, colors.muted);
    return meter;
}

void FlatSkin::showMeter(const Meter& meter, int percent, int temperature) {
    if (percent == kNoValue) {
        lv_label_set_text(meter.value, "n/d");
    } else {
        lv_label_set_text_fmt(meter.value, "%d%%", percent);
    }
    if (meter.temperature) {
        if (temperature == kNoValue) {
            lv_label_set_text(meter.temperature, " ");
        } else {
            lv_label_set_text_fmt(meter.temperature, "%d °C", temperature);
        }
    }
    lv_bar_set_value(meter.bar, percent == kNoValue ? 0 : percent, LV_ANIM_OFF);
}

void FlatSkin::showNote(const Meter& meter, const char* text) {
    std::string note = text;
    // Affiancati, i due limiti sono stretti: il tempo che manca va a capo.
    const size_t comma = note.find(", ");
    if (isLandscape() && comma != std::string::npos) note.replace(comma, 2, "\n");
    lv_label_set_text(meter.note, note.c_str());
}

lv_obj_t* FlatSkin::fillMedia(lv_obj_t* page) {
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(page, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_hor(page, metrics.padding, 0);
    lv_obj_set_style_pad_ver(page, LV_MIN(metrics.padding, isLandscape() ? 6 : 10), 0);
    lv_obj_set_style_pad_row(page, metrics.gap, 0);
    return page;
}

TrackView FlatSkin::createTrack(lv_obj_t* page) {
    TrackView view = Skin::createTrack(page);
    // Con i riquadri a tutta larghezza il testo non tocca comunque il bordo.
    if (view.row && metrics.padding == 0) lv_obj_set_style_pad_right(view.row, 8, 0);
    return view;
}

void FlatSkin::showTrack(const TrackView& track, lv_obj_t*, bool shown) {
    if (!track.row) return;
    lv_obj_set_hidden(track.row, !shown);
    lv_obj_t* page = lv_obj_get_parent(track.row);
    lv_obj_set_style_pad_row(page, shown ? LV_MIN(metrics.gap, 3) : metrics.gap, 0);
    lv_obj_set_style_pad_ver(page, LV_MIN(metrics.padding, shown ? 5 : 10), 0);
}

lv_obj_t* FlatSkin::createMediaKeys(lv_obj_t* page) {
    return createFlow(page, LV_FLEX_FLOW_ROW, lv_pct(100), 48, metrics.gap);
}

lv_obj_t* FlatSkin::createMediaKey(lv_obj_t* keys, const char* symbol, bool) {
    lv_obj_t* key = lv_button_create(keys);
    lv_obj_set_flex_grow(key, 1);
    lv_obj_set_height(key, lv_pct(100));
    lv_obj_t* icon = lv_label_create(key);
    lv_label_set_text(icon, symbol);
    lv_obj_set_style_text_font(icon, fonts.icon, 0);
    lv_obj_center(icon);
    return icon;
}

lv_obj_t* FlatSkin::createPad(lv_obj_t* page) {
    lv_obj_set_style_pad_all(page, 8, 0);
    lv_obj_t* pad = createPlain(page, lv_pct(100), lv_pct(100));
    lv_obj_set_style_radius(pad, metrics.radius ? 10 : 0, 0);
    lv_obj_set_style_bg_color(pad, colors.surface, 0);
    lv_obj_set_style_bg_opa(pad, LV_OPA_COVER, 0);
    return pad;
}

void FlatSkin::showHints(lv_obj_t* pad, const Hint* hints, size_t count) {
    lv_obj_clean(pad);
    lv_obj_set_flex_flow(pad, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(pad, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(pad, 1, 0);
    for (size_t i = 0; i < count; ++i) {
        lv_obj_t* title = createLabel(pad, hints[i].title, fonts.text);
        if (i) lv_obj_set_style_margin_top(title, isLandscape() ? 3 : 9, 0);
        lv_obj_t* text = title;
        if (hints[i].text) {
            text = ui::createLabel(pad, hints[i].text, fonts.small, colors.muted);
        }
        for (lv_obj_t* label : {title, text}) {
            lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
            // Va a capo solo ciò che non sta su una riga.
            lv_obj_update_layout(label);
            const int32_t width = lv_obj_get_content_width(pad) - 12;
            if (lv_obj_get_width(label) > width) lv_obj_set_width(label, width);
        }
    }
}

// --- Cursori -----------------------------------------------------------------------------

lv_obj_t* FlatSkin::createSliderObject(lv_obj_t* parent, int32_t min, int32_t max) {
    lv_obj_t* slider = lv_slider_create(parent);
    lv_slider_set_range(slider, min, max);
    lv_obj_add_event_cb(slider, onDrawSlider, LV_EVENT_DRAW_MAIN, this);
    // La maniglia resta sotto il dito anche agli estremi.
    lv_obj_set_style_pad_hor(slider, sliderInset(), 0);
    return slider;
}

void FlatSkin::onDrawSlider(lv_event_t* event) {
    lv_obj_t* slider = lv_event_get_current_target_obj(event);
    const lv_area_t area = areaOf(slider);
    const int32_t min = lv_slider_get_min_value(slider);
    const int32_t range = LV_MAX(lv_slider_get_max_value(slider) - min, 1);
    const int32_t value = lv_slider_get_value(slider) - min;
    const bool vertical = lv_area_get_height(&area) > lv_area_get_width(&area);
    int32_t at;
    if (vertical) {
        const int32_t inset = lv_obj_get_style_pad_top(slider, LV_PART_MAIN);
        at = area.y2 - inset - (lv_area_get_height(&area) - 2 * inset) * value / range;
    } else {
        const int32_t inset = lv_obj_get_style_pad_left(slider, LV_PART_MAIN);
        at = area.x1 + inset + (lv_area_get_width(&area) - 2 * inset) * value / range;
    }
    skinOfEvent(event)->drawSlider(lv_event_get_layer(event), slider, area, at);
}

Slider FlatSkin::createSlider(lv_obj_t* parent, const char* name, const char* symbol, int32_t min,
                              int32_t max, bool media) {
    lv_obj_t* column = createFlow(parent, LV_FLEX_FLOW_COLUMN, lv_pct(100), LV_SIZE_CONTENT, 2);
    Slider result;
    result.name = name;
    const bool symbolFits = sliderSymbols_ && (media || !isLandscape());
    result.value =
        createValueRow(column, name, fonts.text, fonts.title, symbolFits ? symbol : nullptr);
    result.slider = createSliderObject(column, min, max);
    lv_obj_set_size(result.slider, lv_pct(100), 36);
    return result;
}

void FlatSkin::showSlider(const Slider& slider, int value) {
    lv_obj_set_disabled(slider.slider, value == kNoValue);
    if (value == kNoValue) {
        lv_label_set_text(slider.value, "n/d");
        return;
    }
    lv_label_set_text_fmt(slider.value, "%d%%", value);
    lv_slider_set_value(slider.slider, value, LV_ANIM_OFF);
}

void FlatSkin::styleColorSlider(lv_obj_t* slider) {
    const KnobLook look = knobLook();
    const int32_t overflow = (look.height - look.track) / 2;
    lv_obj_set_height(slider, look.track);
    lv_obj_set_style_margin_ver(slider, overflow, 0);
    lv_obj_set_ext_click_area(slider, LV_MAX(overflow, 4));
    lv_obj_set_style_radius(slider, metrics.radius ? look.radius : 0, 0);
    lv_obj_set_style_pad_hor(slider, look.width / 2, 0);
    if (look.outline) {
        lv_obj_set_style_border_width(slider, look.outline, 0);
        lv_obj_set_style_border_color(slider, look.outlineColor, 0);
    }
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_radius(slider, look.radius, LV_PART_KNOB);
    lv_obj_set_style_pad_hor(slider, (look.width - look.track) / 2 - look.outline, LV_PART_KNOB);
    lv_obj_set_style_pad_ver(slider, overflow - look.outline, LV_PART_KNOB);
    lv_obj_set_style_border_width(slider, look.border, LV_PART_KNOB);
    lv_obj_set_style_border_color(slider, look.borderColor, LV_PART_KNOB);
    lv_obj_set_style_outline_width(slider, look.outline, LV_PART_KNOB);
    lv_obj_set_style_outline_color(slider, look.outlineColor, LV_PART_KNOB);
}

// --- Altro -------------------------------------------------------------------------------

void FlatSkin::styleSwatch(lv_obj_t* swatch) {
    const KnobLook look = knobLook();
    Skin::styleSwatch(swatch);
    if (!look.outline) return;
    lv_obj_set_style_border_width(swatch, look.outline, 0);
    lv_obj_set_style_border_color(swatch, look.outlineColor, 0);
}

void FlatSkin::styleOverlay(lv_obj_t* label) {
    lv_obj_set_style_bg_color(label, colors.background, 0);
    lv_obj_set_style_bg_opa(label, LV_OPA_90, 0);
}

void FlatSkin::styleAlert(lv_obj_t* label) {
    lv_obj_set_style_bg_color(label, levelColor(Level::High), 0);
    lv_obj_set_style_bg_opa(label, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(label, colors.background, 0);
    lv_obj_set_style_radius(label, metrics.radius, 0);
}

lv_obj_t* FlatSkin::createFacts(lv_obj_t* parent) {
    lv_obj_set_style_pad_ver(parent, metrics.padding / 3, 0);
    lv_obj_set_style_pad_row(parent, 0, 0);
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    return parent;
}

lv_obj_t* FlatSkin::createFact(lv_obj_t* parent, const char* name, size_t) {
    lv_obj_t* value = createValueRow(parent, name, fonts.text, fonts.text);
    lv_obj_t* row = lv_obj_get_parent(value);
    lv_obj_set_style_min_height(row, 22, 0);
    lv_obj_set_flex_grow(row, 1);
    lv_obj_set_style_text_color(lv_obj_get_child(row, 0), colors.muted, 0);
    lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(row, 1, 0);
    lv_obj_set_style_border_color(row, colors.line, 0);
    return value;
}

void FlatSkin::showFact(lv_obj_t* fact, const char*, const char* value) {
    lv_label_set_text(fact, value);
}

SoundView FlatSkin::createSoundView(lv_obj_t* parent) {
    const bool landscape = isLandscape();
    lv_obj_set_style_pad_all(parent, 8, 0);
    lv_obj_set_flex_flow(parent, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_gap(parent, landscape ? 10 : 6, 0);
    SoundView view;
    lv_obj_t* head = landscape ? createPlain(parent, 104, lv_pct(100))
                               : createPlain(parent, lv_pct(100), 60);
    lv_obj_set_scrollable(head, false);
    view.level = createLabel(head, "--", fonts.huge);
    lv_obj_align(view.level, LV_ALIGN_TOP_LEFT, 4, 0);
    view.unit = createLabel(head, "dB", fonts.title);
    view.description = ui::createLabel(head, "Ascolto...", fonts.text, colors.background);
    lv_obj_set_style_pad_hor(view.description, 9, 0);
    lv_obj_set_style_pad_ver(view.description, 2, 0);
    lv_obj_set_style_radius(view.description, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(view.description, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(view.description, levelColor(Level::Normal), 0);
    if (landscape) {
        lv_obj_align(view.description, LV_ALIGN_TOP_LEFT, 0, 66);
    } else {
        lv_obj_align(view.description, LV_ALIGN_RIGHT_MID, 0, 0);
    }
    if (landscape) {
        view.low = createLabel(head, "", fonts.small);
        lv_obj_align(view.low, LV_ALIGN_BOTTOM_MID, 0, 0);
        view.plot = createPlain(parent, 0, lv_pct(100));
        lv_obj_set_flex_grow(view.plot, 1);
    } else {
        view.plot = createPlain(parent, lv_pct(100), 0);
        lv_obj_set_flex_grow(view.plot, 1);
        view.low = createLabel(parent, "", fonts.text);
        lv_obj_set_width(view.low, lv_pct(100));
        lv_obj_set_style_text_align(view.low, LV_TEXT_ALIGN_CENTER, 0);
    }
    placeUnit(view);
    return view;
}

void FlatSkin::placeUnit(const SoundView& view) const {
    const auto baseline = [](const lv_font_t* font) { return font->line_height - font->base_line; };
    lv_obj_align_to(view.unit, view.level, LV_ALIGN_OUT_RIGHT_TOP, 5,
                    baseline(fonts.huge) - baseline(fonts.title));
}

void FlatSkin::showSoundRange(const SoundView& view, int low, int high) {
    lv_label_set_text_fmt(view.low, "Min %d   Max %d", low, high);
}

void FlatSkin::showSound(const SoundView& view, int decibels, const char* description) {
    lv_label_set_text_fmt(view.level, "%d", decibels);
    lv_label_set_text(view.description, description);
    lv_obj_set_style_bg_color(view.description, levelColor(soundLevel(decibels)), 0);
    placeUnit(view);
}

void FlatSkin::styleCaption(lv_obj_t* label) {
    lv_obj_set_style_text_color(label, colors.text, 0);
    lv_obj_set_style_bg_color(label, colors.surface, 0);
    lv_obj_set_style_bg_opa(label, LV_OPA_COVER, 0);
}
}  // namespace ui
