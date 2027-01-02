#pragma once

#include <lvgl.h>

#include "App.h"
#include "AppContext.h"

/// Pagina delle impostazioni per scegliere lo stile dell'interfaccia.
class StyleApp : public App {
public:
    explicit StyleApp(AppContext& context) : settings_(context.settings) {}

    void onStart(lv_obj_t* parent) override;

private:
    static void onStyleClicked(lv_event_t* event);

    Settings& settings_;
};
