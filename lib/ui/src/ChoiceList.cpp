#include "ChoiceList.h"

#include "Skin.h"

void ui::beginChoices(lv_obj_t* parent) {
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(parent, skin().choiceGap(), 0);
}

lv_obj_t* ui::addChoice(lv_obj_t* parent, const char* name, size_t index, bool last,
                        lv_event_cb_t onChosen, void* user) {
    lv_obj_t* choice = skin().createChoice(parent, name, index, last);
    lv_obj_set_user_data(choice, reinterpret_cast<void*>(index));
    lv_obj_add_event_cb(choice, onChosen, LV_EVENT_CLICKED, user);
    return choice;
}

size_t ui::choiceIndex(lv_event_t* event) {
    return reinterpret_cast<size_t>(lv_obj_get_user_data(lv_event_get_current_target_obj(event)));
}
