#include "IdleScreen.h"

namespace {
constexpr uint32_t kMinuteMs = 60 * 1000;
}  // namespace

void IdleScreen::update(uint32_t nowMs, bool awake) {
    const Rest& rest = settings_.rest();
    if (resting_) {
        // Il tocco che risveglia chiude lo screen saver.
        if (awake || !player_.playing()) {
            wake();
        } else if (off_) {
            return;
        } else if (rest.offMinutes > 0 && nowMs - startMs_ >= rest.offMinutes * kMinuteMs) {
            off_ = true;
            settings_.setScreenOn(false);
        } else {
            player_.update(nowMs, clock_);
        }
        return;
    }

    if (rest.waitMinutes == 0 || awake) return;
    if (lv_display_get_inactive_time(nullptr) < rest.waitMinutes * kMinuteMs) {
        failed_ = false;
        return;
    }
    if (failed_) return;
    resting_ = player_.play(rest.saver, clock_);
    failed_ = !resting_;
    startMs_ = nowMs;
}

void IdleScreen::wake() {
    player_.stop();
    if (off_) settings_.setScreenOn(true);
    resting_ = off_ = false;
    lv_display_trigger_activity(nullptr);
}
