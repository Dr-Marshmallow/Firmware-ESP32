#include "GamesApp.h"

#include <utility>

#include "ChoiceList.h"
#include "GameRegistry.h"
#include "UiLayout.h"

void GamesApp::onStart(lv_obj_t* parent) {
    parent_ = parent;
    if (game_) {
        game_->onStart(parent_);
    } else {
        showList();
    }
}

void GamesApp::onTick(uint32_t nowMs) {
    if (const AppDescriptor* chosen = std::exchange(chosen_, nullptr)) {
        game_ = chosen->create(context_);
        lv_obj_clean(parent_);
        lv_obj_set_layout(parent_, LV_LAYOUT_NONE);
        game_->onStart(parent_);
    }
    if (game_) game_->onTick(nowMs);
}

void GamesApp::onStop() {
    if (game_) game_->onStop();
}

bool GamesApp::onBack() {
    if (!game_) return false;
    game_->onStop();
    lv_obj_clean(parent_);
    game_.reset();
    showList();
    return true;
}

void GamesApp::showList() {
    lv_obj_set_style_pad_all(parent_, ui::kPadding, 0);
    ui::beginChoices(parent_);
    for (size_t i = 0; i < kGameCount; ++i) {
        ui::addChoice(parent_, kGames[i].name, i, onChosen, this);
    }
}

void GamesApp::onChosen(lv_event_t* event) {
    // L'elenco non si può eliminare mentre LVGL ne gestisce ancora il tocco.
    static_cast<GamesApp*>(lv_event_get_user_data(event))->chosen_ =
        &kGames[ui::choiceIndex(event)];
}
