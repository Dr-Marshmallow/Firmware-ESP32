#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "Clock.h"
#include "ImageReceiver.h"

/// Canale di byte verso il PC.
class ByteChannel {
public:
    virtual ~ByteChannel() = default;

    /// Prossimo byte ricevuto, oppure -1 se non ce ne sono.
    virtual int read() = 0;

    /// Invia dei byte senza bloccare. Restituisce false se non è stato possibile.
    virtual bool write(const char* data, size_t length) = 0;
};

/// Valore numerico che il PC potrebbe non conoscere.
constexpr int kUnknown = -1;

struct PcState {
    int cpu = kUnknown;
    int ram = kUnknown;
    int temperature = kUnknown;  ///< Della CPU, in °C.
    int gpu = kUnknown;
    int gpuTemperature = kUnknown;
    int volume = kUnknown;
    int brightness = kUnknown;
    bool mute = false;
    bool mouse = false;  ///< Il programma sul PC è abbastanza recente per il trackpad.
    bool camera = false;  ///< Il programma sul PC sa usare la webcam.
};

/// Tasti multimediali del PC.
enum class MediaKey : uint8_t { Previous, PlayPause, Next };

enum class MouseButton : uint8_t { Left, Right };

/// Che cosa fa un pulsante della scheda App.
enum class AppKind : uint8_t { Program, Keys, Action };

struct PcApp {
    std::string name;
    AppKind kind = AppKind::Program;
};

/// Brano in riproduzione sul PC.
struct PcTrack {
    bool known = false;  ///< Un programma comunica a Windows ciò che riproduce.
    bool playing = false;
    std::string title;  ///< Vuoto se la scheda non ha i caratteri per scriverlo.
    std::string artist;
};

/// Perché Claude Code avvisa.
enum class AlertKind : uint8_t { Permission, Question, Done };

struct PcAlert {
    AlertKind kind = AlertKind::Done;
    std::string folder;  ///< Nome della cartella di lavoro.
};

struct UsageWindow {
    int percent = kUnknown;
    std::string reset;
};

struct ClaudeUsage {
    std::string error;
    UsageWindow session;
    UsageWindow week;
};

/**
 * Collegamento con il programma sul PC, descritto in docs/protocollo-pc-deck.md.
 *
 * I contatori *Revision() aumentano a ogni aggiornamento: l'interfaccia li
 * confronta per ridisegnare solo ciò che è cambiato.
 */
class PcLink {
public:
    static constexpr size_t kMaxLine = 1023;
    static constexpr size_t kMaxApps = 12;
    static constexpr uint32_t kTimeoutMs = 5000;
    static constexpr uint32_t kHelloIntervalMs = 2000;
    /// Le immagini si confermano ogni tanti byte; il PC ne invia il doppio senza conferma.
    static constexpr size_t kConfirmBytes = 2880;
    static constexpr uint32_t kConfirmRetryMs = 200;

    explicit PcLink(ByteChannel& channel) : channel_(channel) {}

    /// Elabora i dati ricevuti. Va chiamato di continuo.
    void update(uint32_t nowMs);

    bool connected() const { return connected_; }

    /// Ora del PC, che prosegue anche a collegamento chiuso.
    const Clock& clock() const { return clock_; }

    const PcState& state() const { return state_; }
    const std::vector<PcApp>& apps() const { return apps_; }
    const ClaudeUsage& claude() const { return claude_; }
    const std::string& error() const { return error_; }

    const PcTrack& track() const { return track_; }
    /// Copertina del brano, o nullptr. Resta disponibile finché il brano non cambia.
    const std::shared_ptr<const PcImage>& cover() const { return cover_; }

    const PcAlert& alert() const { return alert_; }

    uint32_t stateRevision() const { return stateRevision_; }
    uint32_t appsRevision() const { return appsRevision_; }
    uint32_t claudeRevision() const { return claudeRevision_; }
    uint32_t errorRevision() const { return errorRevision_; }
    uint32_t alertRevision() const { return alertRevision_; }
    uint32_t trackRevision() const { return trackRevision_; }
    uint32_t coverRevision() const { return coverRevision_; }

    bool setVolume(int percent);
    bool setMute(bool mute);
    bool setBrightness(int percent);
    bool pressMedia(MediaKey key);
    bool launch(size_t index);

    /// Sposta il puntatore del mouse rispetto a dov'è.
    bool moveMouse(int x, int y);

    /// Preme o rilascia un pulsante del mouse.
    bool pressMouse(MouseButton button, bool down);

    /// Gira la rotellina: 120 è uno scatto, i valori positivi vanno verso l'alto.
    bool scrollMouse(int amount);

    /// Accende la webcam del PC per un'anteprima che sta in queste dimensioni. Va ripetuta
    /// ogni secondo, altrimenti il PC la spegne.
    bool requestCamera(int width, int height);
    bool stopCamera();

    /// Scatta una foto con la webcam accesa.
    bool shoot();

    /// Ultima immagine arrivata e non ancora ritirata, o nullptr.
    std::unique_ptr<PcImage> takePreview() { return std::move(preview_); }
    std::unique_ptr<PcImage> takePhoto() { return std::move(photo_); }
    void clearImages();

    /// Problema della webcam, vuoto se funziona.
    const std::string& cameraError() const { return cameraError_; }

private:
    void handleLine(uint32_t nowMs);
    void confirmImage(uint32_t nowMs);
    void setTrack(PcTrack track);
    void setCover(std::shared_ptr<const PcImage> cover);
    bool sendValue(const char* type, int value);
    bool send(const char* text, int length);

    ByteChannel& channel_;
    std::string line_;
    bool overflow_ = false;

    bool connected_ = false;
    uint32_t lastMessageMs_ = 0;
    bool helloSent_ = false;
    uint32_t lastHelloMs_ = 0;

    Clock clock_;
    PcState state_;
    std::vector<PcApp> apps_;
    PcTrack track_;
    std::shared_ptr<const PcImage> cover_;
    ClaudeUsage claude_;
    std::string error_;
    PcAlert alert_;
    std::string cameraError_;
    ImageReceiver receiver_;
    std::unique_ptr<PcImage> preview_, photo_;
    size_t confirmed_ = 0;
    uint32_t confirmMs_ = 0;
    uint32_t stateRevision_ = 0;
    uint32_t appsRevision_ = 0;
    uint32_t claudeRevision_ = 0;
    uint32_t errorRevision_ = 0;
    uint32_t alertRevision_ = 0;
    uint32_t trackRevision_ = 0;
    uint32_t coverRevision_ = 0;
};
