#pragma once

#include <lvgl.h>

#include "App.h"
#include "AppContext.h"
#include "SaverPlayer.h"

/**
 * Elenco degli screen saver. Quello scelto occupa tutto lo schermo finché non lo
 * si tocca, poi si torna all'elenco.
 */
class ScreenSaverApp : public App {
public:
    explicit ScreenSaverApp(AppContext& context) : clock_(context.pc.clock()) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override { player_.update(nowMs, clock_); }
    void onStop() override { player_.stop(); }
    bool keepsAwake() const override { return player_.playing(); }

private:
    static void onChosen(lv_event_t* event);

    const Clock& clock_;
    lv_obj_t* message_ = nullptr;
    SaverPlayer player_;
};
