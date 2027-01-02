#include "Speaker.h"

#include <Arduino.h>

#include "Codec.h"
#include "Pins.h"

namespace {
// 20 ms in tutto: il ritardo tra il tocco e il suono non si avverte.
constexpr uint32_t kDmaBuffers = 4;
constexpr uint32_t kDmaSamples = 240;
constexpr uint32_t kTaskStackBytes = 6 * 1024;
constexpr UBaseType_t kTaskPriority = 10;
/// Silenzio prima di accendere l'amplificatore: l'uscita del codec deve stabilizzarsi, o si
/// sentirebbe un colpo.
constexpr int kSilentBlocks = 20;

constexpr codec::Register kStart[] = {
    {0x09, 0x00},  // Ingresso a 24 bit.
    {0x0D, 0x01},  // Alimentazione della parte analogica.
    {0x12, 0x00},  // Convertitore acceso.
    {0x13, 0x10},  // Uscita verso l'amplificatore.
    {0x37, 0x08},  // Niente equalizzatore.
    {0x32, 0xBF},  // Volume a 0 dB: lo regola chi genera il suono.
};
constexpr codec::Register kStop[] = {
    {0x32, 0x00}, {0x12, 0x02}, {0x0E, 0xFF}, {0x0D, 0xFA}, {0x01, 0x00}};
}  // namespace

bool Speaker::begin(AudioSource& source) {
    end();
    pinMode(pins::kAmplifierOff, OUTPUT);
    digitalWrite(pins::kAmplifierOff, HIGH);

    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.dma_desc_num = kDmaBuffers;
    channel.dma_frame_num = kDmaSamples;
    channel.auto_clear = true;  // Se i campioni tardano, silenzio invece di una ripetizione.
    if (i2s_new_channel(&channel, &channel_, nullptr) != ESP_OK) {
        channel_ = nullptr;
        return false;
    }
    const i2s_std_config_t config = codec::i2sConfig(pins::kI2sDout, I2S_GPIO_UNUSED);
    bool good = i2s_channel_init_std_mode(channel_, &config) == ESP_OK &&
                i2s_channel_enable(channel_) == ESP_OK && codec::begin() &&
                codec::writeAll(kStart);
    if (good && !stopped_) stopped_ = xSemaphoreCreateBinary();
    if (good && stopped_) {
        source_ = &source;
        playing_ = true;
        taskRunning_ = xTaskCreatePinnedToCore(
                           [](void* self) { static_cast<Speaker*>(self)->play(); }, "speaker",
                           kTaskStackBytes, this, kTaskPriority, nullptr, 0) == pdPASS;
    }
    good = taskRunning_;
    if (!good) end();
    return good;
}

void Speaker::end() {
    if (!channel_) return;
    playing_ = false;
    if (taskRunning_) xSemaphoreTake(stopped_, portMAX_DELAY);
    taskRunning_ = false;
    source_ = nullptr;
    codec::writeAll(kStop);
    i2s_channel_disable(channel_);
    i2s_del_channel(channel_);
    channel_ = nullptr;
}

void Speaker::play() {
    int16_t samples[kDmaSamples];
    int32_t output[kDmaSamples];
    for (int block = 0; playing_; ++block) {
        if (block == kSilentBlocks) digitalWrite(pins::kAmplifierOff, LOW);
        const bool silent = block < kSilentBlocks;
        if (!silent) source_->render(samples, kDmaSamples);
        for (size_t i = 0; i < kDmaSamples; ++i) {
            output[i] = silent ? 0 : static_cast<int32_t>(samples[i]) * 65536;
        }
        size_t written = 0;
        if (i2s_channel_write(channel_, output, sizeof(output), &written, 100) != ESP_OK) {
            vTaskDelay(1);  // Non deve mai occupare il core da solo.
        }
    }
    digitalWrite(pins::kAmplifierOff, HIGH);
    xSemaphoreGive(stopped_);
    vTaskDelete(nullptr);
}
