# Firmware per Freenove ESP32-S3 Display 2.8"

Firmware modulare per la scheda **Freenove FNK0104B** (ESP32-S3, display IPS 240×320 con
touch capacitivo). Una schermata principale mostra le applicazioni installate.

| App | Funzione |
|---|---|
| **PC Deck** | Volume e luminosità del PC, CPU, GPU, RAM e temperature, avvio di applicazioni, limiti di Claude |
| **Screen saver** | Acquario tropicale, caminetto e Game of Life a tutto schermo |
| **Impostazioni** | Luminosità del display della scheda |
| **Sistema** | Versione del firmware, memoria, batteria |
| **Test schermo** | Verifica di colori e tocco |

PC Deck richiede il programma per Windows in [`companion`](companion/README.md).

## Installare una versione pronta

Le versioni pubblicate sono nella pagina
[Releases](https://github.com/Dr-Marshmallow/Firmware-ESP32/releases). Scarica il file
`firmware-fnk0104b-….bin`, chiudi PC Deck e scrivilo all'indirizzo `0x0`:

```powershell
python -m pip install esptool
python -m esptool --chip esp32s3 write-flash 0x0 firmware-fnk0104b-vX.Y.Z.bin
```

Così si sostituisce tutto il contenuto della scheda, comprese le impostazioni salvate.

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
- A ogni push GitHub Actions compila il firmware ed esegue tutti i test.
- Le versioni seguono il [versionamento semantico](https://semver.org/lang/it/) e sono
  mostrate dal firmware nell'app Sistema.
- Password e chiavi non vanno mai nel repository.

I font in `lib/ui/src/fonts` si rigenerano con `lv_font_conv`: il comando è in testa a ogni file.

### Pubblicare una versione

1. In [`CHANGELOG.md`](CHANGELOG.md) rinomina "Non rilasciato" con numero e data.
2. Porta la modifica in `main`, poi crea e invia il tag:

   ```powershell
   git tag -a v1.2.0 -m "v1.2.0"
   git push origin v1.2.0
   ```

GitHub Actions ripete i test e pubblica la release con il firmware, il programma per Windows e
le note prese dal changelog. Un tag con un suffisso, come `v1.2.0-beta.1`, crea una
versione preliminare.
