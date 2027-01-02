#include "PhotoList.h"

#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <ctime>

namespace {
constexpr int kMaxDepth = 6;

bool isPhoto(const char* name) {
    const char* extension = std::strrchr(name, '.');
    if (!extension) return false;
    return strcasecmp(extension, ".jpg") == 0 || strcasecmp(extension, ".jpeg") == 0 ||
           strcasecmp(extension, ".png") == 0;
}

constexpr int64_t kNoDate = -1;

bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

/// Legge un numero di `digits` cifre, saltando prima un eventuale separatore.
bool readNumber(const char*& text, int digits, int low, int high, int& value) {
    const char* at = text;
    if (*at && std::strchr("-_. ", *at)) ++at;
    value = 0;
    for (int i = 0; i < digits; ++i, ++at) {
        if (!isDigit(*at)) return false;
        value = value * 10 + (*at - '0');
    }
    if (value < low || value > high) return false;
    text = at;
    return true;
}

/// Data scritta in un punto qualsiasi del nome, con o senza l'ora; kNoDate se manca.
int64_t dateInName(const char* name) {
    for (const char* start = name; *start; ++start) {
        if (!isDigit(*start) || (start != name && isDigit(start[-1]))) continue;
        const char* at = start;
        std::tm date{};
        if (!readNumber(at, 4, 1990, 2099, date.tm_year) ||
            !readNumber(at, 2, 1, 12, date.tm_mon) || !readNumber(at, 2, 1, 31, date.tm_mday)) {
            continue;
        }
        int hour = 0, minute = 0, second = 0;
        if (readNumber(at, 2, 0, 23, hour) && readNumber(at, 2, 0, 59, minute) &&
            readNumber(at, 2, 0, 59, second)) {
            date.tm_hour = hour;
            date.tm_min = minute;
            date.tm_sec = second;
        } else if (isDigit(*at)) {
            continue;  // Un numero lungo, non una data.
        }
        date.tm_year -= 1900;
        date.tm_mon -= 1;
        date.tm_isdst = -1;
        return std::mktime(&date);
    }
    return kNoDate;
}
}  // namespace

bool PhotoList::scan(const char* root, const std::atomic<bool>& cancelled) {
    text_.clear();
    photos_.clear();
    if (!scanFolder(root, 0, cancelled)) return false;
    // A parità di data, di solito il numero più alto nel nome è il più recente.
    std::sort(photos_.begin(), photos_.end(), [this](const Entry& a, const Entry& b) {
        if (a.date != b.date) return a.date > b.date;
        return strcasecmp(&text_[a.offset], &text_[b.offset]) > 0;
    });
    return true;
}

const char* PhotoList::name(size_t index) const {
    const char* slash = std::strrchr(path(index), '/');
    return slash ? slash + 1 : path(index);
}

void PhotoList::remove(size_t index) {
    photos_.erase(photos_.begin() + static_cast<std::ptrdiff_t>(index));
}

bool PhotoList::scanFolder(const std::string& folder, int depth,
                           const std::atomic<bool>& cancelled) {
    DIR* directory = opendir(folder.c_str());
    if (!directory) return false;
    std::vector<std::string> folders;
    while (const dirent* entry = readdir(directory)) {
        if (cancelled || photos_.size() >= kMaxPhotos) break;
        if (entry->d_name[0] == '.') continue;  // File nascosti e copie di macOS.
        const std::string path = folder + "/" + entry->d_name;
        if (isPhoto(entry->d_name)) {
            int64_t date = dateInName(entry->d_name);
            struct stat info;
            if (date == kNoDate && stat(path.c_str(), &info) == 0) date = info.st_mtime;
            photos_.push_back({static_cast<uint32_t>(text_.size()), date});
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
