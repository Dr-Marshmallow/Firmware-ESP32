#include "Microphone.h"

#include <Arduino.h>

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "Hal.h"
#include "Pins.h"

namespace {
constexpr int kI2cPort = 0;
constexpr int kCodecAddress = 0x18;
constexpr uint32_t kI2cHz = 400000;

// Circa 170 ms di campioni: bastano anche quando l'interfaccia è occupata a disegnare.
constexpr uint32_t kDmaBuffers = 17;
constexpr uint32_t kDmaSamples = 480;

struct Register {
    uint8_t address, value;
};

// Dalla scheda tecnica dell'ES8311 e dal driver Espressif (Apache 2.0) usato da Freenove.
// Orologio MCLK = 256 volte la frequenza di campionamento, dati I2S a 24 bit.
constexpr Register kStart[] = {
    {0x00, 0x80},  // Acceso, l'orologio arriva dall'ESP32.
    {0x01, 0x3F},  // Tutti gli orologi interni, da MCLK.
    {0x02, 0x00}, {0x03, 0x10}, {0x04, 0x10}, {0x05, 0x00},
    {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xFF},
    {0x0A, 0x00},  // Uscita a 24 bit.
    {0x0D, 0x01},  // Alimentazione della parte analogica.
    {0x0E, 0x02},  // Amplificatore del microfono e convertitore.
    {0x14, 0x14},  // Microfono analogico, amplificato di kMicrophoneGain.
    {0x16, 0x24},  // Scala predefinita, orologio sincronizzato.
    {0x17, 0xBF},  // Volume digitale a 0 dB.
    {0x1C, 0x6A},  // Niente equalizzatore, toglie la componente continua.
};
constexpr Register kStop[] = {{0x17, 0x00}, {0x0E, 0xFF}, {0x14, 0x00}, {0x0D, 0xFA}, {0x01, 0x00}};

bool write(const Register& item) {
    return lgfx::i2c::writeRegister8(kI2cPort, kCodecAddress, item.address, item.value, 0, kI2cHz)
        .has_value();
}

template <size_t N>
bool writeAll(const Register (&items)[N]) {
    for (const Register& item : items) {
        if (!write(item)) return false;
    }
    return true;
}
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
    i2s_std_config_t config = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(Hal::kMicrophoneRate),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,
                                                        I2S_SLOT_MODE_MONO),
        .gpio_cfg =
            {
                .mclk = static_cast<gpio_num_t>(pins::kI2sMclk),
                .bclk = static_cast<gpio_num_t>(pins::kI2sBclk),
                .ws = static_cast<gpio_num_t>(pins::kI2sWs),
                .dout = I2S_GPIO_UNUSED,
                .din = static_cast<gpio_num_t>(pins::kI2sDin),
                .invert_flags = {},
            },
    };
    // Il codec va configurato con l'orologio già attivo.
    bool good = i2s_channel_init_std_mode(channel_, &config) == ESP_OK &&
                i2s_channel_enable(channel_) == ESP_OK && write({0x00, 0x1F});
    if (good) {
        delay(20);  // Tempo del reset.
        good = write({0x00, 0x00}) && writeAll(kStart);
    }
    if (!good) end();
    return good;
}

void Microphone::end() {
    if (!channel_) return;
    writeAll(kStop);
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
