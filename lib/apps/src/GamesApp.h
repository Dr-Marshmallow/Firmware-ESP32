#pragma once

#include <lvgl.h>

#include "App.h"
#include "AppContext.h"

/// Elenco dei giochi. Quello scelto prende il posto dell'elenco finché non si torna indietro.
class GamesApp : public App {
public:
    explicit GamesApp(AppContext& context) : context_(context) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override;
    bool onBack() override;
    bool keepsAwake() const override { return game_ != nullptr; }

private:
    void showList();

    static void onChosen(lv_event_t* event);

    AppContext& context_;
    lv_obj_t* parent_ = nullptr;
    const AppDescriptor* chosen_ = nullptr;  ///< Gioco da aprire al prossimo onTick().
    std::unique_ptr<App> game_;
};
