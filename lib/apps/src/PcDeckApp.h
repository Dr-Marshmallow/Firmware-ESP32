#pragma once

#include <lvgl.h>

#include <atomic>
#include <memory>

#include "App.h"
#include "AppContext.h"
#include "Photo.h"
#include "Skin.h"
#include "Trackpad.h"

/**
 * Controlla il PC: stato, limiti di Claude, volume, luminosità, riproduzione, avvio di
 * applicazioni e mouse. I dati arrivano dal programma `companion` attraverso PcLink.
 */
class PcDeckApp : public App {
public:
    explicit PcDeckApp(AppContext& context)
        : hal_(context.hal), settings_(context.settings), pc_(context.pc), trackpad_(context.pc) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override;
    bool keepsAwake() const override;

private:
    /// Cursore che invia al PC il valore scelto, senza inviarne troppi al secondo.
    struct Slider {
        ui::Slider view;
        bool (PcLink::*send)(int) = nullptr;
        bool touched = false;      ///< Appena mosso: i valori del PC sono ancora vecchi.
        uint32_t touchedMs = 0;
        int pending = kUnknown;    ///< Valore ancora da inviare.
        uint32_t sentMs = 0;
    };

    /// Copertina, aperta fuori dal task principale.
    struct Cover {
        std::shared_ptr<const PcImage> image;
        Photo photo;
        lv_image_dsc_t picture{};
        bool good = false;
        std::atomic<bool> done{false};
    };

    void buildMonitor(lv_obj_t* page);
    void buildMedia(lv_obj_t* page);
    void buildTrackpad(lv_obj_t* page);
    void rebuildApps();

    void createSlider(Slider& slider, lv_obj_t* parent, const char* name, const char* symbol,
                      int min, bool (PcLink::*send)(int));
    static void updateSlider(Slider& slider, int value, uint32_t nowMs);

    void showState(uint32_t nowMs);
    void showPadHint();
    void showClaude();
    void showTrack();
    void showCover();
    void showNotice(const char* text, uint32_t nowMs);

    static void onSliderChanged(lv_event_t* event);
    static void onMuteClicked(lv_event_t* event);
    static void onMediaClicked(lv_event_t* event);
    static void onAppClicked(lv_event_t* event);
    static void onPadTouched(lv_event_t* event);

    Hal& hal_;
    Settings& settings_;
    PcLink& pc_;

    lv_obj_t* tabs_ = nullptr;
    lv_obj_t* waiting_ = nullptr;
    lv_obj_t* notice_ = nullptr;
    uint32_t noticeMs_ = 0;

    Slider volume_;
    Slider brightness_;
    lv_obj_t* muteIcon_ = nullptr;
    lv_obj_t* playIcon_ = nullptr;
    lv_obj_t* mediaKeys_ = nullptr;
    ui::TrackView track_;
    lv_obj_t* trackNote_ = nullptr;  ///< In orizzontale il brano sta accanto al titolo.
    std::shared_ptr<Cover> nextCover_;  ///< In preparazione.
    std::shared_ptr<Cover> cover_;      ///< Mostrata.
    ui::Meter cpu_;
    ui::Meter gpu_;
    ui::Meter ram_;

    lv_obj_t* appsPage_ = nullptr;

    lv_obj_t* claudeTitle_ = nullptr;  ///< Mostra anche l'ultimo errore di lettura.
    lv_color_t claudeTitleColor_{};
    ui::Meter session_;
    ui::Meter week_;

    Trackpad trackpad_;
    lv_obj_t* pad_ = nullptr;
    const ui::Hint* shownHints_ = nullptr;

    uint32_t stateRevision_ = 0;
    uint32_t appsRevision_ = 0;
    uint32_t claudeRevision_ = 0;
    uint32_t errorRevision_ = 0;
    uint32_t trackRevision_ = 0;
    uint32_t coverRevision_ = 0;
};
