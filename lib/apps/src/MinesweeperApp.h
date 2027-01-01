#pragma once

#include <lvgl.h>

#include "App.h"
#include "AppContext.h"
#include "Minesweeper.h"

/// Prato fiorito: un tocco scopre, un tocco lungo o il pulsante Bandierina segna.
class MinesweeperApp : public App {
public:
    explicit MinesweeperApp(AppContext& context);

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;

private:
    void showStatus();
    void draw(lv_event_t* event) const;
    void touched(bool flag);

    static void onDraw(lv_event_t* event);
    static void onFieldTouched(lv_event_t* event);
    static void onFlagClicked(lv_event_t* event);
    static void onNewClicked(lv_event_t* event);

    Hal& hal_;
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
