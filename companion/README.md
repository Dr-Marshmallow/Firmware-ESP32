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

Il programma lavora da un'icona accanto all'orologio, colorata quando la scheda è
collegata e grigia quando non lo è. Windows può nasconderla sotto la freccia `^`. Con un clic si
apre il menu:

| Voce | Effetto |
|---|---|
| **Disattiva** / **Riattiva** | Sospende il collegamento e libera la porta USB, senza chiudere il programma |
| **Scegli le applicazioni...** | Apre la finestra per aggiungere, togliere, rinominare e riordinare i pulsanti della scheda App |
| **Avvisi di Claude** | Attiva o disattiva gli [avvisi di Claude Code](#avvisi-di-claude) sulla scheda |
| **Avvia con Windows** | Attiva o disattiva l'avvio automatico all'accesso. È un'attività pianificata di Windows, di nome `PC Deck`: non compare tra le app di avvio di Gestione attività |
| **Chiudi** | Chiude il programma; si riapre dal menu Start |

## Pulsanti della scheda App

Con **Scegli le applicazioni...** scegli fino a 12 pulsanti. Ognuno fa una di queste cose:

| Tipo | Esempio |
|---|---|
| Apre un programma, un file, una cartella o un sito | `notepad.exe` |
| Preme una combinazione di tasti nella finestra in uso | `ctrl+maiusc+s` |
| Esegue un'azione pronta | Blocca il PC, Cattura schermo, Muto del microfono, Mostra il desktop |

La scheda si aggiorna appena salvi e mostra un simbolo diverso per ogni tipo. Non riceve programmi né
combinazioni: quando premi un pulsante dice al PC solo la sua posizione.

L'elenco è in `config.toml`, creato al primo avvio in `%LOCALAPPDATA%\PC Deck` insieme al registro
`pcdeck.log`, e resta sul tuo PC. Puoi modificarlo anche a mano: ogni pulsante ha una sola voce tra
`target`, `keys` e `action`, spiegate nel file. Salvando dalla finestra i commenti si perdono; il file
scritto a mano resta accanto, come `config-precedente.toml`.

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

[[apps]]
name = "Annulla"
keys = "ctrl+z"

[[apps]]
name = "Blocca il PC"
action = "lock"
```

Windows non permette di inviare tasti alle finestre aperte come amministratore, né `win+l` e
`ctrl+alt+canc`: per bloccare il PC usa l'azione pronta.

## Avvisi di Claude

Con gli avvisi attivi, quando [Claude Code](https://claude.com/claude-code) ha bisogno di te la scheda
mostra una fascia, in qualunque app, e il LED lampeggia: arancione se Claude chiede un permesso o
aspetta una risposta, verde se ha finito. Un tocco sulla fascia chiude l'avviso.

- Sono spenti finché non scegli **Avvisi di Claude** dal menu. Attivandoli, PC Deck aggiunge un comando
  agli eventi `Notification`, `PermissionRequest` e `Stop` in `~/.claude/settings.json`, le impostazioni di Claude Code.
- Disattivandoli, o disinstallando PC Deck, il comando viene tolto e il resto del file non cambia.
- Alla scheda arrivano solo il motivo e il nome della cartella di lavoro, mai il testo della
  conversazione.
- Se PC Deck è chiuso il comando termina subito, e Claude Code non lo aspetta mai.
- Valgono per Claude Code, dal terminale o dalla scheda Code dell'app Claude, su questo PC. Le
  conversazioni normali dell'app e le sessioni nel cloud non mandano avvisi.
- Le sessioni di Claude Code già aperte possono richiedere un riavvio per usare gli avvisi.

## Dati e controlli

| Voce | Fonte | Limiti |
|---|---|---|
| Volume | Uscita audio predefinita di Windows | |
| Mouse | Trackpad della scheda | Non fa clic nelle finestre aperte come amministratore. Non usa la velocità del mouse scelta in Windows |
| Webcam | Prima webcam a colori di Windows | Un altro programma che la sta usando può impedirne l'accensione. Serve il permesso in *Impostazioni > Privacy e sicurezza > Fotocamera* |
| Riproduzione | Tasti multimediali di Windows | Risponde il programma che sta riproducendo |
| Brano e copertina | Windows, che li riceve dal programma | Alcuni programmi non li comunicano. Un titolo in un alfabeto che la scheda non ha, come il cirillico, non si vede: resta la copertina |
| Ora | Orologio di Windows | |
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
