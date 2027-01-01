#pragma once

#include <lvgl.h>

#include <cstddef>
#include <functional>

#include "AppManager.h"

/// Schermata principale con le icone e cornice comune a tutte le applicazioni.
class Shell : public AppHost {
public:
    using LaunchHandler = std::function<void(size_t index)>;
    using BackHandler = std::function<void()>;
    using ResizeHandler = std::function<void()>;

    /// Crea e mostra la schermata principale. Richiede LVGL e un display già pronti.
    /// `onResize` viene chiamato quando lo schermo passa da verticale a orizzontale o
    /// viceversa: deve riaprire l'app visibile.
    void begin(const AppDescriptor* apps, size_t count, LaunchHandler onLaunch, BackHandler onBack,
               ResizeHandler onResize);

    lv_obj_t* openAppView(const AppDescriptor& app) override;
    void closeAppView() override;

private:
    void addTile(const AppDescriptor& app, size_t index);
    void fitTiles();

    static void onTileClicked(lv_event_t* event);
    static void onBackClicked(lv_event_t* event);
    static void onResolutionChanged(lv_event_t* event);

    lv_obj_t* home_ = nullptr;
    lv_obj_t* grid_ = nullptr;
    lv_obj_t* appScreen_ = nullptr;
    LaunchHandler onLaunch_;
    BackHandler onBack_;
    ResizeHandler onResize_;
};
