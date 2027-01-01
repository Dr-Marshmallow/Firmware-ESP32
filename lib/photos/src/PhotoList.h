#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/// Percorsi delle foto trovate in una cartella e nelle sue sottocartelle.
class PhotoList {
public:
    static constexpr size_t kMaxPhotos = 5000;

    /// Cerca i file JPG e PNG, in ordine alfabetico. Non scrive nulla.
    /// Restituisce false se la cartella non si può leggere.
    bool scan(const char* root, const std::atomic<bool>& cancelled);

    size_t size() const { return offsets_.size(); }
    const char* path(size_t index) const { return &text_[offsets_[index]]; }

    /// Nome del file, senza cartelle.
    const char* name(size_t index) const;

private:
    bool scanFolder(const std::string& folder, int depth, const std::atomic<bool>& cancelled);

    // Un testo unico invece di tante stringhe: su ESP32 finisce nella PSRAM.
    std::string text_;
    std::vector<uint32_t> offsets_;
};
