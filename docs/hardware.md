# Hardware

Scheda **Freenove FNK0104B**: ESP32-S3R8, 16 MB di flash, 8 MB di PSRAM, display IPS da
2,8" 240×320 con touch capacitivo. La FNK0104A è uguale ma senza touch.

Fonte: [repository Freenove](https://github.com/Freenove/Freenove_ESP32_S3_Display)
(esempi in `Tutorial_With_Touch`, setup `FNK0104AB_2.8_240x320_ILI9341.h`, schema da 2,8").
Le altre schede "CYD" hanno piedinature diverse, anche a parità di dimensioni.

| Componente | GPIO |
|---|---|
| Display ILI9341 (SPI) | MOSI 11, MISO 13, SCLK 12, CS 10, DC 46, retroilluminazione 45 |
| Touch FT6336U (I2C `0x38`) | SDA 16, SCL 15, RST 18, INT 17 |
| Codec audio ES8311 (I2C, stesso bus del touch) | SDA 16, SCL 15 |
| Audio I2S | MCK 4, BCK 5, WS 7, DIN 6, DOUT 8 |
| Amplificatore | 1 (attivo basso) |
| microSD (SDMMC) | CLK 38, CMD 40, D0 39, D1 41, D2 48, D3 47 |
| LED RGB WS2812 | 42 |
| Tensione batteria (dimezzata) | 9 |
| Tasto BOOT | 0 |
| Connettore di espansione | 2, 3, 14, 21 |

Il firmware usa per ora display, touch e tensione della batteria. I pin già in uso sono in
`src/board/Pins.h`.

Note:

- Il pannello IPS richiede l'inversione dei colori.
- Il touch risponde solo circa 300 ms dopo il reset.
- La USB è quella integrata nell'ESP32-S3 (`303A:1001`): non servono driver su Windows 10 e 11.
