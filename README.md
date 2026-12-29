# Firmware per Freenove ESP32-S3 Display 2.8"

Firmware modulare per la scheda **Freenove FNK0104B** (ESP32-S3, display IPS 240×320 con
touch capacitivo). Una schermata principale mostra le applicazioni installate.

| App | Funzione |
|---|---|
| **PC Deck** | Volume e luminosità del PC, CPU, RAM e temperatura, avvio di applicazioni, limiti di Claude |
| **Screen saver** | Acquario tropicale, caminetto e Game of Life a tutto schermo |
| **Impostazioni** | Luminosità del display della scheda |
| **Sistema** | Versione del firmware, memoria, batteria |
| **Test schermo** | Verifica di colori e tocco |

PC Deck richiede il programma per Windows in [`companion`](companion/README.md).

## Compilare e caricare

Serve [PlatformIO](https://platformio.org/install), come estensione di VS Code o da riga di
comando.

```powershell
pio run                 # compila
pio run -t upload       # compila e carica sulla scheda via USB
pio device monitor      # mostra i log
pio test -e native      # esegue i test sul PC, senza scheda (serve GCC)
```

Prima di caricare chiudi il programma PC Deck, che occupa la porta USB. Se la scheda non
viene riconosciuta, tieni premuto BOOT mentre la colleghi.

## Struttura

```text
src/               avvio e driver della scheda (display, touch, USB, memoria)
lib/app_core/      ciclo di vita delle applicazioni
lib/apps/          applicazioni e loro registro
lib/ui/            schermata principale, cornice comune e font
lib/screensavers/  screen saver e loro grafica
lib/hal/           interfaccia verso l'hardware e impostazioni
lib/pc_link/       collegamento con il PC
companion/         programma per Windows
test/              test eseguiti sul PC
tools/             script di build e generatore della grafica
docs/              documentazione
```

Il codice in `lib/` non dipende dalla scheda: per questo si può provare sul PC, interfaccia
compresa.

- [Aggiungere un'applicazione](docs/nuova-app.md)
- [Aggiungere uno screen saver](docs/nuovo-screen-saver.md)
- [Hardware e piedinatura](docs/hardware.md)
- [Protocollo tra scheda e PC](docs/protocollo-pc-deck.md)

## Sviluppo

- `main` contiene solo codice che compila e supera i test. Ogni novità nasce in un ramo
  `feature/…` o `fix/…`.
- I messaggi dei commit seguono [Conventional Commits](https://www.conventionalcommits.org/it/).
- Le versioni sono tag `vX.Y.Z`, mostrati dal firmware nell'app Sistema.
- Password e chiavi non vanno mai nel repository.

I font in `lib/ui/src/fonts` si rigenerano con `lv_font_conv`: il comando è in testa a ogni file.
