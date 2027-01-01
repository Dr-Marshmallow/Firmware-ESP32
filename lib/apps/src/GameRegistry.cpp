#include "GameRegistry.h"

#include <lvgl.h>

#include "BlackjackApp.h"
#include "MinesweeperApp.h"
#include "TetrisApp.h"

// Per aggiungere un gioco basta una riga qui: vedi docs/nuovo-gioco.md.
const AppDescriptor kGames[] = {
    {"tetris", "Tetris", LV_SYMBOL_PLAY, makeApp<TetrisApp>},
    {"minesweeper", "Prato fiorito", LV_SYMBOL_PLAY, makeApp<MinesweeperApp>},
    {"blackjack", "Blackjack", LV_SYMBOL_PLAY, makeApp<BlackjackApp>},
};
const size_t kGameCount = sizeof(kGames) / sizeof(kGames[0]);
