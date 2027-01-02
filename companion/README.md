# PC Deck per Windows

Programma che collega il PC alle app **PC Deck** e **Fotocamera** della scheda, via USB. Richiede Windows 10
o 11.

## Installazione

Apri `Installa-PC-Deck.exe` e conferma. Lo trovi in due posti:

- nell'unità **PC Deck**, che la scheda mostra circa 15 secondi dopo il collegamento a un PC su
  cui il programma non è in funzione;
- nella pagina [Releases](https://github.com/Dr-Marshmallow/Firmware-ESP32/releases).

Si installa solo per l'utente corrente, senza diritti di amministratore, in
`%LOCALAPPDATA%\Programs\PC Deck`. Aprire un installer più recente aggiorna il programma. Per
rimuoverlo usa *Impostazioni > App* di Windows.

Il file non ha una firma digitale: se lo scarichi da Internet, Windows può chiedere
un'ulteriore conferma.

## Uso

Il programma non ha finestre, ma un'icona accanto all'orologio, colorata quando la scheda è
collegata e grigia quando non lo è. Windows può nasconderla sotto la freccia `^`. Con un clic si
apre il menu:

| Voce | Effetto |
|---|---|
| **Disattiva** / **Riattiva** | Sospende il collegamento e libera la porta USB, senza chiudere il programma |
| **Scegli le applicazioni...** | Apre `config.toml` |
| **Avvia con Windows** | Attiva o disattiva l'avvio automatico all'accesso. È un'attività pianificata di Windows, di nome `PC Deck`: non compare tra le app di avvio di Gestione attività |
| **Chiudi** | Chiude il programma; si riapre dal menu Start |

## Applicazioni da avviare

L'elenco è in `config.toml`, creato al primo avvio in `%LOCALAPPDATA%\PC Deck` insieme al
registro `pcdeck.log`. La scheda si aggiorna appena salvi. Il file resta sul tuo PC.

Le applicazioni si aprono in primo piano. Fa eccezione quando stai usando una finestra aperta come
amministratore: Windows può lasciarle dietro.

```toml
[[apps]]
name = "Progetti"
target = "C:/Users/Nome/Documents"

[[apps]]
name = "Editor"
target = "C:/Program Files/Editor/editor.exe"
args = ["--new-window"]
```

## Dati e controlli

| Voce | Fonte | Limiti |
|---|---|---|
| Volume | Uscita audio predefinita di Windows | |
| Mouse | Trackpad della scheda | Non fa clic nelle finestre aperte come amministratore. Non usa la velocità del mouse scelta in Windows |
| Webcam | Prima webcam a colori di Windows | Un altro programma che la sta usando può impedirne l'accensione. Serve il permesso in *Impostazioni > Privacy e sicurezza > Fotocamera* |
| Riproduzione | Tasti multimediali di Windows | Risponde il programma che sta riproducendo |
| Luminosità | WMI | Solo schermi integrati, non monitor esterni |
| CPU e RAM | psutil | |
| GPU | Contatori di Windows, come Gestione attività | Con più GPU mostra la più occupata |
| Temperatura CPU | Driver video AMD, altrimenti LibreHardwareMonitor | Vedi sotto |
| Temperatura GPU | Driver video AMD | Solo AMD |
| Limiti Claude | Comando `/usage` di Claude Code, ogni 5 minuti | Richiede l'accesso in Claude Code |

**Temperatura.** Con i processori AMD con grafica integrata non serve altro. Con gli altri
serve [LibreHardwareMonitor](https://github.com/LibreHardwareMonitor/LibreHardwareMonitor)
aperto, con *Options → Remote Web Server → Run* attivo sulla porta 8085.

**Claude.** La lettura non consuma token e il programma non legge credenziali. Se il
display segnala che l'accesso è scaduto, esegui `claude auth login`.

**Webcam.** Si accende solo quando sulla scheda si apre **Fotocamera** e si spegne entro 3 secondi se
la scheda smette di chiederla. Le immagini vanno solo alla scheda, via USB: il programma non le salva
e non le invia altrove. Chi usa la scheda può quindi vedere ciò che vede la webcam.

## Porta USB occupata

Mentre è collegato, PC Deck occupa la porta della scheda: disattivalo dal menu prima di
caricare un nuovo firmware o di aprire il monitor seriale.

## Sviluppo

Serve Python 3.11 o successivo. Dalla cartella `companion`:

```powershell
python -m venv .venv
.venv\Scripts\pip install -r requirements-build.txt
.venv\Scripts\python -m pcdeck
.venv\Scripts\python -m unittest discover -s tests
```

Avviato dai sorgenti, il programma tiene `config.toml` e `pcdeck.log` in questa cartella, fuori
da git, e non si installa.

### Creare l'installer

```powershell
.venv\Scripts\python build.py
```

Produce nella cartella `dist`:

- `Installa-PC-Deck.exe`, il programma completo in un solo file;
- `installer.iso`, l'unità mostrata dalla scheda, che può occupare al massimo 9,75 MB.

Poi, dalla cartella principale del progetto, `pio run -t upload_installer` la scrive nella
scheda.

Le icone si rigenerano con [`tools/companion_icons.py`](../tools/companion_icons.py).
