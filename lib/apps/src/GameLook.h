#pragma once

#include <lvgl.h>

// Colori dei giochi in ogni stile dell'interfaccia.
struct GameLook {
    /// Pezzi del Tetris, nell'ordine di Tetris::Piece: il contorno e l'interno della casella.
    struct Cell {
        uint32_t edge, inside;
    };
    bool shaded;  ///< Caselle in rilievo.
    uint32_t board, grid;
    Cell pieces[7];

    /// Prato fiorito.
    uint32_t grassEven, grassOdd, grassShade;  ///< L'ombra manca se uguale al prato.
    uint32_t ground, trampled, fieldLines;
    uint32_t numbers[8];
    uint32_t flag, pole, petals, heart;
    int32_t cellRadius;

    /// Carte del Blackjack.
    uint32_t card, cardBorder, red, black, back, backBorder;
    int32_t cardRadius, cardBorderWidth;
    bool hollowRed;  ///< Semi rossi disegnati col solo contorno.
    uint32_t win, lose, push, onResult;  ///< Fondo e testo del risultato.
};

/// Quello dello stile in uso.
const GameLook& gameLook();
