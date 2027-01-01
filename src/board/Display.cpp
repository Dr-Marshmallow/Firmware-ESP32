#include "Display.h"

#include <Arduino.h>

#include "Pins.h"

namespace {
// Il vetro è montato con le colonne invertite. In LovyanGFX la rotazione 6 è quella
// normale con l'asse X ribaltato (bit MX del registro MADCTL).
constexpr uint8_t kMirrorX = 6;
}  // namespace

const uint8_t* Display::Panel::getInitCommands(uint8_t listno) const {
    // Formato: comando, numero di parametri (+ CMD_INIT_DELAY e millisecondi), parametri.
    static constexpr uint8_t kInit[] = {
        0xCF, 3,  0x00, 0xC1, 0x30,
        0xED, 4,  0x64, 0x03, 0x12, 0x81,
        0xE8, 3,  0x85, 0x00, 0x78,
        0xCB, 5,  0x39, 0x2C, 0x00, 0x34, 0x02,
        0xF7, 1,  0x20,
        0xEA, 2,  0x00, 0x00,
        0xC0, 1,  0x10,
        0xC1, 1,  0x00,
        0xC5, 2,  0x30, 0x30,
        0xC7, 1,  0xB7,
        0xB1, 2,  0x00, 0x1A,
        0xB6, 3,  0x08, 0x82, 0x27,
        0xF2, 1,  0x00,
        0x26, 1,  0x01,
        0xE0, 15, 0x0F, 0x2A, 0x28, 0x08, 0x0E, 0x08, 0x54, 0xA9,
                  0x43, 0x0A, 0x0F, 0x00, 0x00, 0x00, 0x00,
        0xE1, 15, 0x00, 0x15, 0x17, 0x07, 0x11, 0x06, 0x2B, 0x56,
                  0x3C, 0x05, 0x10, 0x0F, 0x3F, 0x3F, 0x0F,
        0x11, 0 + CMD_INIT_DELAY, 120,
        0x29, 0 + CMD_INIT_DELAY, 100,
        0xFF, 0xFF,
    };
    return listno == 0 ? kInit : nullptr;
}

Display::Display() {
    {
        auto cfg = bus_.config();
        cfg.spi_host = SPI2_HOST;
        cfg.spi_mode = 0;
        cfg.freq_write = 40000000;
        cfg.freq_read = 16000000;
        cfg.dma_channel = SPI_DMA_CH_AUTO;
        cfg.pin_sclk = pins::kLcdSclk;
        cfg.pin_mosi = pins::kLcdMosi;
        cfg.pin_miso = pins::kLcdMiso;
        cfg.pin_dc = pins::kLcdDc;
        bus_.config(cfg);
        panel_.setBus(&bus_);
    }
    {
        auto cfg = panel_.config();
        cfg.pin_cs = pins::kLcdCs;
        cfg.pin_rst = -1;
        cfg.panel_width = kWidth;
        cfg.panel_height = kHeight;
        cfg.offset_rotation = kMirrorX;
        cfg.invert = true;  // Necessario con i pannelli IPS.
        cfg.rgb_order = false;
        cfg.bus_shared = false;
        panel_.config(cfg);
    }
    {
        auto cfg = light_.config();
        cfg.pin_bl = pins::kLcdBacklight;
        cfg.freq = 5000;
        cfg.pwm_channel = 7;
        light_.config(cfg);
        panel_.setLight(&light_);
    }
    {
        auto cfg = touch_.config();
        cfg.i2c_port = 0;
        cfg.i2c_addr = 0x38;
        cfg.pin_sda = pins::kI2cSda;
        cfg.pin_scl = pins::kI2cScl;
        cfg.freq = 400000;
        // Il touch è orientato come l'immagine, non come il pannello: ribaltandolo allo
        // stesso modo LovyanGFX converte i punti in tutte e quattro le rotazioni.
        cfg.x_min = kWidth - 1;
        cfg.x_max = 0;
        cfg.y_max = kHeight - 1;
        cfg.bus_shared = false;
        // Reset gestito in begin(); lettura a intervalli, come negli esempi Freenove.
        cfg.pin_rst = -1;
        cfg.pin_int = -1;
        touch_.config(cfg);
        panel_.setTouch(&touch_);
    }
    setPanel(&panel_);
}

bool Display::begin() {
    // L'FT6336U risponde solo circa 300 ms dopo il reset. L'avvio del pannello
    // avviene nel frattempo, poi si attende il tempo restante.
    constexpr uint32_t kTouchBootMs = 300;
    pinMode(pins::kTouchReset, OUTPUT);
    digitalWrite(pins::kTouchReset, LOW);
    delay(10);
    digitalWrite(pins::kTouchReset, HIGH);
    const uint32_t resetAt = millis();

    init();
    setRotation(0);
    fillScreen(TFT_BLACK);

    const uint32_t elapsed = millis() - resetAt;
    if (elapsed < kTouchBootMs) delay(kTouchBootMs - elapsed);
    return touch_.init();
}
