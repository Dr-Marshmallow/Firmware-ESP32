#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

/// Immagine JPG arrivata dal PC.
struct PcImage {
    std::string name;    ///< Data e ora dello scatto; vuoto per l'anteprima e la copertina.
    bool cover = false;  ///< Copertina del brano in riproduzione.
    std::unique_ptr<uint8_t[]> data;
    size_t size = 0;
};

/// Ricompone un'immagine che arriva a pezzi, in ordine.
class ImageReceiver {
public:
    static constexpr size_t kMaxBytes = 3 * 1024 * 1024;

    /// Comincia una nuova immagine; quella in corso, se diversa, si perde.
    void begin(int id, size_t size, const char* name, bool cover = false);

    /// Aggiunge un pezzo in base64. Quelli ripetuti o fuori posto si ignorano.
    void add(int id, size_t offset, const char* base64);

    int id() const { return id_; }
    size_t received() const { return received_; }
    bool receiving() const { return image_ != nullptr; }
    bool complete() const { return image_ && received_ == image_->size; }

    /// Consegna l'immagine completa.
    std::unique_ptr<PcImage> take() { return std::move(image_); }

    void reset() { image_.reset(); }

private:
    std::unique_ptr<PcImage> image_;
    int id_ = 0;
    size_t received_ = 0;
};
