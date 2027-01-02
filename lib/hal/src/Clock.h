#pragma once

#include <cstdint>

/// Data e ora del PC.
struct LocalTime {
    int year, month, day;
    int weekday;  ///< 0 è lunedì.
    int hour, minute, second;
};

/**
 * Orologio della scheda, che non ha una batteria propria: l'ora si conosce solo dopo averla
 * ricevuta dal PC, e da lì prosegue da sola.
 */
class Clock {
public:
    /// Imposta l'ora locale, in secondi dal 1970 senza tenere conto del fuso orario.
    void set(int64_t localSeconds, uint32_t nowMs);

    /// Fa avanzare l'orologio. Va chiamato di continuo.
    void update(uint32_t nowMs);

    bool known() const { return known_; }
    LocalTime time() const;

private:
    bool known_ = false;
    int64_t seconds_ = 0;
    uint32_t updatedMs_ = 0;  ///< Istante in cui è iniziato il secondo attuale.
};
