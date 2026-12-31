# PC Deck per Windows

Programma che collega il PC all'app **PC Deck** della scheda, via USB. Richiede Windows e
Python 3.11 o successivo.

## Installazione

Dalla cartella `companion`, in PowerShell:

```powershell
powershell -ExecutionPolicy Bypass -File install.ps1
```

Con `-Autostart` parte da solo a ogni accesso a Windows; `-RemoveAutostart` annulla la scelta.

## Uso

```powershell
.venv\Scripts\python -m pcdeck
```

`Ctrl+C` lo chiude. I messaggi finiscono anche in `pcdeck.log`.

## Applicazioni da avviare

Al primo avvio viene creato `config.toml`. Modificalo con un editor di testo: la scheda si
aggiorna appena salvi. Il file resta sul tuo PC e non finisce in git.

```toml
[[apps]]
name = "Progetti"
target = "C:/Users/Nome/Documents"

[[apps]]
name = "Editor"
target = "C:/Program Files/Editor/editor.exe"
args = ["--new-window"]
```

## Da dove arrivano i dati

| Dato | Fonte | Limiti |
|---|---|---|
| Volume | Uscita audio predefinita di Windows | |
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

## Porta USB occupata

Mentre è collegato, PC Deck occupa la porta della scheda: chiudilo prima di caricare un
nuovo firmware o di aprire il monitor seriale.

## Test

```powershell
.venv\Scripts\python -m unittest discover -s tests
```
