#include "ScreenSaverRegistry.h"

#include "Aquarium.h"
#include "Fireplace.h"
#include "GameOfLife.h"

// Per aggiungere uno screen saver basta una riga qui: vedi docs/nuovo-screen-saver.md.
const ScreenSaverDescriptor kScreenSavers[] = {
    {"Acquario", makeScreenSaver<Aquarium>},
    {"Caminetto", makeScreenSaver<Fireplace>},
    {"Game of Life", makeScreenSaver<GameOfLife>},
};
const size_t kScreenSaverCount = sizeof(kScreenSavers) / sizeof(kScreenSavers[0]);
