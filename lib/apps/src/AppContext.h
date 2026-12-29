#pragma once

#include "Hal.h"
#include "PcLink.h"
#include "Settings.h"

/// Servizi a disposizione delle applicazioni. I nuovi servizi comuni si aggiungono qui.
struct AppContext {
    Hal& hal;
    Settings& settings;
    PcLink& pc;
};
