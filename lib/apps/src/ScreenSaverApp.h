#pragma once

#include <lvgl.h>

#include <memory>

#include "App.h"
#include "AppContext.h"
#include "ScreenSaver.h"

/**
 * Elenco degli screen saver. Quello scelto occupa tutto lo schermo finché non lo
 * si tocca, poi si torna all'elenco.
 */
class ScreenSaverApp : public App {
public:
    explicit ScreenSaverApp(AppContext&) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;

private:
    void play(size_t index);
    void stop();

    static void onChosen(lv_event_t* event);
    static void onTouched(lv_event_t* event);

    lv_obj_t* message_ = nullptr;
    lv_obj_t* canvas_ = nullptr;
    std::unique_ptr<uint16_t[]> pixels_;
    Frame frame_{};
    std::unique_ptr<ScreenSaver> saver_;
    uint32_t lastDrawMs_ = 0;
};
