#pragma once

#include <cstddef>
#include <string>
#include <vector>

/// Messaggi con cui il PC invia un'immagine, come companion/pcdeck/transfer.py.
inline std::vector<std::string> imageMessages(int id, const std::string& data,
                                              const std::string& name = "") {
    static constexpr size_t kChunk = 720;
    static constexpr char kDigits[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const std::string number = std::to_string(id);
    std::vector<std::string> messages{"{\"t\":\"image\",\"id\":" + number +
                                      ",\"size\":" + std::to_string(data.size()) +
                                      (name.empty() ? "" : ",\"photo\":\"" + name + "\"") + "}\n"};
    for (size_t at = 0; at < data.size(); at += kChunk) {
        const std::string chunk = data.substr(at, kChunk);
        std::string text;
        for (size_t i = 0; i < chunk.size(); i += 3) {
            unsigned bits = 0;
            for (size_t k = 0; k < 3; ++k) {
                bits = bits << 8 | (i + k < chunk.size() ? static_cast<unsigned char>(chunk[i + k]) : 0U);
            }
            for (size_t k = 0; k < 4; ++k) {
                text += i + k <= chunk.size() ? kDigits[bits >> (18 - 6 * k) & 63] : '=';
            }
        }
        messages.push_back("{\"t\":\"data\",\"id\":" + number + ",\"at\":" + std::to_string(at) +
                           ",\"v\":\"" + text + "\"}\n");
    }
    return messages;
}
