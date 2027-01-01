#include "PhotoStore.h"

#include <sys/stat.h>

#include <algorithm>
#include <cstdio>

#ifdef _WIN32
#include <direct.h>
#endif

namespace {
constexpr size_t kMaxName = 40;
constexpr int kMaxCopies = 100;
constexpr size_t kBlock = 16 * 1024;

bool exists(const std::string& path) {
    struct stat info;
    return stat(path.c_str(), &info) == 0;
}

void makeFolder(const std::string& path) {
#ifdef _WIN32
    _mkdir(path.c_str());
#else
    mkdir(path.c_str(), 0777);
#endif
}

/// Il nome arriva dal PC: restano solo caratteri che non possono uscire dalla cartella.
std::string cleanName(const std::string& name) {
    std::string clean;
    for (const char c : name.substr(0, kMaxName)) {
        const bool allowed = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
                             (c >= 'a' && c <= 'z') || c == '-' || c == ' ' ||
                             (c == '.' && !clean.empty());
        clean += allowed ? c : '_';
    }
    return clean.empty() ? "foto" : clean;
}

bool write(const std::string& path, const uint8_t* data, size_t size) {
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (!file) return false;
    bool good = true;
    for (size_t at = 0; good && at < size; at += kBlock) {
        const size_t length = std::min(kBlock, size - at);
        good = std::fwrite(data + at, 1, length, file) == length;
    }
    // La scheda piena si può scoprire solo alla chiusura.
    return std::fclose(file) == 0 && good;
}
}  // namespace

std::string savePhoto(const char* root, const std::string& name, const uint8_t* data,
                      size_t size) {
    const std::string folder = std::string(root) + "/" + kCameraFolder;
    if (!exists(folder)) makeFolder(folder);

    const std::string base = cleanName(name);
    std::string chosen = base + ".jpg";
    for (int copy = 2; exists(folder + "/" + chosen); ++copy) {
        if (copy > kMaxCopies) return {};
        chosen = base + " (" + std::to_string(copy) + ").jpg";
    }
    // Con il nome provvisorio, una foto interrotta a metà non compare tra le altre.
    const std::string temporary = folder + "/foto.tmp";
    if (write(temporary, data, size) &&
        std::rename(temporary.c_str(), (folder + "/" + chosen).c_str()) == 0) {
        return chosen;
    }
    std::remove(temporary.c_str());
    return {};
}
