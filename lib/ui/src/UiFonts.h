#pragma once

#include <lvgl.h>

// Montserrat con le lettere accentate (Latin-1). ASCII e icone LV_SYMBOL_*
// arrivano dal font LVGL di pari dimensione, impostato come riserva.
LV_FONT_DECLARE(ui_font_14)
LV_FONT_DECLARE(ui_font_20)

// Caratteri e icone degli altri stili, generati da tools/ui_fonts.py.
#define UI_STYLE_FONTS(style)          \
    LV_FONT_DECLARE(ui_##style##_text)  \
    LV_FONT_DECLARE(ui_##style##_title) \
    LV_FONT_DECLARE(ui_##style##_huge)  \
    LV_FONT_DECLARE(ui_##style##_icons) \
    LV_FONT_DECLARE(ui_##style##_icons_large)
UI_STYLE_FONTS(mosaic)
UI_STYLE_FONTS(dashboard)
UI_STYLE_FONTS(metro)
UI_STYLE_FONTS(pocket)
#undef UI_STYLE_FONTS
LV_FONT_DECLARE(ui_mosaic_small)
LV_FONT_DECLARE(ui_mosaic_value)
LV_FONT_DECLARE(ui_dashboard_small)
LV_FONT_DECLARE(ui_dashboard_value)
LV_FONT_DECLARE(ui_metro_small)
LV_FONT_DECLARE(ui_metro_value)
