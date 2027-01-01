#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

/// Cartella delle foto scattate, nella scheda SD.
constexpr char kCameraFolder[] = "Fotocamera";

/**
 * Salva un file JPG nella cartella delle foto scattate, creandola se manca.
 *
 * Non sostituisce mai un file esistente: aggiunge un numero al nome. Se qualcosa va storto non
 * lascia file a metà. Restituisce il nome usato, o una stringa vuota se non ci è riuscita.
 */
std::string savePhoto(const char* root, const std::string& name, const uint8_t* data, size_t size);
