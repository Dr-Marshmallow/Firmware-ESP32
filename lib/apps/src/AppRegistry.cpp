#include "AppRegistry.h"

#include <lvgl.h>

#include "DisplayTestApp.h"
#include "PcDeckApp.h"
#include "ScreenSaverApp.h"
#include "SettingsApp.h"
#include "SystemInfoApp.h"

// Per aggiungere un'applicazione basta una riga qui: vedi docs/nuova-app.md.
const AppDescriptor kApps[] = {
    {"pc-deck", "PC Deck", LV_SYMBOL_KEYBOARD, makeApp<PcDeckApp>},
    {"screen-saver", "Screen saver", LV_SYMBOL_IMAGE, makeApp<ScreenSaverApp>},
    {"settings", "Impostazioni", LV_SYMBOL_SETTINGS, makeApp<SettingsApp>},
    {"system-info", "Sistema", LV_SYMBOL_LIST, makeApp<SystemInfoApp>},
    {"display-test", "Test schermo", LV_SYMBOL_EYE_OPEN, makeApp<DisplayTestApp>},
};
const size_t kAppCount = sizeof(kApps) / sizeof(kApps[0]);
