#pragma once

#include <lvgl.h>

#include <atomic>
#include <memory>
#include <string>

#include "App.h"
#include "AppContext.h"
#include "PhotoDecoder.h"
#include "PhotoList.h"
#include "PhotoView.h"

/**
 * Foto della scheda SD. Si sfogliano trascinandole di lato e si ingrandiscono con due dita
 * o con un doppio tocco. La scheda viene solo letta.
 *
 * Lettura e decodifica avvengono in sottofondo: ogni lavoro ha i propri dati, condivisi con
 * l'app, così può finire anche dopo che l'app è stata chiusa.
 */
class SdCardApp : public App {
public:
    explicit SdCardApp(AppContext& context) : hal_(context.hal) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override;

private:
    struct Job {
        std::atomic<bool> cancelled{false};
        std::atomic<bool> done{false};
    };
    struct Scan : Job {
        bool found = false;  ///< C'è una scheda leggibile.
        PhotoList photos;
    };
    struct Load : Job {
        std::string path;
        Photo photo;
        PhotoError error = PhotoError::None;
    };

    void startScan();
    void finishScan();
    void startLoad();
    void finishLoad();
    void cancelLoad();

    /// Passa alla foto successiva (1) o precedente (-1), se esiste.
    void go(int step);
    bool photoReady() const { return shown_; }

    void showMessage(const char* text);
    void showCaption();
    void redraw();

    int readFingers(TouchPoint (&points)[2]) const;
    void onPressed();
    void onPressing();
    void onReleased();
    void onTap();
    static void onTouch(lv_event_t* event);

    Hal& hal_;
    std::shared_ptr<Scan> scan_;  ///< Ricerca in corso.
    std::shared_ptr<Scan> card_;  ///< Ultima ricerca riuscita.
    std::shared_ptr<Load> load_;
    bool shown_ = false;     ///< La foto di load_ è pronta e visibile.
    bool reported_ = false;  ///< L'esito di load_ è già stato gestito.
    size_t index_ = 0;
    uint32_t scanEndedMs_ = 0;

    lv_obj_t* canvas_ = nullptr;
    lv_obj_t* caption_ = nullptr;
    lv_obj_t* message_ = nullptr;
    std::unique_ptr<uint16_t[]> pixels_;
    int width_ = 0, height_ = 0;
    PhotoView view_;

    // Gesto in corso.
    TouchPoint last_[2]{};
    int fingers_ = 0;
    int movedX_ = 0, movedY_ = 0;
    bool moved_ = false;
    bool pinched_ = false;
    bool startedZoomed_ = false;
    int shift_ = 0;
    uint32_t lastTapMs_ = 0;
    TouchPoint lastTap_{};
};
