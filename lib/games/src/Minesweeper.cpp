#include "Minesweeper.h"

#include <cstdlib>

void Minesweeper::restart() {
    cells_ = {};
    state_ = State::Ready;
    flags_ = 0;
    opened_ = 0;
}

void Minesweeper::plant(int safeX, int safeY) {
    for (int planted = 0; planted < kFlowers;) {
        const int place = static_cast<int>(random_() % cells_.size());
        const int x = place % kColumns;
        const int y = place / kColumns;
        if (at(x, y).flower || (std::abs(x - safeX) <= 1 && std::abs(y - safeY) <= 1)) continue;
        at(x, y).flower = true;
        ++planted;
    }
}

int Minesweeper::neighbours(int x, int y) const {
    int count = 0;
    for (int ny = y - 1; ny <= y + 1; ++ny) {
        for (int nx = x - 1; nx <= x + 1; ++nx) {
            count += inside(nx, ny) && at(nx, ny).flower && (nx != x || ny != y);
        }
    }
    return count;
}

void Minesweeper::reveal(int x, int y) {
    if (!inside(x, y) || finished() || at(x, y).flag) return;
    if (state_ == State::Ready) {
        plant(x, y);
        state_ = State::Playing;
    }
    if (!at(x, y).open) {
        uncover(x, y);
        return;
    }

    int flags = 0;
    for (int ny = y - 1; ny <= y + 1; ++ny) {
        for (int nx = x - 1; nx <= x + 1; ++nx) flags += inside(nx, ny) && at(nx, ny).flag;
    }
    if (flags == 0 || flags != neighbours(x, y)) return;
    for (int ny = y - 1; ny <= y + 1; ++ny) {
        for (int nx = x - 1; nx <= x + 1; ++nx) uncover(nx, ny);
    }
}

void Minesweeper::uncover(int x, int y) {
    if (!inside(x, y) || finished() || at(x, y).open || at(x, y).flag) return;
    at(x, y).open = true;
    if (at(x, y).flower) {
        state_ = State::Lost;
        return;
    }
    if (++opened_ == kColumns * kRows - kFlowers) {
        state_ = State::Won;
        return;
    }
    if (neighbours(x, y) > 0) return;
    // Attorno non c'è nulla: si scopre tutta la zona vuota.
    for (int ny = y - 1; ny <= y + 1; ++ny) {
        for (int nx = x - 1; nx <= x + 1; ++nx) uncover(nx, ny);
    }
}

void Minesweeper::toggleFlag(int x, int y) {
    if (!inside(x, y) || finished() || at(x, y).open) return;
    at(x, y).flag = !at(x, y).flag;
    flags_ += at(x, y).flag ? 1 : -1;
}
