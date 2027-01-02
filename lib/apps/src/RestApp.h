#pragma once

#include <lvgl.h>

#include "App.h"
#include "AppContext.h"
#include "ScreenSaverRegistry.h"

/// Pagina delle impostazioni sul riposo: attesa, screen saver e spegnimento dello schermo.
class RestApp : public App {
public:
    explicit RestApp(AppContext& context) : settings_(context.settings) {}

    void onStart(lv_obj_t* parent) override;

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

    Settings& settings_;
    lv_obj_t* wait_[kTimes]{};
    lv_obj_t* saver_[kMaxSavers]{};
    int32_t columns_[kMaxSavers + 1]{};  ///< Larghezze degli screen saver in orizzontale.
    lv_obj_t* off_[kTimes]{};
    lv_obj_t* monitor_ = nullptr;
};
