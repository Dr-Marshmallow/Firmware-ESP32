#include "Microphone.h"

#include <Arduino.h>

#include "Codec.h"
#include "Pins.h"

namespace {
// Circa 170 ms di campioni: bastano anche quando l'interfaccia è occupata a disegnare.
constexpr uint32_t kDmaBuffers = 17;
constexpr uint32_t kDmaSamples = 480;

constexpr codec::Register kStart[] = {
    {0x0A, 0x00},  // Uscita a 24 bit.
    {0x0D, 0x01},  // Alimentazione della parte analogica.
    {0x0E, 0x02},  // Amplificatore del microfono e convertitore.
    {0x14, 0x14},  // Microfono analogico, amplificato di kMicrophoneGain.
    {0x16, 0x24},  // Scala predefinita, orologio sincronizzato.
    {0x17, 0xBF},  // Volume digitale a 0 dB.
    {0x1C, 0x6A},  // Niente equalizzatore, toglie la componente continua.
};
constexpr codec::Register kStop[] = {
    {0x17, 0x00}, {0x0E, 0xFF}, {0x14, 0x00}, {0x0D, 0xFA}, {0x01, 0x00}};
}  // namespace

bool Microphone::begin() {
    end();
    // L'altoparlante non serve: spento non aggiunge fruscii.
    pinMode(pins::kAmplifierOff, OUTPUT);
    digitalWrite(pins::kAmplifierOff, HIGH);

    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.dma_desc_num = kDmaBuffers;
    channel.dma_frame_num = kDmaSamples;
    if (i2s_new_channel(&channel, nullptr, &channel_) != ESP_OK) {
        channel_ = nullptr;
        return false;
    }
    const i2s_std_config_t config = codec::i2sConfig(I2S_GPIO_UNUSED, pins::kI2sDin);
    // Il codec va configurato con l'orologio già attivo.
    const bool good = i2s_channel_init_std_mode(channel_, &config) == ESP_OK &&
                      i2s_channel_enable(channel_) == ESP_OK && codec::begin() &&
                      codec::writeAll(kStart);
    if (!good) end();
    return good;
}

void Microphone::end() {
    if (!channel_) return;
    codec::writeAll(kStop);
    i2s_channel_disable(channel_);
    i2s_del_channel(channel_);
    channel_ = nullptr;
}

size_t Microphone::read(int32_t* samples, size_t count) {
    if (!channel_) return 0;
    size_t bytes = 0;
    i2s_channel_read(channel_, samples, count * sizeof(int32_t), &bytes, 0);
    return bytes / sizeof(int32_t);
}
