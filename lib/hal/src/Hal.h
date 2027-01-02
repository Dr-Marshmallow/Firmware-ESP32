#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>

#include "AudioSource.h"
#include "LedLight.h"
#include "TouchCorrection.h"

/// Fotografia dello stato della scheda.
struct SystemStatus {
    const char* firmware;
    const char* chip;
    uint32_t cpuMhz;
    uint32_t flashBytes;
    uint32_t heapFreeBytes;
    uint32_t heapTotalBytes;
    uint32_t psramFreeBytes;
    uint32_t psramTotalBytes;
    uint32_t batteryMillivolts;
    uint32_t uptimeSeconds;
};

/// Punto toccato, in pixel dello schermo.
struct TouchPoint {
    int x, y;
};

/**
 * Accesso all'hardware visto dalle applicazioni.
 *
 * Le app usano questa interfaccia e mai i driver: così girano identiche sulla
 * scheda e nei test sul PC.
 */
class Hal {
public:
    virtual ~Hal() = default;

    /// Luminosità dello schermo, da 0 a 100.
    virtual void setBrightness(uint8_t percent) = 0;

    /// Ruota lo schermo di `quarterTurns` quarti di giro rispetto a quello verticale
    /// e adatta le dimensioni dell'interfaccia.
    virtual void setRotation(uint8_t quarterTurns) = 0;

    /// Applica una correzione ai punti toccati da qui in poi.
    virtual void setTouchCorrection(const TouchCorrection& correction) = 0;

    /// Accende il LED RGB con la potenza indicata per ogni componente; nero lo spegne.
    virtual void setLed(const Rgb& power) = 0;

    /// Dita appoggiate all'ultima lettura del touch, al massimo due. LVGL ne gestisce una
    /// sola: questa funzione serve ai gesti con due dita, dentro gli eventi di pressione.
    virtual int touches(TouchPoint (&points)[2]) = 0;

    virtual SystemStatus systemStatus() = 0;

    static constexpr uint32_t kMicrophoneRate = 48000;  ///< Campioni al secondo.
    /// Decibel di un suono che porta i campioni del microfono al massimo. Il microfono
    /// LMA2718B381 a 94 dB produce -38 dBV; l'ES8311 lo amplifica di 12 dB e arriva al massimo
    /// con 1 V efficace, cioè 0 dBV.
    static constexpr float kMicrophoneFullScale = 94 + 38 - 12;

    /// Accende il microfono. Restituisce false se non risponde.
    virtual bool startMicrophone() = 0;
    virtual void stopMicrophone() = 0;

    /// Copia i campioni a 32 bit già arrivati, senza aspettarne altri. Va chiamata di continuo:
    /// la scheda ne conserva meno di due decimi di secondo.
    virtual size_t readMicrophone(int32_t* samples, size_t count) = 0;

    static constexpr uint32_t kSpeakerRate = 48000;  ///< Campioni al secondo.

    /// Accende l'altoparlante e riproduce `source`, che deve esistere fino a stopSpeaker().
    /// Non si usa insieme al microfono. Restituisce false se l'audio non risponde.
    virtual bool startSpeaker(AudioSource& source) = 0;
    virtual void stopSpeaker() = 0;

    /// Legge un valore dalla memoria permanente, o `fallback` se non esiste.
    virtual int32_t loadInt(const char* key, int32_t fallback) = 0;

    /// Salva un valore nella memoria permanente. `key` ha al massimo 15 caratteri.
    virtual void saveInt(const char* key, int32_t value) = 0;

    /// Legge dalla memoria permanente un blocco salvato con saveBytes(). Restituisce false se
    /// non esiste o se ha un'altra dimensione.
    virtual bool loadBytes(const char* key, void* data, size_t size) = 0;
    virtual void saveBytes(const char* key, const void* data, size_t size) = 0;

    /// Esegue un lavoro lungo senza bloccare l'interfaccia. I lavori si eseguono uno alla
    /// volta, in ordine, e non devono chiamare LVGL né usare oggetti che possono sparire.
    virtual void runInBackground(std::function<void()> job) = 0;

    /// Apre la scheda SD, richiudendola se era già aperta. Restituisce la cartella da cui
    /// leggere i file, o nullptr se non c'è. Va chiamata solo da runInBackground().
    virtual const char* openSdCard() = 0;

    /// Chiude la scheda SD. Va chiamata solo da runInBackground().
    virtual void closeSdCard() = 0;
};
