#include "PhotoList.h"

#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstring>

namespace {
constexpr int kMaxDepth = 6;

bool isPhoto(const char* name) {
    const char* extension = std::strrchr(name, '.');
    if (!extension) return false;
    return strcasecmp(extension, ".jpg") == 0 || strcasecmp(extension, ".jpeg") == 0 ||
           strcasecmp(extension, ".png") == 0;
}
}  // namespace

bool PhotoList::scan(const char* root, const std::atomic<bool>& cancelled) {
    text_.clear();
    offsets_.clear();
    if (!scanFolder(root, 0, cancelled)) return false;
    std::sort(offsets_.begin(), offsets_.end(), [this](uint32_t a, uint32_t b) {
        return strcasecmp(&text_[a], &text_[b]) < 0;
    });
    return true;
}

const char* PhotoList::name(size_t index) const {
    const char* slash = std::strrchr(path(index), '/');
    return slash ? slash + 1 : path(index);
}

bool PhotoList::scanFolder(const std::string& folder, int depth,
                           const std::atomic<bool>& cancelled) {
    DIR* directory = opendir(folder.c_str());
    if (!directory) return false;
    std::vector<std::string> folders;
    while (const dirent* entry = readdir(directory)) {
        if (cancelled || offsets_.size() >= kMaxPhotos) break;
        if (entry->d_name[0] == '.') continue;  // File nascosti e copie di macOS.
        const std::string path = folder + "/" + entry->d_name;
        if (isPhoto(entry->d_name)) {
            offsets_.push_back(static_cast<uint32_t>(text_.size()));
            text_.append(path).push_back('\0');
            continue;
        }
        struct stat info;
        if (depth < kMaxDepth && stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode)) {
            folders.push_back(path);
        }
    }
    closedir(directory);
    for (const std::string& path : folders) scanFolder(path, depth + 1, cancelled);
    return true;
}
