#include "ScreenSaverApp.h"

#include "ChoiceList.h"
#include "Draw.h"
#include "ScreenSaverRegistry.h"
#include "Skin.h"
#include "UiLayout.h"

void ScreenSaverApp::onStart(lv_obj_t* parent) {
    ui::beginChoices(parent);

    message_ = ui::skin().createText(parent, "Per uscire tocca lo schermo.");

    // In orizzontale stanno in due colonne.
    const size_t columns = ui::isLandscape() ? 2 : 1;
    const size_t rows = (kScreenSaverCount + columns - 1) / columns;
    lv_obj_t* column = parent;
    lv_obj_t* row = parent;
    if (columns > 1) {
        row = ui::createFlow(parent, LV_FLEX_FLOW_ROW, lv_pct(100), 0,
                             LV_MIN(ui::skin().metrics.gap, 4));
        lv_obj_set_flex_grow(row, 1);
    }
    for (size_t i = 0; i < kScreenSaverCount; ++i) {
        if (columns > 1 && i % rows == 0) {
            column = ui::createPlain(row, 0, lv_pct(100));
            lv_obj_set_flex_grow(column, 1);
            ui::beginChoices(column);
        }
        const bool last = i % rows == rows - 1 || i + 1 == kScreenSaverCount;
        lv_obj_t* choice =
            ui::addChoice(column, kScreenSavers[i].name, i, last, onChosen, this);
        // Nelle colonne strette la freccia coprirebbe il nome.
        if (columns > 1 && lv_obj_get_child_count(choice) > 1) {
            lv_obj_delete(lv_obj_get_child(choice, 1));
        }
    }
}

void ScreenSaverApp::onChosen(lv_event_t* event) {
    auto* self = static_cast<ScreenSaverApp*>(lv_event_get_user_data(event));
    if (self->player_.play(ui::choiceIndex(event), self->clock_)) return;
    lv_label_set_text(self->message_, "Memoria insufficiente per lo screen saver.");
}
