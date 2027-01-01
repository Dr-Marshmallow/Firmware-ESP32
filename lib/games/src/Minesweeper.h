#pragma once

#include <array>
#include <cstdint>
#include <random>

/**
 * Regole di Prato fiorito: si scoprono tutte le caselle senza fiori. I fiori vengono
 * piantati al primo tocco, lontano da lì, così non si perde mai subito.
 */
class Minesweeper {
public:
    static constexpr int kColumns = 8;
    static constexpr int kRows = 8;
    static constexpr int kFlowers = 10;

    enum class State : uint8_t { Ready, Playing, Won, Lost };

    explicit Minesweeper(uint32_t seed) : random_(seed) {}

    void restart();

    /// Scopre una casella. Su un numero già scoperto, con tutte le bandierine attorno,
    /// scopre le altre vicine.
    void reveal(int x, int y);

    /// Mette o toglie una bandierina.
    void toggleFlag(int x, int y);

    State state() const { return state_; }
    bool finished() const { return state_ == State::Won || state_ == State::Lost; }
    int flagsLeft() const { return kFlowers - flags_; }

    bool open(int x, int y) const { return at(x, y).open; }
    bool flagged(int x, int y) const { return at(x, y).flag; }
    bool flower(int x, int y) const { return at(x, y).flower; }
    int neighbours(int x, int y) const;  ///< Fiori nelle otto caselle vicine.

private:
    struct Cell {
        bool flower, open, flag;
    };

    static bool inside(int x, int y) { return x >= 0 && x < kColumns && y >= 0 && y < kRows; }
    const Cell& at(int x, int y) const { return cells_[static_cast<size_t>(y * kColumns + x)]; }
    Cell& at(int x, int y) { return cells_[static_cast<size_t>(y * kColumns + x)]; }

    void plant(int safeX, int safeY);
    void uncover(int x, int y);

    std::array<Cell, static_cast<size_t>(kColumns * kRows)> cells_{};
    std::minstd_rand random_;
    State state_ = State::Ready;
    int flags_ = 0;
    int opened_ = 0;
};
