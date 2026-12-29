#pragma once

#include <lvgl.h>

#include "App.h"
#include "AppContext.h"

/// Stato della scheda, aggiornato ogni secondo.
class SystemInfoApp : public App {
public:
    explicit SystemInfoApp(AppContext& context) : hal_(context.hal) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;

private:
    static constexpr uint32_t kRefreshMs = 1000;

    void refresh();

    Hal& hal_;
    lv_obj_t* label_ = nullptr;
    uint32_t lastRefreshMs_ = 0;
};
