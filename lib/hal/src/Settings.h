#pragma once

#include <cstdint>

#include "Hal.h"

/// Che cosa fa lo schermo quando nessuno lo tocca. Con 0 minuti non succede nulla.
struct Rest {
    uint8_t waitMinutes = 0;  ///< Attesa prima dello screen saver.
    uint8_t saver = 0;        ///< Posizione nell'elenco degli screen saver.
    uint8_t offMinutes = 0;   ///< Durata dello screen saver prima di spegnere lo schermo.
    bool overMonitor = false;  ///< Anche mentre è aperta la scheda Monitor di PC Deck.

    /// Forma compatta, per la memoria permanente.
    int32_t pack() const;
    static Rest unpack(int32_t packed);
};

/// Impostazioni dell'utente, conservate anche a scheda spenta.
class Settings {
public:
    /// Sotto questa soglia lo schermo sarebbe illeggibile e non si potrebbe rimediare.
    static constexpr uint8_t kMinBrightness = 10;
    static constexpr uint8_t kMaxBrightness = 100;
    static constexpr uint8_t kDefaultBrightness = 80;

    explicit Settings(Hal& hal) : hal_(hal) {}

    /// Legge i valori salvati e li applica.
    void begin();

    uint8_t brightness() const { return brightness_; }

    /// Applica subito la luminosità, senza salvarla.
    void previewBrightness(int32_t percent);

    /// Salva la luminosità attuale, se è cambiata: la flash ha scritture limitate.
    void saveBrightness();

    /// Spegne lo schermo, o lo riaccende con la luminosità scelta.
    void setScreenOn(bool on) { hal_.setBrightness(on ? brightness_ : 0); }

    const Rest& rest() const { return rest_; }
    void saveRest(const Rest& rest);

    /// Quarti di giro dello schermo, da 0 a 3.
    uint8_t rotation() const { return rotation_; }

    /// Ruota lo schermo di `quarterTurns` quarti di giro e salva la scelta.
    void setRotation(uint8_t quarterTurns);

    /// Stile dell'interfaccia, secondo ui::Style.
    uint8_t style() const { return style_; }

    /// Salva lo stile scelto. Ad applicarlo è l'interfaccia.
    void saveStyle(uint8_t style);

    /// Toglie la correzione del tocco, per calibrarlo sui punti originali.
    void suspendTouchCorrection() { hal_.setTouchCorrection({}); }

    /// Torna alla correzione salvata per la rotazione attuale.
    void restoreTouchCorrection();

    /// Applica e salva la correzione del tocco per la rotazione attuale. Vale anche per le
    /// rotazioni mai calibrate: lo spostamento dipende da come si guarda e si tocca lo schermo.
    void saveTouchCorrection(const TouchCorrection& correction);

    const LedLight& led() const { return led_; }

    /// Applica subito la luce del LED, senza salvarla.
    void previewLed(const LedLight& light);

    /// Rimette la luce scelta, dopo che qualcuno ha usato il LED per altro.
    void restoreLed() { hal_.setLed(led_.output()); }

    /// Salva la luce attuale del LED, se è cambiata.
    void saveLed();

private:
    Hal& hal_;
    uint8_t brightness_ = kDefaultBrightness;
    uint8_t savedBrightness_ = kDefaultBrightness;
    uint8_t rotation_ = 0;
    uint8_t style_ = 0;
    Rest rest_;
    LedLight led_;
    LedLight savedLed_;
};
