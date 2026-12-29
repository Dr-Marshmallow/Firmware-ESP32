#include "AppRegistry.h"

#include <lvgl.h>

#include "DisplayTestApp.h"
#include "SettingsApp.h"
#include "SystemInfoApp.h"

// Per aggiungere un'applicazione basta una riga qui: vedi docs/nuova-app.md.
const AppDescriptor kApps[] = {
    {"settings", "Impostazioni", LV_SYMBOL_SETTINGS, makeApp<SettingsApp>},
    {"system-info", "Sistema", LV_SYMBOL_LIST, makeApp<SystemInfoApp>},
    {"display-test", "Test schermo", LV_SYMBOL_EYE_OPEN, makeApp<DisplayTestApp>},
};
const size_t kAppCount = sizeof(kApps) / sizeof(kApps[0]);
