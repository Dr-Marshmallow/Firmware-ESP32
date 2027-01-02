# Pagina per provare il firmware

La pagina <https://dr-marshmallow.github.io/Firmware-ESP32/> esegue nel browser il codice di `lib/`,
lo stesso della scheda, compilato in WebAssembly con [Emscripten](https://emscripten.org/). Cambia solo
ciò che sta sotto: al posto dei driver c'è `WebHal`, al posto del collegamento USB `WebChannel`.

## Che cosa è simulato

| Parte | Nella pagina |
|---|---|
| Schermo, tocco, LED | Disegnati nella pagina; il tasto Maiusc aggiunge un secondo dito al mouse |
| PC di PC Deck | Un desktop disegnato, con valori, limiti di Claude, brani e avvisi inventati |
| Ora | Quella del dispositivo di chi guarda; resta nella pagina |
| Webcam | Una scena disegnata, con la scritta "Webcam simulata" |
| Scheda SD | Le immagini di `test/data/sd`, in memoria fino alla chiusura della pagina |
| Microfono | Un rumore generato |
| Altoparlante | Vero: il suono esce dal dispositivo di chi guarda |
| Impostazioni, record e partite | Salvati nel browser |

A parte l'ora, la pagina non legge il computer di chi la usa; non chiede permessi e non invia dati.

## File

```text
web/main.cpp       avvio, WebHal e WebChannel
web/simulator.js   schermo, tocco, suono e PC finto
web/index.html     testo della pagina
web/style.css      aspetto
web/build.py       compilazione in web/dist
```

Il PC finto parla il [protocollo](protocollo-pc-deck.md) vero: un messaggio nuovo va aggiunto anche in
`simulator.js`.

## Compilare

Serve [emsdk](https://emscripten.org/docs/getting_started/downloads.html), nella versione indicata in
`.github/workflows/pages.yml`. La prima compilazione richiede alcuni minuti, le successive pochi
secondi.

```powershell
pio pkg install -e native
$env:EMSDK = "C:\percorso\di\emsdk"
python web/build.py
python -m http.server 8000 --directory web/dist
```

Poi apri <http://localhost:8000>. Aprire direttamente `index.html` non funziona, perché il browser non
carica WebAssembly da un file.

## Pubblicare

A ogni push su `main` il workflow **Simulatore** compila la pagina e la pubblica su GitHub Pages. In
**Settings > Pages** del repository, **Source** deve essere **GitHub Actions**.
