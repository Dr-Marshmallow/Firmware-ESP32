#pragma once

#include <lvgl.h>

#include "App.h"
#include "AppContext.h"

/**
 * Verifica di colori e tocco: tre bande con il nome del loro colore e quattro
 * bersagli negli angoli, che diventano verdi quando vengono toccati.
 */
class DisplayTestApp : public App {
public:
    explicit DisplayTestApp(AppContext&) {}

    void onStart(lv_obj_t* parent) override;

private:
    static void onPressing(lv_event_t* event);
    static void onTargetPressed(lv_event_t* event);

    lv_obj_t* position_ = nullptr;
};
