#include "Tetris.h"

#include <algorithm>
#include <utility>

namespace {
/// Millisecondi per riga a ogni livello; dall'ultimo in poi la velocità non cambia.
constexpr uint32_t kFallMs[] = {1000, 793, 618, 473, 355, 262, 190, 135, 94, 64, 43, 28};
constexpr uint32_t kLineScores[] = {0, 100, 300, 500, 800};
/// Muovere un pezzo appoggiato ne ritarda il fissaggio, ma non all'infinito.
constexpr int kMaxLockResets = 15;

/// Forme appena nate, dentro un quadrato di lato `size` in cui ruotano.
struct Shape {
    int size;
    Tetris::Cells cells;
};
constexpr Shape kShapes[] = {
    {0, {}},
    {4, {{{0, 1}, {1, 1}, {2, 1}, {3, 1}}}},  // I
    {2, {{{0, 0}, {1, 0}, {0, 1}, {1, 1}}}},  // O
    {3, {{{1, 0}, {0, 1}, {1, 1}, {2, 1}}}},  // T
    {3, {{{1, 0}, {2, 0}, {0, 1}, {1, 1}}}},  // S
    {3, {{{0, 0}, {1, 0}, {1, 1}, {2, 1}}}},  // Z
    {3, {{{0, 0}, {0, 1}, {1, 1}, {2, 1}}}},  // J
    {3, {{{2, 0}, {0, 1}, {1, 1}, {2, 1}}}},  // L
};

/// Spostamenti da provare, in ordine, quando una rotazione oraria non trova posto.
constexpr int kKicks = 5;
constexpr Tetris::Cell kKicksI[4][kKicks] = {
    {{0, 0}, {-2, 0}, {1, 0}, {-2, 1}, {1, -2}},
    {{0, 0}, {-1, 0}, {2, 0}, {-1, -2}, {2, 1}},
    {{0, 0}, {2, 0}, {-1, 0}, {2, -1}, {-1, 2}},
    {{0, 0}, {1, 0}, {-2, 0}, {1, 2}, {-2, -1}},
};
constexpr Tetris::Cell kKicksOthers[4][kKicks] = {
    {{0, 0}, {-1, 0}, {-1, -1}, {0, 2}, {-1, 2}},
    {{0, 0}, {1, 0}, {1, 1}, {0, -2}, {1, -2}},
    {{0, 0}, {1, 0}, {1, -1}, {0, 2}, {1, 2}},
    {{0, 0}, {-1, 0}, {-1, 1}, {0, -2}, {-1, -2}},
};
}  // namespace

Tetris::Tetris(uint32_t seed) : random_(seed) { restart(); }

void Tetris::restart() {
    grid_.fill(None);
    bagLeft_ = 0;
    score_ = 0;
    lines_ = 0;
    over_ = false;
    next_ = draw();
    spawn();
}

void Tetris::update(uint32_t elapsedMs) {
    if (over_) return;
    if (grounded()) {
        fallMs_ = 0;
        lockMs_ += elapsedMs;
        if (lockMs_ >= kLockMs) lock();
        return;
    }
    const size_t speed = std::min<size_t>(level(), std::size(kFallMs)) - 1;
    fallMs_ += elapsedMs;
    while (fallMs_ >= kFallMs[speed] && !grounded()) {
        fallMs_ -= kFallMs[speed];
        ++y_;
        lockMs_ = 0;
        ++revision_;
    }
}

// --- Comandi -----------------------------------------------------------------------------

bool Tetris::shift(int dx) {
    if (over_ || !fits(x_ + dx, y_, turns_)) return false;
    x_ += dx;
    moved();
    return true;
}

bool Tetris::rotate() {
    if (over_ || piece_ == O) return false;
    const int turns = (turns_ + 1) & 3;
    const auto& kicks = piece_ == I ? kKicksI[turns_] : kKicksOthers[turns_];
    for (const Cell& kick : kicks) {
        if (!fits(x_ + kick.x, y_ + kick.y, turns)) continue;
        x_ += kick.x;
        y_ += kick.y;
        turns_ = turns;
        moved();
        return true;
    }
    return false;
}

bool Tetris::softDrop() {
    if (over_ || grounded()) return false;
    ++y_;
    ++score_;
    fallMs_ = 0;
    lockMs_ = 0;
    ++revision_;
    return true;
}

void Tetris::hardDrop() {
    if (over_) return;
    while (!grounded()) {
        ++y_;
        score_ += 2;
    }
    lock();
}

void Tetris::moved() {
    if (lockResets_ < kMaxLockResets) {
        ++lockResets_;
        lockMs_ = 0;
    }
    ++revision_;
}

// --- Pezzi -------------------------------------------------------------------------------

Tetris::Cells Tetris::shape(Piece piece, int turns) {
    const Shape& shape = kShapes[piece];
    Cells cells = shape.cells;
    for (int turn = 0; turn < turns; ++turn) {
        for (Cell& cell : cells) cell = {shape.size - 1 - cell.y, cell.x};
    }
    return cells;
}

Tetris::Cells Tetris::cellsAt(int x, int y, int turns) const {
    Cells cells = shape(piece_, turns);
    for (Cell& cell : cells) cell = {cell.x + x, cell.y + y};
    return cells;
}

Tetris::Cells Tetris::landingCells() const {
    int y = y_;
    while (fits(x_, y + 1, turns_)) ++y;
    return cellsAt(x_, y, turns_);
}

bool Tetris::fits(int x, int y, int turns) const {
    const Cells cells = cellsAt(x, y, turns);
    return std::all_of(cells.begin(), cells.end(), [this](const Cell& cell) {
        return cell.x >= 0 && cell.x < kColumns && cell.y >= -kHiddenRows && cell.y < kRows &&
               at(cell.x, cell.y) == None;
    });
}

void Tetris::lock() {
    const Cells fixed = cells();
    for (const Cell& cell : fixed) setCell(cell.x, cell.y, piece_);
    ++revision_;
    if (std::all_of(fixed.begin(), fixed.end(), [](const Cell& cell) { return cell.y < 0; })) {
        over_ = true;
        return;
    }
    clearLines();
    spawn();
}

void Tetris::clearLines() {
    const uint32_t before = level();
    uint32_t cleared = 0;
    for (int y = kRows - 1; y >= -kHiddenRows;) {
        const auto row = grid_.begin() + static_cast<std::ptrdiff_t>(index(0, y));
        if (std::find(row, row + kColumns, None) != row + kColumns) {
            --y;
            continue;
        }
        // Tutto ciò che sta sopra scende di una riga.
        std::move_backward(grid_.begin(), row, row + kColumns);
        std::fill_n(grid_.begin(), kColumns, None);
        ++cleared;
    }
    lines_ += cleared;
    score_ += kLineScores[cleared] * before;
}

void Tetris::spawn() {
    piece_ = next_;
    next_ = draw();
    turns_ = 0;
    x_ = (kColumns - kShapes[piece_].size) / 2;
    y_ = -kHiddenRows;
    fallMs_ = 0;
    lockMs_ = 0;
    lockResets_ = 0;
    over_ = !fits(x_, y_, turns_);
    // Si vede subito almeno una parte del pezzo.
    if (!over_ && !grounded()) ++y_;
    ++revision_;
}

Tetris::Piece Tetris::draw() {
    if (bagLeft_ == 0) {
        bag_ = {I, O, T, S, Z, J, L};
        bagLeft_ = bag_.size();
    }
    const size_t chosen = random_() % bagLeft_;
    std::swap(bag_[chosen], bag_[--bagLeft_]);
    return bag_[bagLeft_];
}
