#pragma once

#include <lvgl.h>

// Misure comuni, valide con lo schermo sia in verticale sia in orizzontale.
namespace ui {
constexpr int32_t kPadding = 10;

inline int32_t screenWidth() {
    return lv_display_get_horizontal_resolution(lv_display_get_default());
}

inline int32_t screenHeight() {
    return lv_display_get_vertical_resolution(lv_display_get_default());
}

inline bool isLandscape() {
    return screenWidth() > screenHeight();
}

/// Spazio tra i pulsanti di una griglia e dai bordi: in orizzontale è minore, così nelle
/// tre colonne c'è posto per i nomi.
inline int32_t gridGap() { return isLandscape() ? 6 : kPadding; }

/// Colonne di una griglia a tutto schermo.
inline int32_t gridColumns() { return isLandscape() ? 3 : 2; }

/// Larghezza di un pulsante in una griglia a tutto schermo: due colonne in verticale,
/// tre in orizzontale.
inline int32_t gridItemWidth() {
    const int32_t columns = gridColumns();
    return (screenWidth() - (columns + 1) * gridGap()) / columns;
}
}  // namespace ui
