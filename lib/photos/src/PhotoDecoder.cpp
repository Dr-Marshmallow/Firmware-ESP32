#include "PhotoDecoder.h"

#include <JPEGDEC.h>
#include <PNGdec.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#endif

namespace {
/// Circa 4 MB per la foto, più un terzo per le copie rimpicciolite.
constexpr int kMaxPixels = 2100000;
constexpr int kMaxSide = 16000;  ///< Limite dei calcoli di PhotoView.
constexpr int kMaxPngWidth = 4096;
// PNGdec controlla una riga sola, ma nel buffer ne tiene due.
static_assert(PNG_MAX_BUFFERED_PIXELS >= 2 * (kMaxPngWidth * 4 + 32),
              "PNG_MAX_BUFFERED_PIXELS va definito in platformio.ini");

struct FileCloser {
    void operator()(std::FILE* file) const { std::fclose(file); }
};
using File = std::unique_ptr<std::FILE, FileCloser>;

/// Memoria di lavoro dei decodificatori: nella RAM interna, se c'è posto, è più veloce.
template <typename T>
struct Workspace {
    Workspace() {
#ifdef ESP_PLATFORM
        memory = heap_caps_malloc_prefer(sizeof(T), 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT,
                                         MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
        memory = std::malloc(sizeof(T));
#endif
        if (memory) decoder = new (memory) T;
    }
    ~Workspace() { std::free(memory); }
    Workspace(const Workspace&) = delete;
    Workspace& operator=(const Workspace&) = delete;

    void* memory = nullptr;
    T* decoder = nullptr;
};

/// Scrive i pixel decodificati nella foto, applicando l'orientamento EXIF (da 1 a 8).
class Target {
public:
    Target(Photo& photo, const std::atomic<bool>& cancelled)
        : photo_(photo), cancelled_(cancelled) {}

    bool allocate(int width, int height, int orientation) {
        if (width > kMaxSide || height > kMaxSide) return false;
        width_ = width;
        height_ = height;
        const bool swapped = orientation >= 5 && orientation <= 8;
        if (!photo_.allocate(swapped ? height : width, swapped ? width : height)) return false;
        const int right = width - 1;
        const int bottom = height - 1;
        const int row = photo_.width();
        switch (orientation) {
            case 2: set(right, -1, row); break;
            case 3: set(bottom * row + right, -1, -row); break;
            case 4: set(bottom * row, 1, -row); break;
            case 5: set(0, row, 1); break;
            case 6: set(bottom, row, -1); break;
            case 7: set(right * row + bottom, -row, -1); break;
            case 8: set(right * row, -row, 1); break;
            default: set(0, 1, row); break;
        }
        return true;
    }

    void writeRow(int x, int y, const uint16_t* pixels, int count) {
        if (x < 0 || y < 0 || y >= height_) return;
        count = std::min(count, width_ - x);
        uint16_t* out = photo_.levels[0].pixels.get();
        int at = start_ + x * stepX_ + y * stepY_;
        for (int i = 0; i < count; ++i, at += stepX_) out[at] = pixels[i];
    }

    int width() const { return width_; }
    bool cancelled() const { return cancelled_; }

private:
    void set(int start, int stepX, int stepY) {
        start_ = start;
        stepX_ = stepX;
        stepY_ = stepY;
    }

    Photo& photo_;
    const std::atomic<bool>& cancelled_;
    int width_ = 0, height_ = 0;
    int start_ = 0, stepX_ = 1, stepY_ = 0;
};

/// Lettura da file per entrambi i decodificatori, che usano strutture quasi uguali.
template <typename Handle>
int32_t readFile(Handle* handle, uint8_t* buffer, int32_t length) {
    length = std::min(length, handle->iSize - handle->iPos);
    if (length <= 0) return 0;
    auto* file = static_cast<std::FILE*>(handle->fHandle);
    const auto read = static_cast<int32_t>(
        std::fread(buffer, 1, static_cast<size_t>(length), file));
    handle->iPos += read;
    return read;
}

template <typename Handle>
int32_t seekFile(Handle* handle, int32_t position) {
    position = std::clamp<int32_t>(position, 0, handle->iSize);
    if (std::fseek(static_cast<std::FILE*>(handle->fHandle), position, SEEK_SET) != 0) return 0;
    handle->iPos = position;
    return 1;
}

int reduced(int size, int factor) { return (size + factor - 1) / factor; }

// --- JPG ---------------------------------------------------------------------------------

int drawJpeg(JPEGDRAW* block) {
    auto* target = static_cast<Target*>(block->pUser);
    for (int row = 0; row < block->iHeight; ++row) {
        target->writeRow(block->x, block->y + row, block->pPixels + row * block->iWidth,
                         block->iWidthUsed);
    }
    return !target->cancelled();
}

/// `open` riceve il decodificatore e gli indica da dove leggere.
template <typename Open>
PhotoError decodeJpeg(Open open, Photo& photo, const std::atomic<bool>& cancelled) {
    Workspace<JPEGDEC> workspace;
    JPEGDEC* jpeg = workspace.decoder;
    if (!jpeg) return PhotoError::TooLarge;
    if (!open(*jpeg)) {
        return jpeg->getLastError() == JPEG_UNSUPPORTED_FEATURE ? PhotoError::Unsupported
                                                                : PhotoError::Unreadable;
    }

    struct Scale {
        int factor;
        int option;
    };
    static constexpr Scale kScales[] = {
        {1, 0}, {2, JPEG_SCALE_HALF}, {4, JPEG_SCALE_QUARTER}, {8, JPEG_SCALE_EIGHTH}};
    // Delle foto progressive il decodificatore legge solo la versione ridotta a un ottavo.
    const bool progressive = jpeg->getJPEGType() == JPEG_MODE_PROGRESSIVE;

    Target target(photo, cancelled);
    const Scale* chosen = nullptr;
    for (const Scale& scale : kScales) {
        if (progressive && scale.factor != 8) continue;
        const int width = reduced(jpeg->getWidth(), scale.factor);
        const int height = reduced(jpeg->getHeight(), scale.factor);
        if (width <= 0 || height <= 0 || width > kMaxPixels / height) continue;
        if (target.allocate(width, height, jpeg->getOrientation())) {
            chosen = &scale;
            break;
        }
    }
    if (!chosen) return PhotoError::TooLarge;

    jpeg->setPixelType(RGB565_LITTLE_ENDIAN);
    jpeg->setUserPointer(&target);
    const bool decoded = jpeg->decode(0, 0, chosen->option) != 0;
    if (cancelled) return PhotoError::Cancelled;
    return decoded ? PhotoError::None : PhotoError::Unreadable;
}

// --- PNG ---------------------------------------------------------------------------------

/// Riduce le righe di un numero intero di volte, con la media dei pixel.
struct PngReducer {
    struct Sum {
        uint32_t red, green, blue;
    };

    PNG* png;
    Target* target;
    int factor;
    int sourceWidth, sourceHeight;
    std::unique_ptr<uint16_t[]> line;
    std::unique_ptr<Sum[]> sums;

    void add(PNGDRAW* row) {
        png->getLineAsRGB565(row, line.get(), PNG_RGB565_LITTLE_ENDIAN, 0x000000);
        if (factor == 1) {
            target->writeRow(0, row->y, line.get(), sourceWidth);
            return;
        }
        for (int x = 0; x < sourceWidth; ++x) {
            Sum& sum = sums[x / factor];
            sum.red += line[x] >> 11;
            sum.green += line[x] >> 5 & 63;
            sum.blue += line[x] & 31;
        }
        const int rows = row->y % factor + 1;
        if (rows != factor && row->y != sourceHeight - 1) return;
        for (int x = 0; x < target->width(); ++x) {
            const uint32_t count = rows * std::min(factor, sourceWidth - x * factor);
            line[x] = static_cast<uint16_t>(sums[x].red / count << 11 |
                                            sums[x].green / count << 5 | sums[x].blue / count);
            sums[x] = {};
        }
        target->writeRow(0, row->y / factor, line.get(), target->width());
    }
};

int drawPng(PNGDRAW* row) {
    auto* reducer = static_cast<PngReducer*>(row->pUser);
    reducer->add(row);
    return !reducer->target->cancelled();
}

PhotoError decodePng(std::FILE* file, int32_t size, Photo& photo,
                     const std::atomic<bool>& cancelled) {
    Workspace<PNG> workspace;
    PNG* png = workspace.decoder;
    if (!png) return PhotoError::TooLarge;
    // PNGdec riceve il file solo attraverso la funzione di apertura, che ha come unico
    // argomento il nome: qui al suo posto passa il file già aperto con la sua dimensione.
    struct Source {
        std::FILE* file;
        int32_t size;
    } source = {file, size};
    const int error = png->open(
        reinterpret_cast<const char*>(&source),
        [](const char* name, int32_t* length) -> void* {
            const auto* opened = reinterpret_cast<const Source*>(name);
            *length = opened->size;
            return opened->file;
        },
        [](void*) {}, readFile<PNGFILE>, seekFile<PNGFILE>, drawPng);
    if (error == PNG_UNSUPPORTED_FEATURE) return PhotoError::Unsupported;
    if (error == PNG_TOO_BIG) return PhotoError::TooLarge;
    if (error != PNG_SUCCESS) return PhotoError::Unreadable;

    const int width = png->getWidth();
    const int height = png->getHeight();
    if (width <= 0 || height <= 0) return PhotoError::Unreadable;
    if (width > kMaxPngWidth) return PhotoError::TooLarge;

    Target target(photo, cancelled);
    int factor = 1;
    for (;; ++factor) {
        if (factor > 16) return PhotoError::TooLarge;
        if (reduced(width, factor) > kMaxPixels / reduced(height, factor)) continue;
        if (target.allocate(reduced(width, factor), reduced(height, factor), 1)) break;
    }
    PngReducer reducer{png, &target, factor, width, height, nullptr, nullptr};
    // Il margine serve ai formati con più pixel per byte, che completano sempre l'ultimo.
    reducer.line.reset(new (std::nothrow) uint16_t[static_cast<size_t>(width) + 16]);
    reducer.sums.reset(new (std::nothrow) PngReducer::Sum[static_cast<size_t>(target.width())]());
    if (!reducer.line || !reducer.sums) return PhotoError::TooLarge;

    const int result = png->decode(&reducer, 0);
    if (cancelled) return PhotoError::Cancelled;
    return result == PNG_SUCCESS ? PhotoError::None : PhotoError::Unreadable;
}

PhotoError finish(PhotoError error, Photo& photo) {
    if (error == PhotoError::None) {
        photo.buildLevels();
    } else {
        photo.levels.clear();
    }
    return error;
}
}  // namespace

PhotoError decodePhoto(const char* path, Photo& photo, const std::atomic<bool>& cancelled) {
    const File file(std::fopen(path, "rb"));
    if (!file) return PhotoError::Unreadable;
    // Letture più grandi, meno accessi alla scheda.
    std::setvbuf(file.get(), nullptr, _IOFBF, 8192);

    uint8_t signature[4] = {};
    if (std::fread(signature, 1, sizeof(signature), file.get()) != sizeof(signature) ||
        std::fseek(file.get(), 0, SEEK_END) != 0) {
        return PhotoError::Unreadable;
    }
    const long size = std::ftell(file.get());
    if (size <= 0 || std::fseek(file.get(), 0, SEEK_SET) != 0) return PhotoError::Unreadable;

    // Conta il contenuto: l'estensione può essere sbagliata.
    PhotoError error = PhotoError::Unsupported;
    if (signature[0] == 0xFF && signature[1] == 0xD8) {
        error = decodeJpeg(
            [&](JPEGDEC& jpeg) {
                return jpeg.open(file.get(), static_cast<int32_t>(size), nullptr,
                                 readFile<JPEGFILE>, seekFile<JPEGFILE>, drawJpeg);
            },
            photo, cancelled);
    } else if (std::memcmp(signature, "\x89PNG", 4) == 0) {
        error = decodePng(file.get(), static_cast<int32_t>(size), photo, cancelled);
    }
    return finish(error, photo);
}

PhotoError decodePhoto(const uint8_t* data, size_t size, Photo& photo) {
    static const std::atomic<bool> kNeverCancelled{false};
    return finish(decodeJpeg(
                      [&](JPEGDEC& jpeg) {
                          return jpeg.openRAM(const_cast<uint8_t*>(data), static_cast<int>(size),
                                              drawJpeg);
                      },
                      photo, kNeverCancelled),
                  photo);
}
