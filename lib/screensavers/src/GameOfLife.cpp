#include "GameOfLife.h"

#include <algorithm>

#include "Rgb565.h"

namespace {
// Tavolozza: 0 è lo sfondo, poi la scia che si spegne, poi le età delle cellule vive.
constexpr uint8_t kTrailSteps = 12;
constexpr uint8_t kNewborn = kTrailSteps + 1;
constexpr uint8_t kAgeSteps = 20;
constexpr uint8_t kOldest = kNewborn + kAgeSteps - 1;

constexpr uint32_t kPopulationPercent = 24;
// Riconosce le ripetizioni di periodo fino a 60, cioè tutte quelle comuni.
constexpr uint32_t kReferenceInterval = 60;
// Un aliante che gira da solo ha un periodo più lungo: a questo punto si riparte comunque.
constexpr uint32_t kMaxGenerations = 2500;

struct Color {
    uint8_t r, g, b;
};

struct Theme {
    Color newborn, young, old;
};

constexpr Theme kThemes[] = {
    {{235, 255, 250}, {30, 225, 200}, {35, 80, 215}},
    {{255, 250, 215}, {255, 165, 35}, {205, 35, 75}},
    {{240, 255, 215}, {120, 225, 60}, {10, 120, 115}},
    {{255, 235, 255}, {240, 95, 205}, {95, 50, 210}},
};
constexpr size_t kThemeCount = sizeof(kThemes) / sizeof(kThemes[0]);
constexpr Color kBackground = {4, 6, 12};

uint16_t mixColors(Color a, Color b, int step, int steps) {
    const auto channel = [&](int from, int to) {
        return static_cast<uint8_t>(from + (to - from) * step / steps);
    };
    return rgb565::pack(channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b));
}

uint16_t shadeColor(const Theme& theme, uint8_t shade) {
    if (shade < kNewborn) {
        const Color trail = {static_cast<uint8_t>(theme.old.r / 2),
                             static_cast<uint8_t>(theme.old.g / 2),
                             static_cast<uint8_t>(theme.old.b / 2)};
        return mixColors(kBackground, trail, shade, kTrailSteps);
    }
    constexpr int kYouth = 4;
    const int age = shade - kNewborn;
    if (age < kYouth) return mixColors(theme.newborn, theme.young, age, kYouth);
    return mixColors(theme.young, theme.old, age - kYouth, kAgeSteps - 1 - kYouth);
}

uint32_t fingerprint(const std::vector<uint8_t>& cells) {
    uint32_t hash = 2166136261U;
    for (const uint8_t cell : cells) hash = (hash ^ cell) * 16777619U;
    return hash;
}
}  // namespace

bool GameOfLife::draw(const Frame& frame, uint32_t elapsedMs) {
    if (cells_.empty()) {
        resize(frame.width / kCellPixels, frame.height / kCellPixels);
        populate();
    } else {
        sinceStepMs_ += elapsedMs;
        if (sinceStepMs_ < kStepMs) return false;
        // Se il disegno è in ritardo si rallenta, senza accumulare generazioni.
        sinceStepMs_ = std::min(sinceStepMs_ - kStepMs, kStepMs);
        step();
        restartIfStuck();
    }
    updateShades();
    paint(frame);
    return true;
}

void GameOfLife::resize(int columns, int rows) {
    columns_ = columns;
    rows_ = rows;
    const size_t count = static_cast<size_t>(columns * rows);
    cells_.assign(count, 0);
    next_.assign(count, 0);
    shades_.assign(count, 0);
    generation_ = 0;
}

void GameOfLife::step() {
    for (int row = 0; row < rows_; ++row) {
        const uint8_t* above = &cells_[index(0, row == 0 ? rows_ - 1 : row - 1)];
        const uint8_t* here = &cells_[index(0, row)];
        const uint8_t* below = &cells_[index(0, row == rows_ - 1 ? 0 : row + 1)];
        for (int column = 0; column < columns_; ++column) {
            const int left = column == 0 ? columns_ - 1 : column - 1;
            const int right = column == columns_ - 1 ? 0 : column + 1;
            const int neighbours = above[left] + above[column] + above[right] + here[left] +
                                   here[right] + below[left] + below[column] + below[right];
            next_[index(column, row)] = neighbours == 3 || (neighbours == 2 && here[column]);
        }
    }
    cells_.swap(next_);
    ++generation_;
}

void GameOfLife::populate() {
    for (uint8_t& cell : cells_) cell = random_.next() % 100 < kPopulationPercent;
    theme_ = static_cast<uint8_t>((theme_ + 1 + random_.next() % (kThemeCount - 1)) % kThemeCount);
    generation_ = 0;
    reference_ = fingerprint(cells_);
}

void GameOfLife::restartIfStuck() {
    const uint32_t current = fingerprint(cells_);
    if (current == reference_ || generation_ >= kMaxGenerations) {
        populate();
    } else if (generation_ % kReferenceInterval == 0) {
        reference_ = current;
    }
}

void GameOfLife::updateShades() {
    for (size_t i = 0; i < cells_.size(); ++i) {
        uint8_t& shade = shades_[i];
        if (cells_[i]) {
            shade = shade < kNewborn ? kNewborn : std::min<uint8_t>(shade + 1, kOldest);
        } else if (shade >= kNewborn) {
            shade = kTrailSteps;
        } else if (shade > 0) {
            --shade;
        }
    }
}

void GameOfLife::paint(const Frame& frame) const {
    uint16_t palette[kOldest + 1];
    for (uint8_t i = 0; i <= kOldest; ++i) palette[i] = shadeColor(kThemes[theme_], i);

    // L'ultima riga e l'ultima colonna di ogni cella restano del colore di sfondo.
    std::fill_n(frame.pixels, frame.width * frame.height, palette[0]);
    for (int row = 0; row < rows_; ++row) {
        const uint8_t* shades = &shades_[index(0, row)];
        for (int line = 0; line < kCellPixels - 1; ++line) {
            uint16_t* out = frame.pixels + (row * kCellPixels + line) * frame.width;
            for (int column = 0; column < columns_; ++column, out += kCellPixels) {
                std::fill_n(out, kCellPixels - 1, palette[shades[column]]);
            }
        }
    }
}
