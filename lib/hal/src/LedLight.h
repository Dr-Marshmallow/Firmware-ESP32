#pragma once

#include <cstdint>

/// Colore con 8 bit per componente.
struct Rgb {
    uint8_t red, green, blue;
};

/// Luce del LED RGB scelta dall'utente.
struct LedLight {
    static constexpr int kMaxHue = 359;
    static constexpr int kMinIntensity = 1;

    bool on = false;
    int16_t hue = 30;          ///< Tinta in gradi, da 0 a kMaxHue.
    int8_t saturation = 100;   ///< Da 0, bianco, a 100, colore pieno.
    int8_t intensity = 30;     ///< Da kMinIntensity a 100.

    /// Colore da mostrare sullo schermo, a intensità piena.
    Rgb color() const;

    /// Potenza dei tre LED, nera se è spento. Tiene conto che l'occhio distingue meglio le
    /// luci deboli: così il LED somiglia a color() e l'intensità cresce in modo uniforme.
    Rgb output() const;

    /// Forma compatta, per la memoria permanente.
    int32_t pack() const;
    static LedLight unpack(int32_t packed);

    bool operator==(const LedLight& other) const { return pack() == other.pack(); }
};
