#pragma once

#include <cstdint>

#include "Display.h"

/// Collega LVGL a display e touch. Restituisce false se manca memoria per i buffer.
bool lvglPortBegin(Display& display);

/// Ruota lo schermo di `quarterTurns` quarti di giro e ridimensiona l'interfaccia.
void lvglPortRotate(Display& display, uint8_t quarterTurns);
