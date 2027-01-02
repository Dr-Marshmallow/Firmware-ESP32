#include "AppRegistry.h"

#include <lvgl.h>

#include "CameraApp.h"
#include "GamesApp.h"
#include "LedApp.h"
#include "PcDeckApp.h"
#include "PianoApp.h"
#include "ScreenSaverApp.h"
#include "SdCardApp.h"
#include "SettingsApp.h"
#include "SoundMeterApp.h"

// Per aggiungere un'applicazione basta una riga qui: vedi docs/nuova-app.md.
const AppDescriptor kApps[] = {
    {"pc-deck", "PC Deck", LV_SYMBOL_KEYBOARD, makeApp<PcDeckApp>},
    {"screen-saver", "Screen saver", LV_SYMBOL_IMAGE, makeApp<ScreenSaverApp>},
    {"games", "Giochi", LV_SYMBOL_PLAY, makeApp<GamesApp>},
    {"settings", "Impostazioni", LV_SYMBOL_SETTINGS, makeApp<SettingsApp>},
    {"led", "LED", LV_SYMBOL_TINT, makeApp<LedApp>},
    {"sd-card", "SD card", LV_SYMBOL_SD_CARD, makeApp<SdCardApp>},
    {"camera", "Fotocamera", LV_SYMBOL_EYE_OPEN, makeApp<CameraApp>},
    {"sound-meter", "Fonometro", LV_SYMBOL_VOLUME_MAX, makeApp<SoundMeterApp>},
    {"piano", "Piano", LV_SYMBOL_AUDIO, makeApp<PianoApp>},
};
const size_t kAppCount = sizeof(kApps) / sizeof(kApps[0]);
