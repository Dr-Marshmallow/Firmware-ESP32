#include "SystemInfoApp.h"

#include <cinttypes>
#include <cstdio>

#include "Skin.h"

namespace {
constexpr uint32_t kKiB = 1024;
constexpr uint32_t kMiB = 1024 * 1024;
constexpr const char* kNames[] = {"Firmware",    "Chip",         "CPU",      "Flash",
                                  "RAM libera", "PSRAM libera", "Batteria", "Attività"};
}  // namespace

void SystemInfoApp::onStart(lv_obj_t* parent) {
    lv_obj_t* facts = ui::skin().createFacts(parent);
    for (size_t i = 0; i < kFacts; ++i) facts_[i] = ui::skin().createFact(facts, kNames[i], i);
    refresh();
}

void SystemInfoApp::onTick(uint32_t nowMs) {
    if (nowMs - lastRefreshMs_ < kRefreshMs) return;
    lastRefreshMs_ = nowMs;
    refresh();
}

void SystemInfoApp::refresh() {
    const SystemStatus s = hal_.systemStatus();
    size_t index = 0;
    char text[48];
    const auto show = [&](const char* format, auto... values) {
        std::snprintf(text, sizeof(text), format, values...);
        ui::skin().showFact(facts_[index], kNames[index], text);
        ++index;
    };
    show("%s", s.firmware);
    show("%s", s.chip);
    show("%" PRIu32 " MHz", s.cpuMhz);
    show("%" PRIu32 " MB", s.flashBytes / kMiB);
    show("%" PRIu32 " / %" PRIu32 " KB", s.heapFreeBytes / kKiB, s.heapTotalBytes / kKiB);
    show("%" PRIu32 " / %" PRIu32 " KB", s.psramFreeBytes / kKiB, s.psramTotalBytes / kKiB);
    show("%" PRIu32 ".%02" PRIu32 " V", s.batteryMillivolts / 1000,
         s.batteryMillivolts % 1000 / 10);
    show("%02" PRIu32 ":%02" PRIu32 ":%02" PRIu32, s.uptimeSeconds / 3600,
         s.uptimeSeconds / 60 % 60, s.uptimeSeconds % 60);
}
