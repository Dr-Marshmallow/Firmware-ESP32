#include <Arduino.h>
#include <lvgl.h>

#include "AppContext.h"
#include "AppManager.h"
#include "AppRegistry.h"
#include "Settings.h"
#include "Shell.h"
#include "board/DeviceHal.h"
#include "board/Display.h"
#include "board/LvglPort.h"

// Il disegno di LVGL richiede più dello stack predefinito di 8 KB.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {
Display display;
DeviceHal hal(display);
Settings settings(hal);
AppContext context{hal, settings};
Shell shell;
AppManager apps(kApps, kAppCount, context, shell);

[[noreturn]] void halt(const char* reason) {
    for (;;) {
        Serial.printf("[main] avvio interrotto: %s\n", reason);
        delay(2000);
    }
}
}  // namespace

void setup() {
    Serial.begin(115200);
    // Se il PC non legge i log si perdono, invece di bloccare l'interfaccia.
    Serial.setTxTimeoutMs(0);
    Serial.printf("[main] firmware %s\n", FW_VERSION);

    if (!display.begin()) Serial.println("[main] il controller touch non risponde");
    if (!hal.begin()) Serial.println("[main] memoria permanente non disponibile");
    if (!lvglPortBegin(display)) halt("memoria insufficiente per il display");

    settings.begin();
    shell.begin(
        kApps, kAppCount, [](size_t index) { apps.open(index); }, [] { apps.close(); });
}

void loop() {
    const uint32_t now = millis();
    apps.update(now);
    const uint32_t nextMs = lv_timer_handler();
    delay(constrain(nextMs, 1U, 5U));
}
