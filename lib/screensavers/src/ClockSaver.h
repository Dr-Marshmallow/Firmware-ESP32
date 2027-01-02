#pragma once

#include <cstdint>

#include "ClockFont.h"
#include "ScreenSaver.h"

/// Ora e data grandi, che si spostano piano e cambiano colore nel corso della giornata.
class ClockSaver : public ScreenSaver {
public:
    explicit ClockSaver(uint32_t seed) : clockMs_(seed % kCycleMs) { ClockSaver::setTime(nullptr); }

    void setTime(const LocalTime* time) override;
    bool draw(const Frame& frame, uint32_t elapsedMs) override;

private:
    static constexpr uint32_t kCycleMs = 24U * 60 * 60 * 1000;

    static int widthOf(const ClockFont& font, const char* text);
    static void drawText(const Frame& frame, const ClockFont& font, const char* text, int x, int y,
                         uint16_t color);

    uint32_t clockMs_;
    char hour_[8] = "";
    char date_[40] = "";
    uint16_t color_ = 0;
    bool changed_ = true;
    int x_ = -1, y_ = -1;  ///< Posizione del disegno precedente.
};
