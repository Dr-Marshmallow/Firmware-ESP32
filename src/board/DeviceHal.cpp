#include "DeviceHal.h"

#include <Arduino.h>

#include "LvglPort.h"
#include "Pins.h"
#include "UsbChannel.h"

bool DeviceHal::begin() { return preferences_.begin("firmware", false); }

void DeviceHal::setBrightness(uint8_t percent) {
    display_.setBrightness(static_cast<uint8_t>(percent * 255 / 100));
}

void DeviceHal::setTouchCorrection(const TouchCorrection& correction) {
    usbSerial.printf("[touch] correzione sx %d dx %d alto %d basso %d\n", correction.left,
                     correction.right, correction.top, correction.bottom);
    lvglPortSetTouchCorrection(correction);
}

void DeviceHal::setRotation(uint8_t quarterTurns) { lvglPortRotate(display_, quarterTurns); }

SystemStatus DeviceHal::systemStatus() {
    SystemStatus status{};
    status.firmware = FW_VERSION;
    status.chip = ESP.getChipModel();
    status.cpuMhz = ESP.getCpuFreqMHz();
    status.flashBytes = ESP.getFlashChipSize();
    status.heapFreeBytes = ESP.getFreeHeap();
    status.heapTotalBytes = ESP.getHeapSize();
    status.psramFreeBytes = ESP.getFreePsram();
    status.psramTotalBytes = ESP.getPsramSize();
    status.batteryMillivolts = analogReadMilliVolts(pins::kBatteryAdc) * 2;
    status.uptimeSeconds = millis() / 1000;
    return status;
}

int32_t DeviceHal::loadInt(const char* key, int32_t fallback) {
    return preferences_.getInt(key, fallback);
}

void DeviceHal::saveInt(const char* key, int32_t value) {
    if (preferences_.putInt(key, value) == 0) {
        usbSerial.printf("[hal] salvataggio di '%s' non riuscito\n", key);
    }
}
