#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

#include "Photo.h"

enum class PhotoError {
    None,
    Unreadable,   ///< File mancante o rovinato, oppure scheda tolta.
    Unsupported,  ///< Variante del formato non gestita.
    TooLarge,
    Cancelled,
};

/**
 * Apre una foto JPG o PNG, già raddrizzata secondo l'orientamento scritto dalla fotocamera.
 *
 * Le foto grandi vengono ridotte mentre si leggono, per stare nella memoria della scheda.
 * Può richiedere qualche secondo: va chiamata fuori dal task principale. Si interrompe
 * quando `cancelled` diventa true.
 */
PhotoError decodePhoto(const char* path, Photo& photo, const std::atomic<bool>& cancelled);

/// Apre una foto JPG già in memoria.
PhotoError decodePhoto(const uint8_t* data, size_t size, Photo& photo);
