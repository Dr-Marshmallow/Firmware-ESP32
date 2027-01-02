#pragma once

#include <cstdint>

/// Carattere: opacità da 0 a 15 di ogni pixel, due per byte, riga per riga.
struct ClockGlyph {
    uint16_t code;
    uint8_t width;  ///< Sempre pari.
    uint32_t offset;
};

struct ClockFont {
    uint8_t height;
    uint8_t count;
    const ClockGlyph* glyphs;
    const uint8_t* data;
};

extern const ClockFont kClockDigits;  ///< Cifre, due punti e trattino.
extern const ClockFont kClockText;    ///< Lettere minuscole e cifre, per la data.
