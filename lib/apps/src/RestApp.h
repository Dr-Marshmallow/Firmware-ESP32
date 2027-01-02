#pragma once

#include <lvgl.h>

#include "App.h"
#include "AppContext.h"
#include "SaverPlayer.h"
#include "ScreenSaverRegistry.h"

/// Pagina delle impostazioni sul riposo: attesa, screen saver e spegnimento dello schermo.
class RestApp : public App {
public:
    explicit RestApp(AppContext& context)
        : settings_(context.settings), clock_(context.pc.clock()) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override { player_.update(nowMs, clock_); }
    void onStop() override { player_.stop(); }
    /// Durante la prova lo screen saver c'è già.
    bool keepsAwake() const override { return player_.playing(); }

private:
    static constexpr size_t kTimes = 4;
    static constexpr size_t kMaxSavers = 8;

    lv_obj_t* addButton(lv_obj_t* grid, const char* text, size_t index, int columns,
                        lv_event_cb_t onClicked);
    void show();

    static void onWaitClicked(lv_event_t* event);
    static void onSaverClicked(lv_event_t* event);
    static void onOffClicked(lv_event_t* event);
    static void onMonitorClicked(lv_event_t* event);
    static void onTryClicked(lv_event_t* event);

    Settings& settings_;
    const Clock& clock_;
    SaverPlayer player_;
    lv_obj_t* wait_[kTimes]{};
    lv_obj_t* saver_[kMaxSavers]{};
    int32_t columns_[kMaxSavers + 1]{};  ///< Larghezze degli screen saver in orizzontale.
    lv_obj_t* off_[kTimes]{};
    lv_obj_t* monitor_ = nullptr;
    lv_obj_t* try_ = nullptr;
};
