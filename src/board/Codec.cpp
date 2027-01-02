#include "Codec.h"

#include <Arduino.h>

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include "Hal.h"
#include "Pins.h"

namespace {
constexpr int kI2cPort = 0;
constexpr int kCodecAddress = 0x18;
constexpr uint32_t kI2cHz = 400000;

// Dalla scheda tecnica dell'ES8311 e dal driver Espressif (Apache 2.0) usato da Freenove.
// Orologio MCLK = 256 volte la frequenza di campionamento.
constexpr codec::Register kClocks[] = {
    {0x00, 0x80},  // Acceso, l'orologio arriva dall'ESP32.
    {0x01, 0x3F},  // Tutti gli orologi interni, da MCLK.
    {0x02, 0x00}, {0x03, 0x10}, {0x04, 0x10}, {0x05, 0x00},
    {0x06, 0x03}, {0x07, 0x00}, {0x08, 0xFF},
};
}  // namespace

bool codec::write(const Register& item) {
    return lgfx::i2c::writeRegister8(kI2cPort, kCodecAddress, item.address, item.value, 0, kI2cHz)
        .has_value();
}

i2s_std_config_t codec::i2sConfig(int dataOut, int dataIn) {
    static_assert(Hal::kMicrophoneRate == Hal::kSpeakerRate);
    return {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(Hal::kSpeakerRate),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,
                                                        I2S_SLOT_MODE_MONO),
        .gpio_cfg =
            {
                .mclk = static_cast<gpio_num_t>(pins::kI2sMclk),
                .bclk = static_cast<gpio_num_t>(pins::kI2sBclk),
                .ws = static_cast<gpio_num_t>(pins::kI2sWs),
                .dout = static_cast<gpio_num_t>(dataOut),
                .din = static_cast<gpio_num_t>(dataIn),
                .invert_flags = {},
            },
    };
}

bool codec::begin() {
    if (!write({0x00, 0x1F})) return false;
    delay(20);  // Tempo del reset.
    return write({0x00, 0x00}) && writeAll(kClocks);
}
