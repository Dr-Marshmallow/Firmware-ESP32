# Componenti di terze parti

Il progetto è distribuito con licenza [MIT](../LICENSE). Questi componenti mantengono la propria
licenza, il cui testo è in questa cartella.

## Nel repository

| Componente | Dove | Licenza |
|---|---|---|
| [Montserrat](https://github.com/JulietaUla/Montserrat) | `lib/ui/src/fonts`, lettere accentate convertite per LVGL | [SIL OFL 1.1](Montserrat.txt) |
| [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) | `src/board/Display.cpp`, sequenza di avvio del display | [BSD](TFT_eSPI.txt) |

Immagini, icone del programma e grafica degli screen saver sono generate dagli script in `tools`. Le foto in `test/data` sono disegnate per i test.

## Nel firmware compilato

| Componente | Licenza |
|---|---|
| [LVGL](https://github.com/lvgl/lvgl) | [MIT](LVGL.txt) |
| Montserrat e [Font Awesome](https://fontawesome.com), nei font di LVGL | SIL OFL 1.1: [Montserrat](Montserrat.txt), [Font Awesome](FontAwesome.txt) |
| [LovyanGFX](https://github.com/lovyan03/LovyanGFX) | [BSD e MIT](LovyanGFX.txt) |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) | [MIT](ArduinoJson.txt) |
| [JPEGDEC](https://github.com/bitbank2/JPEGDEC) | [Apache 2.0](JPEGDEC.txt) |
| [PNGdec](https://github.com/bitbank2/PNGdec), con una versione modificata di [zlib](https://zlib.net) | [Apache 2.0](PNGdec.txt) e [zlib](zlib.txt) |
| [Arduino per ESP32](https://github.com/espressif/arduino-esp32) | [LGPL 2.1](Arduino-ESP32.md) |
| [ESP-IDF](https://github.com/espressif/esp-idf) | [Apache 2.0](ESP-IDF.txt) |
| [TinyUSB](https://github.com/hathach/tinyusb) | [MIT](TinyUSB.txt) |

## Nel programma per Windows

| Componente | Licenza |
|---|---|
| [Python](https://www.python.org) | [PSF](Python.txt) |
| [comtypes](https://github.com/enthought/comtypes) | [MIT](comtypes.txt) |
| [psutil](https://github.com/giampaolo/psutil) | [BSD](psutil.txt) |
| [pycaw](https://github.com/AndreMiras/pycaw) | [MIT](pycaw.txt) |
| [pySerial](https://github.com/pyserial/pyserial) | [BSD](pyserial.txt) |
| [PyWinRT](https://github.com/pywinrt/pywinrt) | [MIT](pywinrt.txt) |
| [PyInstaller](https://pyinstaller.org), avvio dell'eseguibile | [GPL 2 con eccezione](PyInstaller.txt) che ammette programmi con altre licenze |
