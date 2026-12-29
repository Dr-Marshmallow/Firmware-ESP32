#pragma once

#include "Display.h"

/// Collega LVGL a display e touch. Restituisce false se manca memoria per i buffer.
bool lvglPortBegin(Display& display);
