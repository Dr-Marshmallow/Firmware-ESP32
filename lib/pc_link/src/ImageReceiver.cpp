#include "ImageReceiver.h"

#include <cstring>
#include <new>

namespace {
/// Valore di un carattere base64, o -1.
int sextet(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    return c == '+' ? 62 : c == '/' ? 63 : -1;
}
}  // namespace

void ImageReceiver::begin(int id, size_t size, const char* name, bool cover) {
    if (image_ && id == id_) return;  // Ripetuta: si continua da dove si era.
    image_.reset();
    if (size == 0 || size > kMaxBytes) return;
    auto image = std::make_unique<PcImage>();
    image->data.reset(new (std::nothrow) uint8_t[size]);
    if (!image->data) return;
    image->name = name;
    image->cover = cover;
    image->size = size;
    image_ = std::move(image);
    id_ = id;
    received_ = 0;
}

void ImageReceiver::add(int id, size_t offset, const char* base64) {
    if (!image_ || id != id_ || offset != received_) return;
    size_t at = received_;
    uint32_t bits = 0;
    int count = 0;
    for (const char* c = base64; *c && *c != '='; ++c) {
        const int value = sextet(*c);
        if (value < 0) return;  // Pezzo rovinato: il PC lo ripeterà.
        bits = bits << 6 | static_cast<uint32_t>(value);
        count += 6;
        if (count < 8) continue;
        count -= 8;
        if (at >= image_->size) return;
        image_->data[at++] = static_cast<uint8_t>(bits >> count);
    }
    received_ = at;
}
