#include "ChoiceList.h"

#include "UiFonts.h"
#include "UiLayout.h"

void ui::beginChoices(lv_obj_t* parent) {
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(parent, 10, 0);
}

void ui::addChoice(lv_obj_t* parent, const char* name, size_t index, lv_event_cb_t onChosen,
                   void* user) {
    lv_obj_t* choice = lv_button_create(parent);
    lv_obj_set_size(choice, lv_pct(100), isLandscape() ? 38 : 56);
    lv_obj_set_style_bg_color(choice, lv_palette_darken(LV_PALETTE_BLUE_GREY, 3), 0);
    lv_obj_set_user_data(choice, reinterpret_cast<void*>(index));
    lv_obj_add_event_cb(choice, onChosen, LV_EVENT_CLICKED, user);
    lv_obj_t* label = lv_label_create(choice);
    lv_label_set_text(label, name);
    lv_obj_set_style_text_font(label, &ui_font_20, 0);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);
}

size_t ui::choiceIndex(lv_event_t* event) {
    return reinterpret_cast<size_t>(lv_obj_get_user_data(lv_event_get_current_target_obj(event)));
}
