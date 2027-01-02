#pragma once

#include <lvgl.h>

#include "App.h"
#include "AppContext.h"
#include "Minesweeper.h"
#include "SavedGame.h"

/// Prato fiorito: un tocco scopre, un tocco lungo o il pulsante Bandierina segna.
class MinesweeperApp : public App {
public:
    explicit MinesweeperApp(AppContext& context);

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override { save(); }

private:
    /// Ciò che serve per riprendere la partita.
    struct Progress {
        Minesweeper game;
        uint32_t playedMs;
    };

    void save() { saved_.save({game_, playedMs_}); }
    void showStatus();
    void draw(lv_event_t* event) const;
    void touched(bool flag);

    static void onDraw(lv_event_t* event);
    static void onFieldTouched(lv_event_t* event);
    static void onFlagClicked(lv_event_t* event);
    static void onNewClicked(lv_event_t* event);

    Hal& hal_;
    SavedGame<Progress> saved_;
    Minesweeper game_;
    int32_t bestSeconds_;  ///< 0 se non si è mai vinto.
    bool flagging_ = false;
    uint32_t playedMs_ = 0;
    uint32_t lastTickMs_ = 0;
    uint32_t shownSeconds_ = 0;
    int cell_ = 0;

    lv_obj_t* field_ = nullptr;
    lv_obj_t* status_ = nullptr;
};
