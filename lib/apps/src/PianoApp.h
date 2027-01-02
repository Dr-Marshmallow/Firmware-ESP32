#pragma once

#include <lvgl.h>

#include <array>
#include <memory>

#include "App.h"
#include "AppContext.h"
#include "PianoSynth.h"
#include "Skin.h"

/**
 * Pianoforte: un'ottava di tasti da suonare con il tocco, anche due insieme.
 *
 * L'altoparlante è acceso solo mentre l'app è aperta. Ottava e volume restano memorizzati.
 */
class PianoApp : public App {
public:
    explicit PianoApp(AppContext& context) : hal_(context.hal) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override;

private:
    static constexpr int kKeys = 13;  ///< Da Do a Do, compresi i tasti neri.
    using Pressed = std::array<bool, kKeys>;

    void createControls(lv_obj_t* parent);
    lv_obj_t* createOctaveButton(lv_obj_t* parent, const char* symbol,
                                 lv_event_cb_t handler);
    void changeOctave(int step);
    void showOctave();
    void setVolume(int percent);
    void press(const Pressed& pressed);

    lv_area_t keyArea(int key) const;
    /// Tasto in un punto, o -1.
    int keyAt(int x, int y) const;
    void drawKeys(lv_layer_t* layer) const;

    Hal& hal_;
    std::unique_ptr<PianoSynth> synth_;
    lv_obj_t* keyboard_ = nullptr;
    lv_obj_t* octaveLabel_ = nullptr;
    lv_obj_t* octaveButtons_[2] = {};
    ui::Slider volumeSlider_;
    int octave_ = 0, savedOctave_ = 0;
    int volume_ = 0, savedVolume_ = 0;
    Pressed pressed_{};
};
