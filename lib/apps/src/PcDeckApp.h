#pragma once

#include <lvgl.h>

#include <array>

#include "App.h"
#include "AppContext.h"
#include "Trackpad.h"

/**
 * Controlla il PC: stato, limiti di Claude, volume, luminosità, riproduzione, avvio di
 * applicazioni e mouse. I dati arrivano dal programma `companion` attraverso PcLink.
 */
class PcDeckApp : public App {
public:
    explicit PcDeckApp(AppContext& context) : hal_(context.hal), pc_(context.pc), trackpad_(context.pc) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override;

private:
    /// Cursore che invia al PC il valore scelto, senza inviarne troppi al secondo.
    struct Slider {
        lv_obj_t* label = nullptr;
        lv_obj_t* slider = nullptr;
        const char* name = "";
        bool (PcLink::*send)(int) = nullptr;
        bool touched = false;      ///< Appena mosso: i valori del PC sono ancora vecchi.
        uint32_t touchedMs = 0;
        int pending = kUnknown;    ///< Valore ancora da inviare.
        uint32_t sentMs = 0;
    };

    /// Barra con nome e valore, ed eventuale nota sotto.
    struct Meter {
        lv_obj_t* value = nullptr;
        lv_obj_t* bar = nullptr;
        lv_obj_t* note = nullptr;
    };

    void buildMonitor(lv_obj_t* page);
    void buildMedia(lv_obj_t* page);
    void buildTrackpad(lv_obj_t* page);
    void rebuildApps();

    void createSlider(Slider& slider, lv_obj_t* parent, const char* name,
                      bool (PcLink::*send)(int));
    void updateSlider(Slider& slider, int value, uint32_t nowMs);
    void showSlider(const Slider& slider, int value);

    static Meter createMeter(lv_obj_t* parent, const char* name, bool withNote);
    static void showMeter(const Meter& meter, int value, int temperature = kUnknown);

    void showState(uint32_t nowMs);
    void showClaude();
    void showNotice(const char* text, uint32_t nowMs);

    static void onSliderChanged(lv_event_t* event);
    static void onMuteClicked(lv_event_t* event);
    static void onMediaClicked(lv_event_t* event);
    static void onAppClicked(lv_event_t* event);
    static void onPadTouched(lv_event_t* event);

    Hal& hal_;
    PcLink& pc_;

    lv_obj_t* tabs_ = nullptr;
    lv_obj_t* waiting_ = nullptr;
    lv_obj_t* notice_ = nullptr;
    uint32_t noticeMs_ = 0;

    Slider volume_;
    Slider brightness_;
    lv_obj_t* muteIcon_ = nullptr;
    Meter cpu_;
    Meter gpu_;
    Meter ram_;

    lv_obj_t* appsPage_ = nullptr;

    lv_obj_t* claudeTitle_ = nullptr;  ///< Mostra anche l'ultimo errore di lettura.
    Meter session_;
    Meter week_;

    Trackpad trackpad_;
    lv_obj_t* padHint_ = nullptr;
    bool padShown_ = false;
    bool mouse_ = false;  ///< Il PC accetta i comandi del trackpad.

    uint32_t stateRevision_ = 0;
    uint32_t appsRevision_ = 0;
    uint32_t claudeRevision_ = 0;
    uint32_t errorRevision_ = 0;
};
