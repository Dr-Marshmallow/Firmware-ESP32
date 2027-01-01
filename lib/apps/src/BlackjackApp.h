#pragma once

#include <lvgl.h>

#include <array>

#include "App.h"
#include "AppContext.h"
#include "Blackjack.h"

/// Blackjack contro il banco, con gettoni finti che restano memorizzati.
class BlackjackApp : public App {
public:
    explicit BlackjackApp(AppContext& context);

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override;

private:
    void refresh();
    void saveChips();
    void drawTable(lv_event_t* event) const;

    static void onDraw(lv_event_t* event);
    static void onButton(lv_event_t* event);

    Hal& hal_;
    int32_t savedChips_;
    Blackjack game_;
    uint32_t lastTickMs_ = 0;

    lv_obj_t* table_ = nullptr;
    lv_obj_t* dealerLabel_ = nullptr;
    lv_obj_t* playerLabel_ = nullptr;
    lv_obj_t* message_ = nullptr;
    lv_obj_t* chipsLabel_ = nullptr;
    std::array<lv_obj_t*, 3> buttons_{};
};
