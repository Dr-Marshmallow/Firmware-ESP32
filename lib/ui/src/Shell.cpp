#include "Shell.h"

#include <utility>

#include "UiFonts.h"
#include "UiLayout.h"

namespace {
constexpr int32_t kHeaderHeight = 40;
using ui::kPadding;
// In verticale tre righe riempiono lo schermo senza scorrere; in orizzontale due.
/// Le icone riempiono lo schermo entro questi limiti; se sono troppe, si scorre.
constexpr int32_t kMinTileHeight = 54;
constexpr int32_t kMaxTileHeight = 80;

/// Contenitore trasparente, senza bordi né margini.
lv_obj_t* createPlainContainer(lv_obj_t* parent) {
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_width(obj, lv_pct(100));
    return obj;
}

lv_obj_t* createScreen() {
    lv_obj_t* screen = lv_obj_create(nullptr);
    lv_obj_set_flex_flow(screen, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(screen, 0, 0);
    lv_obj_set_scrollable(screen, false);
    return screen;
}

lv_obj_t* createHeader(lv_obj_t* screen) {
    lv_obj_t* header = createPlainContainer(screen);
    lv_obj_set_height(header, kHeaderHeight);
    lv_obj_set_scrollable(header, false);
    return header;
}

lv_obj_t* createTitle(lv_obj_t* header, const char* text) {
    lv_obj_t* title = lv_label_create(header);
    lv_label_set_text(title, text);
    lv_obj_set_style_text_font(title, &ui_font_20, 0);
    return title;
}

/// Pulsante trasparente della barra superiore, con una sola icona.
lv_obj_t* createHeaderButton(lv_obj_t* header, const char* symbol) {
    lv_obj_t* button = lv_button_create(header);
    lv_obj_set_size(button, 48, kHeaderHeight - 4);
    lv_obj_set_style_bg_opa(button, LV_OPA_TRANSP, 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_t* icon = lv_label_create(button);
    lv_label_set_text(icon, symbol);
    lv_obj_set_style_text_font(icon, &ui_font_20, 0);
    lv_obj_set_style_text_color(icon, lv_color_white(), 0);
    lv_obj_center(icon);
    return button;
}
}  // namespace

void Shell::begin(const AppDescriptor* apps, size_t count, LaunchHandler onLaunch,
                  BackHandler onBack, ResizeHandler onResize) {
    onLaunch_ = std::move(onLaunch);
    onBack_ = std::move(onBack);
    onResize_ = std::move(onResize);

    lv_display_t* display = lv_display_get_default();
    lv_theme_t* theme =
        lv_theme_default_init(display, lv_palette_main(LV_PALETTE_BLUE),
                              lv_palette_main(LV_PALETTE_TEAL), true, &ui_font_14);
    lv_display_set_theme(display, theme);
    lv_display_add_event_cb(display, onResolutionChanged, LV_EVENT_RESOLUTION_CHANGED, this);

    home_ = createScreen();
    lv_obj_t* header = createHeader(home_);
    lv_obj_t* title = createTitle(header, "Applicazioni");
    lv_obj_align(title, LV_ALIGN_LEFT_MID, kPadding, 0);

    grid_ = createPlainContainer(home_);
    lv_obj_set_flex_grow(grid_, 1);
    lv_obj_set_flex_flow(grid_, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_scroll_dir(grid_, LV_DIR_VER);

    for (size_t i = 0; i < count; ++i) addTile(apps[i], i);
    fitTiles();
    lv_screen_load(home_);
}

void Shell::fitTiles() {
    lv_obj_set_style_pad_all(grid_, ui::gridGap(), 0);
    lv_obj_set_style_pad_gap(grid_, ui::gridGap(), 0);
    const auto count = static_cast<int32_t>(lv_obj_get_child_count(grid_));
    const int32_t rows = (count + ui::gridColumns() - 1) / ui::gridColumns();
    const int32_t height =
        lv_display_get_vertical_resolution(lv_display_get_default()) - kHeaderHeight;
    const int32_t tile = (height - (rows + 1) * ui::gridGap()) / LV_MAX(rows, 1);
    for (int32_t i = 0; i < count; ++i) {
        lv_obj_set_size(lv_obj_get_child(grid_, i), ui::gridItemWidth(),
                        LV_CLAMP(kMinTileHeight, tile, kMaxTileHeight));
    }
}

void Shell::addTile(const AppDescriptor& app, size_t index) {
    lv_obj_t* tile = lv_button_create(grid_);
    lv_obj_set_style_pad_ver(tile, 4, 0);
    lv_obj_set_style_pad_hor(tile, 0, 0);
    lv_obj_set_style_bg_color(tile, lv_palette_darken(LV_PALETTE_BLUE_GREY, 3), 0);
    lv_obj_set_user_data(tile, reinterpret_cast<void*>(index));
    lv_obj_add_event_cb(tile, onTileClicked, LV_EVENT_CLICKED, this);

    lv_obj_t* icon = lv_label_create(tile);
    lv_label_set_text(icon, app.icon);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_28, 0);
    lv_obj_align(icon, LV_ALIGN_TOP_MID, 0, 0);

    lv_obj_t* name = lv_label_create(tile);
    lv_label_set_text(name, app.name);
    lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_size(name, lv_pct(100), lv_font_get_line_height(&ui_font_14));
    lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(name, LV_ALIGN_BOTTOM_MID, 0, 0);
}

lv_obj_t* Shell::openAppView(const AppDescriptor& app) {
    appScreen_ = createScreen();
    lv_obj_t* header = createHeader(appScreen_);

    lv_obj_t* back = createHeaderButton(header, LV_SYMBOL_LEFT);
    lv_obj_align(back, LV_ALIGN_LEFT_MID, 2, 0);
    lv_obj_add_event_cb(back, onBackClicked, LV_EVENT_CLICKED, this);

    lv_obj_t* title = createTitle(header, app.name);
    lv_obj_align(title, LV_ALIGN_LEFT_MID, 56, 0);

    lv_obj_t* content = createPlainContainer(appScreen_);
    lv_obj_set_flex_grow(content, 1);
    lv_obj_set_style_pad_all(content, kPadding, 0);

    lv_screen_load(appScreen_);
    return content;
}

void Shell::closeAppView() {
    lv_screen_load(home_);
    lv_obj_delete(appScreen_);
    appScreen_ = nullptr;
}

void Shell::onTileClicked(lv_event_t* event) {
    auto* self = static_cast<Shell*>(lv_event_get_user_data(event));
    lv_obj_t* tile = lv_event_get_current_target_obj(event);
    self->onLaunch_(reinterpret_cast<size_t>(lv_obj_get_user_data(tile)));
}

void Shell::onBackClicked(lv_event_t* event) {
    static_cast<Shell*>(lv_event_get_user_data(event))->onBack_();
}

void Shell::onResolutionChanged(lv_event_t* event) {
    auto* self = static_cast<Shell*>(lv_event_get_user_data(event));
    self->fitTiles();
    self->onResize_();
}
