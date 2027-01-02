#include "DeviceHal.h"

#include <Arduino.h>
#include <SD_MMC.h>

#include <memory>
#include <utility>

#include "LvglPort.h"
#include "Pins.h"
#include "UsbChannel.h"

namespace {
constexpr char kSdRoot[] = "/sdcard";
constexpr uint32_t kJobStackBytes = 12 * 1024;  // FatFs tiene sullo stack i nomi lunghi.
constexpr size_t kMaxJobs = 16;

/// Esegue i lavori nell'ordine di arrivo, sul core che non disegna l'interfaccia.
void runJobs(void* queue) {
    for (;;) {
        std::function<void()>* next = nullptr;
        if (xQueueReceive(static_cast<QueueHandle_t>(queue), &next, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        const std::unique_ptr<std::function<void()>> job(next);
        (*job)();
    }
}
}  // namespace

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

void DeviceHal::setLed(const Rgb& power) {
    rgbLedWriteOrdered(pins::kRgbLed, LED_COLOR_ORDER_GRB, power.red, power.green, power.blue);
}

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

bool DeviceHal::loadBytes(const char* key, void* data, size_t size) {
    return preferences_.isKey(key) && preferences_.getBytesLength(key) == size &&
           preferences_.getBytes(key, data, size) == size;
}

void DeviceHal::saveBytes(const char* key, const void* data, size_t size) {
    if (preferences_.putBytes(key, data, size) != size) {
        usbSerial.printf("[hal] salvataggio di '%s' non riuscito\n", key);
    }
}

int DeviceHal::touches(TouchPoint (&points)[2]) { return lvglPortTouches(points); }

void DeviceHal::runInBackground(std::function<void()> job) {
    if (!jobs_) {
        jobs_ = xQueueCreate(kMaxJobs, sizeof(std::function<void()>*));
        xTaskCreatePinnedToCore(runJobs, "jobs", kJobStackBytes, jobs_, 1, nullptr, 0);
    }
    auto* queued = new std::function<void()>(std::move(job));
    xQueueSend(jobs_, &queued, portMAX_DELAY);
}

const char* DeviceHal::openSdCard() {
    closeSdCard();
    SD_MMC.setPins(pins::kSdClk, pins::kSdCmd, pins::kSdD0, pins::kSdD1, pins::kSdD2, pins::kSdD3);
    // Mai formattare. Se alla velocità massima non risponde, si riprova con quella normale.
    for (const int frequency : {SDMMC_FREQ_HIGHSPEED, SDMMC_FREQ_DEFAULT}) {
        if (SD_MMC.begin(kSdRoot, false, false, frequency)) return kSdRoot;
    }
    return nullptr;
}

void DeviceHal::closeSdCard() { SD_MMC.end(); }
