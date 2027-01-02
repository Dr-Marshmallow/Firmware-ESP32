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
| Microfono LMA2718B381 | collegato all'ES8311 |
| Amplificatore dell'altoparlante | 1 (attivo basso) |
| microSD (SDMMC) | CLK 38, CMD 40, D0 39, D1 41, D2 48, D3 47 |
| LED RGB WS2812 | 42 |
| Tensione batteria (dimezzata) | 9 |
| Tasto BOOT | 0 |
| Connettore di espansione | 2, 3, 14, 21 |

Il firmware usa display, touch, microfono, altoparlante, microSD, LED RGB e tensione della batteria.
I pin già in uso sono in `src/board/Pins.h`.

Note:

- Il pannello IPS richiede l'inversione dei colori.
- Il touch risponde solo circa 300 ms dopo il reset.
- L'ES8311 si configura sul bus del touch, quindi solo dal task principale (`src/board/Codec.cpp`).
- Microfono e altoparlante condividono il codec e l'I2S: si usano uno alla volta.
- La presa dell'altoparlante è a 2 poli da 1,25 mm, per un massimo di 1,5 W con 8 Ω o 2 W con 4 Ω.
  L'uscita è a ponte: nessuno dei due fili va collegato a massa o a un altro amplificatore.
- I campioni per l'altoparlante li chiede un task dedicato ogni 5 ms (`src/board/Speaker.cpp`), così
  la riproduzione non si interrompe mentre l'interfaccia disegna.
- Il livello del microfono si ricava dalla sua sensibilità, -38 dBV a 94 dB, e dall'amplificazione di
  12 dB: il massimo corrisponde a circa 120 dB (`Hal::kMicrophoneFullScale`).
- La scheda non ha un accelerometro né altri sensori di orientamento: la rotazione dello
  schermo è manuale. Se ne può collegare uno I2C al connettore di espansione.
- Le colonne del pannello sono invertite rispetto al touch. La correzione, valida per tutte e
  quattro le rotazioni, è in `src/board/Display.cpp`.
- Il punto letto può essere spostato rispetto a quello che si vuole toccare. Lo corregge la
  calibrazione nelle Impostazioni (`TouchCorrection`), salvata nella memoria permanente; i valori
  compaiono nel log con il prefisso `[touch]`.
- Il touch riconosce due dita. `Hal::touches()` le restituisce entrambe, LVGL ne usa una sola.
- La microSD usa il bus a 4 bit. Arduino legge FAT16 e FAT32, non exFAT.
- Il LED RGB riceve i dati nell'ordine verde, rosso, blu e conserva il colore anche se la scheda si
  riavvia: per questo il firmware lo imposta sempre all'avvio.
- La USB è quella integrata nell'ESP32-S3: non servono driver su Windows 10 e 11.

## USB

Il firmware usa il controller USB OTG e si presenta come `303A:4003`, con due funzioni:

| Funzione | Uso |
|---|---|
| Porta seriale | [Messaggi con il PC](protocollo-pc-deck.md) e log |
| Lettore CD di sola lettura | Unità **PC Deck** con l'installer per Windows |

Il disco è l'immagine ISO della partizione `installer`. Viene inserito se per 15 secondi dal
collegamento il programma sul PC non risponde, ed espulso appena risponde. Torna disponibile al
collegamento successivo. È un CD, e non una chiavetta, perché solo con i CD Windows propone di
aprire l'installazione.

Durante il caricamento del firmware la scheda passa al bootloader e diventa `303A:1001`, con
un'altra porta COM: PlatformIO la cerca da solo.

## Memoria flash

| Partizione | Dimensione | Contenuto |
|---|---|---|
| `nvs` | 20 KB | Impostazioni |
| `app0`, `app1` | 3 MB ciascuna | Firmware; la seconda è riservata agli aggiornamenti OTA |
| `installer` | 9,75 MB | Unità di installazione di PC Deck |
| `coredump` | 64 KB | Diagnosi dei blocchi |
