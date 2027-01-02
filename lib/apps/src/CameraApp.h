#pragma once

#include <lvgl.h>

#include <atomic>
#include <memory>
#include <string>

#include "App.h"
#include "AppContext.h"
#include "Photo.h"

/**
 * Scatta foto con la webcam del PC e le salva nella scheda SD.
 *
 * La webcam resta accesa solo mentre l'app è aperta. Decodifica e salvataggio avvengono in
 * sottofondo, con dati propri: una foto già scattata si salva anche chiudendo l'app.
 */
class CameraApp : public App {
public:
    explicit CameraApp(AppContext& context) : hal_(context.hal), pc_(context.pc) {}

    void onStart(lv_obj_t* parent) override;
    void onTick(uint32_t nowMs) override;
    void onStop() override;
    bool keepsAwake() const override { return true; }

private:
    struct Frame {
        std::unique_ptr<PcImage> image;
        Photo photo;
        bool good = false;
        std::atomic<bool> done{false};
    };
    struct Save {
        std::unique_ptr<PcImage> image;
        bool card = false;  ///< C'è una scheda SD.
        std::string name;   ///< Nome del file, vuoto se non è stato salvato.
        std::atomic<bool> done{false};
    };
    enum class Step { Idle, Shooting, Saving };

    void keepCameraOn(uint32_t nowMs);
    void receivePreview();
    void showFrame();
    void receivePhoto(uint32_t nowMs);
    void finishSave(uint32_t nowMs);
    void showStatus();
    /// Messaggio che prende il posto dell'anteprima, o nullptr se l'anteprima si vede.
    const char* problem() const;
    void setResult(const std::string& text, uint32_t nowMs);
    void onShutter();

    Hal& hal_;
    PcLink& pc_;
    lv_obj_t* canvas_ = nullptr;
    lv_obj_t* message_ = nullptr;
    lv_obj_t* status_ = nullptr;
    lv_obj_t* shutter_ = nullptr;
    std::unique_ptr<uint16_t[]> pixels_;
    int width_ = 0, height_ = 0;

    std::shared_ptr<Frame> frame_;  ///< In corso di decodifica.
    std::shared_ptr<Save> save_;
    Step step_ = Step::Idle;
    bool live_ = false;  ///< L'anteprima è sullo schermo.
    bool requested_ = false;
    uint32_t requestMs_ = 0;
    uint32_t frameMs_ = 0;
    uint32_t shotMs_ = 0;
    std::string result_;  ///< Esito dell'ultimo scatto, mostrato per qualche secondo.
    uint32_t resultMs_ = 0;
};
