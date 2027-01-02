#pragma once

#include <lvgl.h>

#include <cstddef>
#include <functional>
#include <string>

#include "AppManager.h"

/// Schermata principale con le icone e cornice comune a tutte le applicazioni.
class Shell : public AppHost {
public:
    using LaunchHandler = std::function<void(size_t index)>;
    using BackHandler = std::function<void()>;
    using RestartHandler = std::function<void()>;

    /// Crea e mostra la schermata principale. Richiede LVGL e un display già pronti.
    /// `onRestart` viene chiamato quando cambiano l'orientamento dello schermo o lo stile
    /// dell'interfaccia: deve riaprire l'app visibile.
    void begin(const AppDescriptor* apps, size_t count, LaunchHandler onLaunch, BackHandler onBack,
               RestartHandler onRestart);

    /// Ora da mostrare in alto nella schermata principale.
    void showTime(const char* time);

    lv_obj_t* openAppView(const AppDescriptor& app) override;
    void closeAppView() override;

private:
    void buildHome();
    void restart();

    static void onTileClicked(lv_event_t* event);
    static void onBackClicked(lv_event_t* event);
    static void onResolutionChanged(lv_event_t* event);

    const AppDescriptor* apps_ = nullptr;
    size_t count_ = 0;
    lv_obj_t* home_ = nullptr;  ///< Manca mentre un'app è aperta: si ricrea alla chiusura.
    lv_obj_t* time_ = nullptr;  ///< Ora nella schermata principale.
    lv_obj_t* appScreen_ = nullptr;
    std::string timeText_;
    LaunchHandler onLaunch_;
    BackHandler onBack_;
    RestartHandler onRestart_;
};
