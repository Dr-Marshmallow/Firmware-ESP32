#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/**
 * Percorsi delle foto trovate in una cartella e nelle sue sottocartelle, dalla più recente.
 *
 * Vale la data scritta nel nome, come `2027-01-02 10.30.00` o `IMG_20270102_103000`: la scheda
 * non ha un orologio, quindi le foto che scatta non hanno una data affidabile. Negli altri casi
 * vale la data di modifica del file.
 */
class PhotoList {
public:
    static constexpr size_t kMaxPhotos = 5000;

    /// Cerca i file JPG e PNG, senza modificare nulla.
    /// Restituisce false se la cartella non si può leggere.
    bool scan(const char* root, const std::atomic<bool>& cancelled);

    size_t size() const { return photos_.size(); }
    const char* path(size_t index) const { return &text_[photos_[index].offset]; }

    /// Nome del file, senza cartelle.
    const char* name(size_t index) const;

    /// Toglie una foto dall'elenco. Il file resta dov'è.
    void remove(size_t index);

private:
    struct Entry {
        uint32_t offset;  ///< Inizio del percorso in `text_`.
        int64_t date;
    };

    bool scanFolder(const std::string& folder, int depth, const std::atomic<bool>& cancelled);

    // Un testo unico invece di tante stringhe: su ESP32 finisce nella PSRAM.
    std::string text_;
    std::vector<Entry> photos_;
};
