#pragma once

#include <cstdint>

/**
 * Piedinatura della Freenove FNK0104B (ESP32-S3, 2.8", touch capacitivo).
 * Fonte: esempi, setup TFT_eSPI e schema ufficiali Freenove, vedi docs/hardware.md.
 */
namespace pins {
// Display ILI9341 (SPI). Il reset è collegato a quello dell'ESP32.
constexpr int8_t kLcdMosi = 11;
constexpr int8_t kLcdMiso = 13;
constexpr int8_t kLcdSclk = 12;
constexpr int8_t kLcdCs = 10;
constexpr int8_t kLcdDc = 46;
constexpr int8_t kLcdBacklight = 45;

// Touch FT6336U (I2C, indirizzo 0x38). Il bus è condiviso con il codec audio ES8311.
constexpr int8_t kI2cSda = 16;
constexpr int8_t kI2cScl = 15;
constexpr int8_t kTouchReset = 18;

// Scheda microSD (SDMMC a 4 bit).
constexpr int8_t kSdClk = 38;
constexpr int8_t kSdCmd = 40;
constexpr int8_t kSdD0 = 39;
constexpr int8_t kSdD1 = 41;
constexpr int8_t kSdD2 = 48;
constexpr int8_t kSdD3 = 47;

// Codec audio ES8311 (I2S); si configura sul bus I2C del touch.
constexpr int8_t kI2sMclk = 4;
constexpr int8_t kI2sBclk = 5;
constexpr int8_t kI2sWs = 7;
constexpr int8_t kI2sDin = 6;
constexpr int8_t kI2sDout = 8;
/// Amplificatore dell'altoparlante: alto lo spegne.
constexpr uint8_t kAmplifierOff = 1;

// LED RGB WS2812, uno solo.
constexpr uint8_t kRgbLed = 42;

// Tensione della batteria, dimezzata da un partitore.
constexpr uint8_t kBatteryAdc = 9;
}  // namespace pins
