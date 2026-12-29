#pragma once

#include <vector>

#include "Random.h"
#include "ScreenSaver.h"

/**
 * Il gioco della vita di Conway su un piano senza bordi: ciò che esce da un lato
 * rientra da quello opposto.
 *
 * Le cellule cambiano colore con l'età e lasciano una scia quando muoiono. Se la
 * popolazione si estingue o ripete sempre le stesse forme, ne nasce una nuova.
 */
class GameOfLife : public ScreenSaver {
public:
    static constexpr int kCellPixels = 4;
    static constexpr uint32_t kStepMs = 100;

    explicit GameOfLife(uint32_t seed) : random_(seed) {}

    bool draw(const Frame& frame, uint32_t elapsedMs) override;

    /// Prepara un piano vuoto.
    void resize(int columns, int rows);

    /// Passa alla generazione successiva.
    void step();

    bool alive(int column, int row) const { return cells_[index(column, row)] != 0; }
    void setAlive(int column, int row, bool alive) { cells_[index(column, row)] = alive; }
    uint32_t generation() const { return generation_; }

private:
    size_t index(int column, int row) const { return static_cast<size_t>(row * columns_ + column); }
    void populate();
    void restartIfStuck();
    void updateShades();
    void paint(const Frame& frame) const;

    Random random_;
    int columns_ = 0;
    int rows_ = 0;
    std::vector<uint8_t> cells_;   ///< 1 se la cellula è viva.
    std::vector<uint8_t> next_;    ///< Generazione in costruzione.
    std::vector<uint8_t> shades_;  ///< Posizione nella tavolozza: età oppure scia.
    uint32_t sinceStepMs_ = 0;
    uint32_t generation_ = 0;
    uint32_t reference_ = 0;  ///< Impronta di una generazione passata.
    uint8_t theme_ = 0;
};
