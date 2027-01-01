#pragma once

#include <array>
#include <cstdint>
#include <random>

/**
 * Regole di Tetris, senza grafica: pezzi in sacchetti da sette, rotazioni con gli
 * spostamenti del sistema standard (SRS), livelli ogni dieci righe.
 */
class Tetris {
public:
    static constexpr int kColumns = 10;
    static constexpr int kRows = 20;
    static constexpr int kPieceCells = 4;
    /// Attesa prima che un pezzo appoggiato si fissi.
    static constexpr uint32_t kLockMs = 500;

    enum Piece : uint8_t { None, I, O, T, S, Z, J, L };

    struct Cell {
        int x, y;  ///< y è negativa se la casella sta sopra il bordo visibile.
    };
    using Cells = std::array<Cell, kPieceCells>;

    explicit Tetris(uint32_t seed);

    /// Ricomincia da zero.
    void restart();

    /// Fa avanzare il gioco di `elapsedMs`.
    void update(uint32_t elapsedMs);

    // Comandi: restituiscono true se il pezzo si è mosso.
    bool moveLeft() { return shift(-1); }
    bool moveRight() { return shift(1); }
    bool rotate();      ///< In senso orario.
    bool softDrop();    ///< Scende di una riga: vale un punto.
    void hardDrop();    ///< Cade fino in fondo e si fissa: due punti per riga.

    /// Casella già occupata, oppure None. Non comprende il pezzo che cade.
    Piece at(int x, int y) const { return grid_[index(x, y)]; }

    Piece piece() const { return piece_; }
    Piece next() const { return next_; }
    Cells cells() const { return cellsAt(x_, y_, turns_); }
    Cells landingCells() const;  ///< Dove finirebbe il pezzo con hardDrop().
    static Cells shape(Piece piece, int turns);

    bool over() const { return over_; }
    uint32_t score() const { return score_; }
    uint32_t lines() const { return lines_; }
    uint32_t level() const { return lines_ / 10 + 1; }

    /// Cambia a ogni modifica di ciò che si vede.
    uint32_t revision() const { return revision_; }

    /// Riempie una casella: serve a preparare le situazioni nei test.
    void setCell(int x, int y, Piece piece) { grid_[index(x, y)] = piece; }

private:
    static constexpr int kHiddenRows = 2;  ///< Sopra il bordo, dove nascono i pezzi.

    static size_t index(int x, int y) {
        return static_cast<size_t>((y + kHiddenRows) * kColumns + x);
    }

    Cells cellsAt(int x, int y, int turns) const;
    bool fits(int x, int y, int turns) const;
    bool grounded() const { return !fits(x_, y_ + 1, turns_); }
    bool shift(int dx);
    void moved();
    void lock();
    void clearLines();
    void spawn();
    Piece draw();

    std::array<Piece, static_cast<size_t>(kColumns * (kRows + kHiddenRows))> grid_;
    std::minstd_rand random_;
    std::array<Piece, 7> bag_;
    size_t bagLeft_ = 0;

    Piece piece_ = None;
    Piece next_ = None;
    int x_ = 0;
    int y_ = 0;
    int turns_ = 0;

    uint32_t fallMs_ = 0;
    uint32_t lockMs_ = 0;
    int lockResets_ = 0;
    bool over_ = false;
    uint32_t score_ = 0;
    uint32_t lines_ = 0;
    uint32_t revision_ = 0;
};
