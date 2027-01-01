#include "DisplayTestApp.h"

void DisplayTestApp::onStart(lv_obj_t* container) {
    lv_obj_t* parent = lv_obj_create(container);
    lv_obj_remove_style_all(parent);
    lv_obj_set_size(parent, lv_pct(100), lv_pct(100));
    lv_obj_set_scrollable(parent, false);
    lv_obj_set_clickable(parent, true);
    lv_obj_add_event_cb(parent, onPressing, LV_EVENT_PRESSING, this);

    struct Band {
        const char* name;
        uint32_t color;
    };
    static constexpr Band kBands[] = {{"Rosso", 0xFF0000}, {"Verde", 0x00FF00}, {"Blu", 0x0000FF}};
    int32_t y = -62;
    for (const Band& band : kBands) {
        lv_obj_t* label = lv_label_create(parent);
        lv_label_set_text(label, band.name);
        lv_obj_set_width(label, 120);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_bg_color(label, lv_color_hex(band.color), 0);
        lv_obj_set_style_bg_opa(label, LV_OPA_COVER, 0);
        lv_obj_set_style_text_color(
            label, band.color == 0x00FF00 ? lv_color_black() : lv_color_white(), 0);
        lv_obj_set_style_pad_ver(label, 4, 0);
        lv_obj_align(label, LV_ALIGN_CENTER, 0, y);
        y += 30;
    }

    position_ = lv_label_create(parent);
    lv_label_set_text(position_, "Tocca gli angoli");
    lv_obj_align(position_, LV_ALIGN_CENTER, 0, 40);

    static constexpr lv_align_t kCorners[] = {LV_ALIGN_TOP_LEFT, LV_ALIGN_TOP_RIGHT,
                                              LV_ALIGN_BOTTOM_LEFT, LV_ALIGN_BOTTOM_RIGHT};
    for (const lv_align_t corner : kCorners) {
        lv_obj_t* target = lv_button_create(parent);
        lv_obj_set_size(target, 36, 36);
        lv_obj_set_style_bg_color(target, lv_palette_main(LV_PALETTE_GREY), 0);
        lv_obj_align(target, corner, 0, 0);
        lv_obj_set_event_bubble(target, true);
        lv_obj_add_event_cb(target, onTargetPressed, LV_EVENT_PRESSED, nullptr);
    }
}

void DisplayTestApp::onPressing(lv_event_t* event) {
    auto* self = static_cast<DisplayTestApp*>(lv_event_get_user_data(event));
    lv_point_t point;
    lv_indev_get_point(lv_indev_active(), &point);
    lv_label_set_text_fmt(self->position_, "x: %d  y: %d", static_cast<int>(point.x),
                          static_cast<int>(point.y));
}

void DisplayTestApp::onTargetPressed(lv_event_t* event) {
    lv_obj_set_style_bg_color(lv_event_get_target_obj(event), lv_palette_main(LV_PALETTE_GREEN), 0);
}
