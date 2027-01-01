#include "SystemInfoApp.h"

#include <cinttypes>
#include <cstdio>

namespace {
constexpr uint32_t kKiB = 1024;
constexpr uint32_t kMiB = 1024 * 1024;
}  // namespace

void SystemInfoApp::onStart(lv_obj_t* parent) {
    label_ = lv_label_create(parent);
    lv_obj_set_width(label_, lv_pct(100));
    lv_obj_set_style_text_line_space(label_, 4, 0);
    refresh();
}

void SystemInfoApp::onTick(uint32_t nowMs) {
    if (nowMs - lastRefreshMs_ < kRefreshMs) return;
    lastRefreshMs_ = nowMs;
    refresh();
}

void SystemInfoApp::refresh() {
    const SystemStatus s = hal_.systemStatus();
    char text[320];
    std::snprintf(text, sizeof(text),
                  "Firmware: %s\n"
                  "Chip: %s\n"
                  "CPU: %" PRIu32 " MHz\n"
                  "Flash: %" PRIu32 " MB\n"
                  "RAM libera: %" PRIu32 " / %" PRIu32 " KB\n"
                  "PSRAM libera: %" PRIu32 " / %" PRIu32 " KB\n"
                  "Batteria: %" PRIu32 ".%02" PRIu32 " V\n"
                  "Attività: %02" PRIu32 ":%02" PRIu32 ":%02" PRIu32,
                  s.firmware, s.chip, s.cpuMhz, s.flashBytes / kMiB, s.heapFreeBytes / kKiB,
                  s.heapTotalBytes / kKiB, s.psramFreeBytes / kKiB, s.psramTotalBytes / kKiB,
                  s.batteryMillivolts / 1000, s.batteryMillivolts % 1000 / 10,
                  s.uptimeSeconds / 3600, s.uptimeSeconds / 60 % 60, s.uptimeSeconds % 60);
    lv_label_set_text(label_, text);
}
