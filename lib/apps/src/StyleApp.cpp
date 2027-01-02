#include "StyleApp.h"

#include "Skin.h"

void StyleApp::onStart(lv_obj_t* parent) {
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(parent, LV_MIN(ui::skin().metrics.gap, 6), 0);
    for (size_t i = 0; i < ui::kStyleCount; ++i) {
        const auto style = static_cast<ui::Style>(i);
        lv_obj_t* row =
            ui::skin().createStyleRow(parent, ui::skinOf(style), style == ui::style());
        lv_obj_set_user_data(row, reinterpret_cast<void*>(i));
        lv_obj_add_event_cb(row, onStyleClicked, LV_EVENT_CLICKED, this);
    }
}

void StyleApp::onStyleClicked(lv_event_t* event) {
    const auto index = reinterpret_cast<uintptr_t>(
        lv_obj_get_user_data(lv_event_get_current_target_obj(event)));
    static_cast<StyleApp*>(lv_event_get_user_data(event))
        ->settings_.saveStyle(static_cast<uint8_t>(index));
    // L'interfaccia si ricrea subito dopo nel nuovo stile.
    ui::setStyle(static_cast<ui::Style>(index));
}
