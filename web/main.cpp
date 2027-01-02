// Firmware nel browser: le stesse app della scheda, con uno Hal simulato.
//
// La pagina (simulator.js) chiama le funzioni esportate e riceve le richieste in `board`.

#include <emscripten.h>
#include <lvgl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <iterator>
#include <random>
#include <string>
#include <utility>

#include "AppContext.h"
#include "AppManager.h"
#include "AppRegistry.h"
#include "PcLink.h"
#include "Settings.h"
#include "Shell.h"
#include "Skin.h"
#include "SystemLayer.h"

// clang-format off
EM_JS(void, jsBrightness, (int percent), { board.setBrightness(percent); })
EM_JS(void, jsRotation, (int quarterTurns), { board.setRotation(quarterTurns); })
EM_JS(void, jsLed, (int red, int green, int blue), { board.setLed(red, green, blue); })
EM_JS(void, jsSpeaker, (bool on), { board.setSpeaker(!!on); })
EM_JS(void, jsSend, (const char* data, int length), { board.receive(UTF8ToString(data, length)); })
EM_JS(bool, jsHasCard, (), { return board.hasCard(); })
EM_JS(int, jsLoadInt, (const char* key, int fallback), {
    const value = parseInt(board.load(UTF8ToString(key)), 10);
    return Number.isNaN(value) ? fallback : value;
})
EM_JS(void, jsSaveInt, (const char* key, int value), {
    board.save(UTF8ToString(key), String(value));
})
EM_JS(bool, jsLoadBytes, (const char* key, void* data, int size), {
    const text = board.load(UTF8ToString(key));
    if (!text || text.length !== size * 2) return false;
    for (let i = 0; i < size; ++i) HEAPU8[data + i] = parseInt(text.substr(i * 2, 2), 16);
    return true;
})
EM_JS(void, jsSaveBytes, (const char* key, const void* data, int size), {
    const bytes = Array.from(HEAPU8.subarray(data, data + size));
    board.save(UTF8ToString(key), bytes.map((b) => b.toString(16).padStart(2, "0")).join(""));
})
// clang-format on

namespace {
constexpr int kWidth = 240;
constexpr int kHeight = 320;
/// Dopo una pausa, per esempio con la pagina nascosta, il tempo riprende da dov'era.
constexpr uint32_t kMaxStepMs = 100;

uint16_t frame[kWidth * kHeight];
uint32_t picture[kWidth * kHeight];
bool changed = true;
uint32_t now = 0;
TouchPoint fingers[2];
int fingerCount = 0;

int screenWidth() { return lv_display_get_horizontal_resolution(lv_display_get_default()); }
int screenHeight() { return lv_display_get_vertical_resolution(lv_display_get_default()); }

/// Canale verso il PC finto, che è nella pagina.
class WebChannel : public ByteChannel {
public:
    int read() override {
        if (input_.empty()) return -1;
        const auto byte = static_cast<unsigned char>(input_.front());
        input_.pop_front();
        return byte;
    }
    bool write(const char* data, size_t length) override {
        jsSend(data, static_cast<int>(length));
        return true;
    }
    void receive(const char* text) { input_.insert(input_.end(), text, text + std::strlen(text)); }

private:
    std::deque<char> input_;
};

class WebHal : public Hal {
public:
    void setBrightness(uint8_t percent) override { jsBrightness(percent); }
    void setRotation(uint8_t quarterTurns) override {
        const bool landscape = quarterTurns & 1;
        lv_display_set_resolution(lv_display_get_default(), landscape ? kHeight : kWidth,
                                  landscape ? kWidth : kHeight);
        lv_obj_invalidate(lv_screen_active());
        jsRotation(quarterTurns);
    }
    void setTouchCorrection(const TouchCorrection& value) override { correction_ = value; }
    void setLed(const Rgb& power) override { jsLed(power.red, power.green, power.blue); }

    int touches(TouchPoint (&points)[2]) override {
        for (int i = 0; i < 2; ++i) {
            points[i] = fingers[i];
            correction_.apply(points[i].x, points[i].y, screenWidth(), screenHeight());
        }
        return fingerCount;
    }

    SystemStatus systemStatus() override {
        SystemStatus status{};
        status.firmware = FW_VERSION;
        status.chip = "Simulatore";
        status.cpuMhz = 240;
        status.flashBytes = 16 * 1024 * 1024;
        status.heapFreeBytes = 180 * 1024;
        status.heapTotalBytes = 320 * 1024;
        status.psramFreeBytes = 7900 * 1024;
        status.psramTotalBytes = 8192 * 1024;
        status.batteryMillivolts = 4100;
        status.uptimeSeconds = now / 1000;
        return status;
    }

    int32_t loadInt(const char* key, int32_t fallback) override { return jsLoadInt(key, fallback); }
    void saveInt(const char* key, int32_t value) override { jsSaveInt(key, value); }
    bool loadBytes(const char* key, void* data, size_t size) override {
        return jsLoadBytes(key, data, static_cast<int>(size));
    }
    void saveBytes(const char* key, const void* data, size_t size) override {
        jsSaveBytes(key, data, static_cast<int>(size));
    }

    void runInBackground(std::function<void()> job) override { jobs_.push_back(std::move(job)); }
    /// Un lavoro per volta, tra un disegno e l'altro.
    void runNextJob() {
        if (jobs_.empty()) return;
        const auto job = std::move(jobs_.front());
        jobs_.pop_front();
        job();
    }

    const char* openSdCard() override { return jsHasCard() ? "/sdcard" : nullptr; }
    void closeSdCard() override {}

    bool startMicrophone() override {
        microphoneMs_ = now;
        return true;
    }
    void stopMicrophone() override {}
    size_t readMicrophone(int32_t* samples, size_t count) override {
        constexpr uint32_t kPerMs = kMicrophoneRate / 1000;
        count = std::min<size_t>(count, (now - microphoneMs_) * kPerMs - microphoneRead_);
        for (size_t i = 0; i < count; ++i) samples[i] = nextNoise();
        microphoneRead_ += count;
        microphoneMs_ += microphoneRead_ / kPerMs;
        microphoneRead_ %= kPerMs;
        return count;
    }

    bool startSpeaker(AudioSource& source) override {
        speaker_ = &source;
        jsSpeaker(true);
        return true;
    }
    void stopSpeaker() override {
        speaker_ = nullptr;
        jsSpeaker(false);
    }
    AudioSource* speaker() const { return speaker_; }

private:
    /// Rumore di una stanza, con un livello che cambia ogni tanto.
    int32_t nextNoise() {
        if (noiseLeft_-- == 0) {
            noiseLeft_ = kMicrophoneRate / 2;
            const float decibels = 38 + 26 * std::pow(uniform_(random_), 2.0F);
            noiseTarget_ = std::pow(10.0F, (decibels - kMicrophoneFullScale) / 20) * 2147483648.0F;
        }
        noiseLevel_ += (noiseTarget_ - noiseLevel_) * 0.0001F;
        return static_cast<int32_t>((uniform_(random_) - 0.5F) * 3.5F * noiseLevel_);
    }

    TouchCorrection correction_;
    std::deque<std::function<void()>> jobs_;
    AudioSource* speaker_ = nullptr;
    uint32_t microphoneMs_ = 0;
    size_t microphoneRead_ = 0;
    std::minstd_rand random_;
    std::uniform_real_distribution<float> uniform_{0, 1};
    uint32_t noiseLeft_ = 0;
    float noiseTarget_ = 0, noiseLevel_ = 0;
};

WebHal hal;
Settings settings(hal);
WebChannel channel;
PcLink pc(channel);
AppContext context{hal, settings, pc};
Shell shell;
AppManager apps(kApps, kAppCount, context, shell);
SystemLayer systemLayer(context, apps, shell);
}  // namespace

extern "C" {
/// Avanza fino a `ms`. Restituisce vero se lo schermo è cambiato.
EMSCRIPTEN_KEEPALIVE bool boardTick(double ms) {
    static double last = ms;
    now += static_cast<uint32_t>(std::clamp(ms - last, 0.0, double{kMaxStepMs}));
    last = ms;
    pc.update(now);
    apps.update(now);
    systemLayer.update(now);
    lv_timer_handler();
    hal.runNextJob();
    if (!changed) return false;
    changed = false;
    for (size_t i = 0; i < std::size(frame); ++i) {
        const uint32_t p = frame[i];
        const uint32_t red = (p >> 11) * 255 / 31;
        const uint32_t green = (p >> 5 & 63) * 255 / 63;
        const uint32_t blue = (p & 31) * 255 / 31;
        picture[i] = 0xFF000000 | blue << 16 | green << 8 | red;
    }
    return true;
}

/// Pixel RGBA dell'intero schermo.
EMSCRIPTEN_KEEPALIVE const uint32_t* boardPicture() { return picture; }

EMSCRIPTEN_KEEPALIVE void boardTouch(int count, int x1, int y1, int x2, int y2) {
    fingerCount = count;
    if (count == 0) return;  // Come sulla scheda, resta l'ultima posizione.
    fingers[0] = {x1, y1};
    fingers[1] = {x2, y2};
}

/// Testo in arrivo dal PC.
EMSCRIPTEN_KEEPALIVE void boardReceive(const char* text) { channel.receive(text); }

/// Campioni per l'altoparlante.
EMSCRIPTEN_KEEPALIVE const int16_t* boardAudio(int count) {
    static int16_t samples[4096];
    std::fill(std::begin(samples), std::end(samples), int16_t{0});
    if (hal.speaker()) hal.speaker()->render(samples, std::clamp(count, 0, 4096));
    return samples;
}
}

int main() {
    lv_init();
    lv_tick_set_cb([] { return now; });
    lv_log_register_print_cb([](lv_log_level_t, const char* message) { std::puts(message); });

    lv_display_t* display = lv_display_create(kWidth, kHeight);
    lv_display_set_flush_cb(display, [](lv_display_t* d, const lv_area_t*, uint8_t*) {
        changed = true;
        lv_display_flush_ready(d);
    });
    lv_display_set_buffers(display, frame, nullptr, sizeof(frame), LV_DISPLAY_RENDER_MODE_DIRECT);

    lv_indev_t* indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, [](lv_indev_t*, lv_indev_data_t* data) {
        TouchPoint points[2];
        const int count = hal.touches(points);
        data->point = {points[0].x, points[0].y};
        data->state = count > 0 ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    });

    settings.begin();
    ui::setStyle(ui::styleFromInt(settings.style()));
    shell.begin(
        kApps, kAppCount, [](size_t index) { apps.open(index); }, [] { apps.back(); },
        [] { apps.restart(); });
}
