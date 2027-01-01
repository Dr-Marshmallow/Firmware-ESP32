#include "AppRegistry.h"

#include <lvgl.h>

#include "GamesApp.h"
#include "PcDeckApp.h"
#include "ScreenSaverApp.h"
#include "SdCardApp.h"
#include "SettingsApp.h"
#include "SystemInfoApp.h"

// Per aggiungere un'applicazione basta una riga qui: vedi docs/nuova-app.md.
const AppDescriptor kApps[] = {
    {"pc-deck", "PC Deck", LV_SYMBOL_KEYBOARD, makeApp<PcDeckApp>},
    {"screen-saver", "Screen saver", LV_SYMBOL_IMAGE, makeApp<ScreenSaverApp>},
    {"games", "Giochi", LV_SYMBOL_PLAY, makeApp<GamesApp>},
    {"settings", "Impostazioni", LV_SYMBOL_SETTINGS, makeApp<SettingsApp>},
    {"system-info", "Sistema", LV_SYMBOL_LIST, makeApp<SystemInfoApp>},
    {"sd-card", "SD card", LV_SYMBOL_SD_CARD, makeApp<SdCardApp>},
};
const size_t kAppCount = sizeof(kApps) / sizeof(kApps[0]);
