#pragma once

#include <cstdint>

#include "Display.h"
#include "Hal.h"

/// Collega LVGL a display e touch. Restituisce false se manca memoria per i buffer.
bool lvglPortBegin(Display& display);

/// Correzione applicata ai punti toccati.
void lvglPortSetTouchCorrection(const TouchCorrection& correction);

/// Dita appoggiate all'ultima lettura, al massimo due, già corrette.
int lvglPortTouches(TouchPoint (&points)[2]);

/// Ruota lo schermo di `quarterTurns` quarti di giro e ridimensiona l'interfaccia.
void lvglPortRotate(Display& display, uint8_t quarterTurns);
