#include "SystemLayer.h"

#include <cstdio>

void SystemLayer::update(uint32_t nowMs) {
    showTime();
    alerts_.update(nowMs);
    idle_.update(nowMs, alerts_.visible() || apps_.keepsAwake());
}

void SystemLayer::showTime() {
    if (!clock_.known()) return;
    const LocalTime time = clock_.time();
    const int minute = time.hour * 60 + time.minute;
    if (minute == shownMinute_) return;
    shownMinute_ = minute;
    char text[8];
    std::snprintf(text, sizeof(text), "%02d:%02d", time.hour % 24, time.minute % 60);
    shell_.showTime(text);
}
