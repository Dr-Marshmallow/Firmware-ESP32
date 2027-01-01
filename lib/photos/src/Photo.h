#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

/**
 * Foto in memoria, in formato RGB565.
 *
 * Oltre all'immagine principale contiene copie via via dimezzate: disegnarla rimpicciolita
 * partendo dalla copia giusta è più veloce e non crea sfarfallii.
 */
struct Photo {
    struct Level {
        std::unique_ptr<uint16_t[]> pixels;
        int width = 0;
        int height = 0;
    };

    std::vector<Level> levels;  ///< Dalla più grande alla più piccola.

    int width() const { return levels.empty() ? 0 : levels[0].width; }
    int height() const { return levels.empty() ? 0 : levels[0].height; }

    /// Riserva la memoria per tutte le copie. Restituisce false se non basta.
    bool allocate(int width, int height);

    /// Ricava le copie rimpicciolite dall'immagine principale.
    void buildLevels();
};
