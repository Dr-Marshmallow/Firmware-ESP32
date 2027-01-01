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
    using RotateHandler = std::function<void()>;

    /// Crea e mostra la schermata principale. Richiede LVGL e un display già pronti.
    /// `onRotate` deve cambiare le dimensioni del display LVGL, se serve, e riaprire
    /// l'app visibile.
    void begin(const AppDescriptor* apps, size_t count, LaunchHandler onLaunch, BackHandler onBack,
               RotateHandler onRotate);

    lv_obj_t* openAppView(const AppDescriptor& app) override;
    void closeAppView() override;

private:
    void addTile(const AppDescriptor& app, size_t index);
    void addRotateButton(lv_obj_t* header);
    void fitTiles();

    static void onTileClicked(lv_event_t* event);
    static void onBackClicked(lv_event_t* event);
    static void onRotateClicked(lv_event_t* event);

    lv_obj_t* home_ = nullptr;
    lv_obj_t* grid_ = nullptr;
    lv_obj_t* appScreen_ = nullptr;
    LaunchHandler onLaunch_;
    BackHandler onBack_;
    RotateHandler onRotate_;
};
