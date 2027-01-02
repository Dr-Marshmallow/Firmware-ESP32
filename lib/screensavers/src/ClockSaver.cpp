#include "ClockSaver.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Effects.h"
#include "Rgb565.h"

namespace {
constexpr int kGap = 14;  ///< Tra l'ora e la data.
constexpr int kMargin = 6;
/// Giri completi da un lato all'altro: non sono multipli, così il percorso varia.
constexpr uint32_t kPeriodX = 4 * 60 * 1000;
constexpr uint32_t kPeriodY = 7 * 60 * 1000;

constexpr const char* kDays[] = {"lunedì",  "martedì", "mercoledì", "giovedì",
                                 "venerdì", "sabato",  "domenica"};
constexpr const char* kMonths[] = {"gennaio", "febbraio", "marzo",     "aprile",
                                   "maggio",  "giugno",   "luglio",    "agosto",
                                   "settembre", "ottobre", "novembre", "dicembre"};

/// Carattere successivo di un testo UTF-8 con sole lettere dell'Europa occidentale.
uint16_t nextCode(const char*& text) {
    const auto first = static_cast<unsigned char>(*text++);
    if (first < 0x80) return first;
    return static_cast<uint16_t>((first & 0x1F) << 6 | (static_cast<unsigned char>(*text++) & 0x3F));
}

const ClockGlyph* find(const ClockFont& font, uint16_t code) {
    for (int i = 0; i < font.count; ++i) {
        if (font.glyphs[i].code == code) return &font.glyphs[i];
    }
    return nullptr;
}

/// Di notte una luce calda e debole, di giorno bianca.
uint16_t colorAt(int hour) {
    if (hour < 7 || hour >= 22) return rgb565::pack(200, 104, 40);
    if (hour < 9 || hour >= 19) return rgb565::pack(255, 196, 120);
    return rgb565::pack(232, 240, 248);
}
}  // namespace

void ClockSaver::setTime(const LocalTime* time) {
    char hour[sizeof(hour_)] = "--:--";
    char date[sizeof(date_)] = "collega il pc";
    color_ = rgb565::pack(140, 148, 156);
    if (time) {
        std::snprintf(hour, sizeof(hour), "%02d:%02d", time->hour % 24, time->minute % 60);
        std::snprintf(date, sizeof(date), "%s %d %s", kDays[time->weekday % 7], time->day % 32,
                      kMonths[(time->month - 1) % 12]);
        color_ = colorAt(time->hour);
    }
    if (std::strcmp(hour, hour_) == 0 && std::strcmp(date, date_) == 0) return;
    std::memcpy(hour_, hour, sizeof(hour_));
    std::memcpy(date_, date, sizeof(date_));
    changed_ = true;
}

int ClockSaver::widthOf(const ClockFont& font, const char* text) {
    int width = 0;
    while (*text) {
        if (const ClockGlyph* glyph = find(font, nextCode(text))) width += glyph->width;
    }
    return width;
}

void ClockSaver::drawText(const Frame& frame, const ClockFont& font, const char* text, int x,
                          int y, uint16_t color) {
    const uint32_t ink = rgb565::spread(color);
    while (*text) {
        const ClockGlyph* glyph = find(font, nextCode(text));
        if (!glyph) continue;
        const uint8_t* data = font.data + glyph->offset;
        for (int row = 0; row < font.height; ++row) {
            for (int column = 0; column < glyph->width; ++column) {
                const uint8_t pair = data[(row * glyph->width + column) / 2];
                const uint32_t alpha = column % 2 ? pair & 15U : pair >> 4U;
                const int px = x + column;
                const int py = y + row;
                if (!alpha || px < 0 || px >= frame.width || py < 0 || py >= frame.height) continue;
                frame.pixels[py * frame.width + px] =
                    rgb565::join(rgb565::scale(ink, (alpha * 32 + 7) / 15));
            }
        }
        x += glyph->width;
    }
}

bool ClockSaver::draw(const Frame& frame, uint32_t elapsedMs) {
    clockMs_ = (clockMs_ + elapsedMs) % kCycleMs;
    const int hourWidth = widthOf(kClockDigits, hour_);
    const int dateWidth = widthOf(kClockText, date_);
    const int width = std::max(hourWidth, dateWidth);
    const int height = kClockDigits.height + kGap + kClockText.height;
    const auto place = [](int space, float position) {
        const int range = std::max(std::abs(space) / 2 - kMargin, 2);
        return space / 2 + static_cast<int>(std::lround(static_cast<float>(range) * position));
    };
    const int x = place(frame.width - width, wave(clockMs_, kPeriodX, 0));
    const int y = place(frame.height - height, wave(clockMs_, kPeriodY, 1));
    if (!changed_ && x == x_ && y == y_) return false;
    changed_ = false;
    x_ = x;
    y_ = y;
    std::fill_n(frame.pixels, static_cast<size_t>(frame.width) * frame.height, uint16_t{0});
    drawText(frame, kClockDigits, hour_, x + (width - hourWidth) / 2, y, color_);
    drawText(frame, kClockText, date_, x + (width - dateWidth) / 2, y + kClockDigits.height + kGap,
             color_);
    return true;
}
