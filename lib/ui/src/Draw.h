#pragma once

#include <lvgl.h>

// Forme elementari per le parti disegnate a mano.
namespace ui {
inline lv_area_t areaOf(const lv_obj_t* obj) {
    lv_area_t area;
    lv_obj_get_coords(obj, &area);
    return area;
}

inline void drawBox(lv_layer_t* layer, const lv_area_t& area, lv_color_t color,
                    int32_t radius = 0) {
    if (area.x2 < area.x1 || area.y2 < area.y1) return;
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = color;
    dsc.radius = radius;
    lv_draw_rect(layer, &dsc, &area);
}

/// Solo il contorno, all'interno dell'area.
inline void drawFrame(lv_layer_t* layer, const lv_area_t& area, lv_color_t color, int32_t width,
                      int32_t radius = 0) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_opa = LV_OPA_TRANSP;
    dsc.border_color = color;
    dsc.border_width = width;
    dsc.radius = radius;
    lv_draw_rect(layer, &dsc, &area);
}

inline void drawLine(lv_layer_t* layer, float x1, float y1, float x2, float y2, lv_color_t color,
                     int32_t width, bool rounded = false) {
    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.color = color;
    dsc.width = width;
    dsc.round_start = dsc.round_end = rounded;
    dsc.p1 = {static_cast<lv_value_precise_t>(x1), static_cast<lv_value_precise_t>(y1)};
    dsc.p2 = {static_cast<lv_value_precise_t>(x2), static_cast<lv_value_precise_t>(y2)};
    lv_draw_line(layer, &dsc);
}

/// Angoli in gradi, in senso orario dalle ore 3.
inline void drawArc(lv_layer_t* layer, int32_t x, int32_t y, int32_t radius, int32_t width,
                    float from, float to, lv_color_t color) {
    lv_draw_arc_dsc_t dsc;
    lv_draw_arc_dsc_init(&dsc);
    dsc.color = color;
    dsc.width = width;
    dsc.center = {x, y};
    dsc.radius = static_cast<uint16_t>(radius);
    dsc.start_angle = static_cast<lv_value_precise_t>(from);
    dsc.end_angle = static_cast<lv_value_precise_t>(to);
    lv_draw_arc(layer, &dsc);
}

/// Cerchio pieno con un anello di `ring` pixel sul bordo.
inline void drawStation(lv_layer_t* layer, int32_t x, int32_t y, int32_t size, int32_t ring,
                        lv_color_t color, lv_color_t inside) {
    const int32_t left = x - size / 2;
    const int32_t top = y - size / 2;
    const lv_area_t area = {left, top, left + size - 1, top + size - 1};
    drawBox(layer, area, color, LV_RADIUS_CIRCLE);
    drawBox(layer, {left + ring, top + ring, left + size - 1 - ring, top + size - 1 - ring}, inside,
            LV_RADIUS_CIRCLE);
}

/// Barra a tacche, accese fino a `percent`.
inline void drawSegments(lv_layer_t* layer, const lv_area_t& area, int count, int percent,
                         lv_color_t on, lv_color_t off) {
    const int32_t width = lv_area_get_width(&area) + 2;
    const int lit = percent <= 0 ? 0 : LV_MAX((percent * count + 50) / 100, 1);
    for (int i = 0; i < count; ++i) {
        const int32_t left = area.x1 + width * i / count;
        const int32_t right = area.x1 + width * (i + 1) / count - 3;
        drawBox(layer, {left, area.y1, right, area.y2}, i < lit ? on : off);
    }
}

/// Oggetto trasparente, senza bordi né margini.
inline lv_obj_t* createPlain(lv_obj_t* parent, int32_t width, int32_t height) {
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, width, height);
    return obj;
}

/// Contenitore che dispone in fila ciò che vi si aggiunge.
inline lv_obj_t* createFlow(lv_obj_t* parent, lv_flex_flow_t flow, int32_t width, int32_t height,
                            int32_t gap) {
    lv_obj_t* obj = createPlain(parent, width, height);
    lv_obj_set_flex_flow(obj, flow);
    lv_obj_set_style_pad_gap(obj, gap, 0);
    lv_obj_set_scrollable(obj, false);
    return obj;
}

inline lv_obj_t* createLabel(lv_obj_t* parent, const char* text, const lv_font_t* font,
                             lv_color_t color) {
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    return label;
}
}  // namespace ui
