#include "PcLink.h"

#include <ArduinoJson.h>

#include <cstdio>
#include <cstring>

namespace {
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
    for (int byte = channel_.read(); byte >= 0; byte = channel_.read()) {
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

    if (connected_ && nowMs - lastMessageMs_ >= kTimeoutMs) connected_ = false;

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
        ++stateRevision_;
    } else if (std::strcmp(type, "apps") == 0) {
        apps_.clear();
        for (JsonVariantConst name : doc["names"].as<JsonArrayConst>()) {
            if (apps_.size() == kMaxApps) break;
            apps_.emplace_back(name | "");
        }
        ++appsRevision_;
    } else if (std::strcmp(type, "claude") == 0) {
        claude_.error = doc["error"] | "";
        claude_.session = readWindow(doc["session"]);
        claude_.week = readWindow(doc["week"]);
        ++claudeRevision_;
    } else if (std::strcmp(type, "error") == 0) {
        error_ = doc["text"] | "";
        ++errorRevision_;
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
