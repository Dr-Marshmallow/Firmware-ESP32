#include <Arduino.h>
#include <lvgl.h>

#include "AppContext.h"
#include "AppManager.h"
#include "AppRegistry.h"
#include "PcLink.h"
#include "Settings.h"
#include "Shell.h"
#include "Skin.h"
#include "SystemLayer.h"
#include "board/DeviceHal.h"
#include "board/Display.h"
#include "board/InstallerDrive.h"
#include "board/LvglPort.h"
#include "board/UsbChannel.h"

// Il disegno di LVGL richiede più dello stack predefinito di 8 KB.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

namespace {
Display display;
DeviceHal hal(display);
Settings settings(hal);
UsbChannel usb;
InstallerDrive installerDrive;
PcLink pc(usb);
AppContext context{hal, settings, pc};
Shell shell;
AppManager apps(kApps, kAppCount, context, shell);
SystemLayer systemLayer(context, apps, shell);

[[noreturn]] void halt(const char* reason) {
    for (;;) {
        usbSerial.printf("[main] avvio interrotto: %s\n", reason);
        delay(2000);
    }
}
}  // namespace

void setup() {
    usb.begin();
    installerDrive.begin();
    // Identificativi Espressif per una porta seriale con unità USB.
    USB.PID(0x4003);
    USB.productName("PC Deck");
    USB.begin();
    usbSerial.printf("[main] firmware %s\n", FW_VERSION);

    if (!display.begin()) usbSerial.println("[main] il controller touch non risponde");
    if (!hal.begin()) usbSerial.println("[main] memoria permanente non disponibile");
    if (!lvglPortBegin(display)) halt("memoria insufficiente per il display");

    settings.begin();
    ui::setStyle(ui::styleFromInt(settings.style()));
    shell.begin(
        kApps, kAppCount, [](size_t index) { apps.open(index); }, [] { apps.back(); },
        [] { apps.restart(); });
}

void loop() {
    const uint32_t now = millis();
    pc.update(now);
    installerDrive.update(now, pc.connected());
    apps.update(now);
    systemLayer.update(now);
    const uint32_t nextMs = lv_timer_handler();
    delay(constrain(nextMs, 1U, 5U));
}
