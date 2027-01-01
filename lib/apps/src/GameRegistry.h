#pragma once

#include <cstddef>

#include "App.h"

/// Giochi installati, nell'ordine in cui appaiono nell'elenco.
///
/// Un gioco è un'App che può ricevere più volte onStart(): dopo una rotazione dello schermo
/// deve ridisegnarsi senza perdere la partita.
extern const AppDescriptor kGames[];
extern const size_t kGameCount;
