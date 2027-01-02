#include "PcLink.h"

#include <ArduinoJson.h>

#include <cstdio>
#include <cstring>
#include <utility>

namespace {
/// Byte elaborati al massimo in una chiamata: durante una foto l'interfaccia non si ferma.
constexpr int kMaxBytesPerUpdate = 8192;

int readPercentOrUnknown(JsonVariantConst value) {
    if (!value.is<int>()) return kUnknown;
    const int number = value.as<int>();
    return number < 0 ? 0 : number > 100 ? 100 : number;
}

UsageWindow readWindow(JsonVariantConst value) {
    return {readPercentOrUnknown(value["pct"]), value["reset"] | ""};
}
}  // namespace

void PcLink::update(uint32_t nowMs) {
    clock_.update(nowMs);
    for (int count = 0; count < kMaxBytesPerUpdate; ++count) {
        const int byte = channel_.read();
        if (byte < 0) break;
        if (byte == '\n') {
            if (!overflow_) handleLine(nowMs);
            line_.clear();
            overflow_ = false;
        } else if (line_.size() >= kMaxLine) {
            overflow_ = true;  // Riga troppo lunga: si scarta fino al prossimo a capo.
        } else {
            line_.push_back(static_cast<char>(byte));
        }
    }

    if (connected_ && nowMs - lastMessageMs_ >= kTimeoutMs) {
        connected_ = false;
        receiver_.reset();
        cameraError_.clear();
        setTrack({});
    }
    confirmImage(nowMs);

    if (!connected_ && (!helloSent_ || nowMs - lastHelloMs_ >= kHelloIntervalMs)) {
        static constexpr char kHello[] = "{\"t\":\"hello\",\"v\":1}\n";
        channel_.write(kHello, sizeof(kHello) - 1);
        helloSent_ = true;
        lastHelloMs_ = nowMs;
    }
}

void PcLink::handleLine(uint32_t nowMs) {
    if (line_.empty() || line_.front() != '{') return;

    JsonDocument doc;
    if (deserializeJson(doc, line_)) return;
    const char* type = doc["t"] | "";

    if (std::strcmp(type, "state") == 0) {
        state_.cpu = readPercentOrUnknown(doc["cpu"]);
        state_.ram = readPercentOrUnknown(doc["ram"]);
        state_.temperature = doc["temp"] | kUnknown;
        state_.gpu = readPercentOrUnknown(doc["gpu"]);
        state_.gpuTemperature = doc["gputemp"] | kUnknown;
        state_.volume = readPercentOrUnknown(doc["vol"]);
        state_.brightness = readPercentOrUnknown(doc["bri"]);
        state_.mute = doc["mute"] | false;
        state_.mouse = doc["drag"] | false;
        state_.camera = doc["camera"] | false;
        ++stateRevision_;
    } else if (std::strcmp(type, "apps") == 0) {
        apps_.clear();
        for (JsonVariantConst name : doc["names"].as<JsonArrayConst>()) {
            if (apps_.size() == kMaxApps) break;
            apps_.push_back({name | "", AppKind::Program});
        }
        // Una lettera per pulsante: k per i tasti, a per le azioni.
        const char* kinds = doc["kinds"] | "";
        for (size_t i = 0; i < apps_.size() && kinds[i]; ++i) {
            if (kinds[i] == 'k') apps_[i].kind = AppKind::Keys;
            if (kinds[i] == 'a') apps_[i].kind = AppKind::Action;
        }
        ++appsRevision_;
    } else if (std::strcmp(type, "claude") == 0) {
        claude_.error = doc["error"] | "";
        claude_.session = readWindow(doc["session"]);
        claude_.week = readWindow(doc["week"]);
        ++claudeRevision_;
    } else if (std::strcmp(type, "time") == 0) {
        clock_.set(doc["v"] | int64_t{0}, nowMs);
    } else if (std::strcmp(type, "track") == 0) {
        setTrack({doc["playing"].is<bool>(), doc["playing"] | false, doc["title"] | "",
                  doc["artist"] | ""});
    } else if (std::strcmp(type, "alert") == 0) {
        const char* kind = doc["v"] | "";
        if (std::strcmp(kind, "permission") == 0) {
            alert_.kind = AlertKind::Permission;
        } else if (std::strcmp(kind, "question") == 0) {
            alert_.kind = AlertKind::Question;
        } else if (std::strcmp(kind, "done") == 0) {
            alert_.kind = AlertKind::Done;
        } else {
            return;
        }
        alert_.folder = doc["folder"] | "";
        ++alertRevision_;
    } else if (std::strcmp(type, "error") == 0) {
        error_ = doc["text"] | "";
        ++errorRevision_;
    } else if (std::strcmp(type, "camera") == 0) {
        cameraError_ = doc["error"] | "";
    } else if (std::strcmp(type, "image") == 0) {
        const int id = doc["id"] | 0;
        if (!receiver_.receiving() || id != receiver_.id()) confirmed_ = 0;
        receiver_.begin(id, doc["size"] | size_t{0}, doc["photo"] | "",
                        doc["cover"] | false);
        confirmMs_ = nowMs;
    } else if (std::strcmp(type, "data") == 0) {
        receiver_.add(doc["id"] | 0, doc["at"] | size_t{0}, doc["v"] | "");
        confirmImage(nowMs);
    } else {
        return;
    }
    connected_ = true;
    lastMessageMs_ = nowMs;
}

bool PcLink::setVolume(int percent) { return sendValue("volume", percent); }

bool PcLink::setBrightness(int percent) { return sendValue("brightness", percent); }

bool PcLink::launch(size_t index) { return sendValue("launch", static_cast<int>(index)); }

bool PcLink::pressMedia(MediaKey key) {
    static constexpr const char* kNames[] = {"previous", "playpause", "next"};
    char text[40];
    return send(text, std::snprintf(text, sizeof(text), "{\"t\":\"media\",\"v\":\"%s\"}\n",
                                    kNames[static_cast<size_t>(key)]));
}

bool PcLink::moveMouse(int x, int y) {
    char text[48];
    return send(text,
                std::snprintf(text, sizeof(text), "{\"t\":\"move\",\"x\":%d,\"y\":%d}\n", x, y));
}

bool PcLink::pressMouse(MouseButton button, bool down) {
    char text[56];
    return send(text, std::snprintf(text, sizeof(text),
                                    "{\"t\":\"button\",\"v\":\"%s\",\"down\":%s}\n",
                                    button == MouseButton::Left ? "left" : "right",
                                    down ? "true" : "false"));
}

bool PcLink::scrollMouse(int amount) { return sendValue("scroll", amount); }

void PcLink::confirmImage(uint32_t nowMs) {
    if (!receiver_.receiving() || receiver_.received() == 0) return;
    const bool enough =
        receiver_.complete() || receiver_.received() - confirmed_ >= kConfirmBytes;
    if (!enough && nowMs - confirmMs_ < kConfirmRetryMs) return;
    char text[64];
    const int length =
        std::snprintf(text, sizeof(text), "{\"t\":\"got\",\"id\":%d,\"v\":%u}\n", receiver_.id(),
                      static_cast<unsigned>(receiver_.received()));
    // Se il canale è pieno si riprova alla prossima chiamata.
    if (!channel_.write(text, static_cast<size_t>(length))) return;
    confirmed_ = receiver_.received();
    confirmMs_ = nowMs;
    if (!receiver_.complete()) return;
    std::unique_ptr<PcImage> image = receiver_.take();
    if (image->cover) {
        setCover(std::move(image));
    } else {
        (image->name.empty() ? preview_ : photo_) = std::move(image);
    }
}

void PcLink::setTrack(PcTrack track) {
    // La copertina arriva dopo il brano a cui appartiene.
    const bool same = track.known && track.title == track_.title && track.artist == track_.artist;
    if (!same && cover_) setCover(nullptr);
    track_ = std::move(track);
    ++trackRevision_;
}

void PcLink::setCover(std::shared_ptr<const PcImage> cover) {
    cover_ = std::move(cover);
    ++coverRevision_;
}

bool PcLink::requestCamera(int width, int height) {
    char text[56];
    return send(text, std::snprintf(text, sizeof(text),
                                    "{\"t\":\"camera\",\"v\":true,\"w\":%d,\"h\":%d}\n", width,
                                    height));
}

bool PcLink::stopCamera() {
    static constexpr char kText[] = "{\"t\":\"camera\",\"v\":false}\n";
    return send(kText, sizeof(kText) - 1);
}

bool PcLink::shoot() {
    static constexpr char kText[] = "{\"t\":\"shoot\"}\n";
    return send(kText, sizeof(kText) - 1);
}

void PcLink::clearImages() {
    receiver_.reset();
    preview_.reset();
    photo_.reset();
    cameraError_.clear();
}

bool PcLink::setMute(bool mute) {
    char text[40];
    const char* value = mute ? "true" : "false";
    return send(text, std::snprintf(text, sizeof(text), "{\"t\":\"mute\",\"v\":%s}\n", value));
}

bool PcLink::sendValue(const char* type, int value) {
    char text[48];
    return send(text,
                std::snprintf(text, sizeof(text), "{\"t\":\"%s\",\"v\":%d}\n", type, value));
}

bool PcLink::send(const char* text, int length) {
    return connected_ && channel_.write(text, static_cast<size_t>(length));
}
