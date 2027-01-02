#include "Clock.h"

void Clock::set(int64_t localSeconds, uint32_t nowMs) {
    if (localSeconds <= 0) return;  // Messaggio non valido.
    known_ = true;
    seconds_ = localSeconds;
    updatedMs_ = nowMs;
}

void Clock::update(uint32_t nowMs) {
    const uint32_t elapsed = (nowMs - updatedMs_) / 1000;
    seconds_ += elapsed;
    updatedMs_ += elapsed * 1000;
}

LocalTime Clock::time() const {
    constexpr int64_t kDay = 24 * 60 * 60;
    const int64_t days = seconds_ / kDay;
    const auto rest = static_cast<int>(seconds_ % kDay);
    // Calendario gregoriano con gli anni che iniziano a marzo, così il 29 febbraio è l'ultimo
    // giorno. Le ere sono di 400 anni, e la prima inizia il primo marzo dell'anno 0.
    const int64_t shifted = days + 719468;
    const int64_t era = shifted / 146097;
    const auto dayOfEra = static_cast<int>(shifted % 146097);
    const int yearOfEra =
        (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365;
    const int dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100);
    const int month = (5 * dayOfYear + 2) / 153;  // 0 è marzo.

    LocalTime time{};
    time.month = month < 10 ? month + 3 : month - 9;
    time.year = static_cast<int>(era * 400) + yearOfEra + (time.month <= 2 ? 1 : 0);
    time.day = dayOfYear - (153 * month + 2) / 5 + 1;
    time.weekday = static_cast<int>((days + 3) % 7);  // Il primo gennaio 1970 era giovedì.
    time.hour = rest / 3600;
    time.minute = rest / 60 % 60;
    time.second = rest % 60;
    return time;
}
