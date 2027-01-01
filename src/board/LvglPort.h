#pragma once

#include <cstdint>

#include "Display.h"
#include "TouchCorrection.h"

/// Collega LVGL a display e touch. Restituisce false se manca memoria per i buffer.
bool lvglPortBegin(Display& display);

/// Correzione applicata ai punti toccati.
void lvglPortSetTouchCorrection(const TouchCorrection& correction);

/// Ruota lo schermo di `quarterTurns` quarti di giro e ridimensiona l'interfaccia.
void lvglPortRotate(Display& display, uint8_t quarterTurns);
