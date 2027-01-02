# Protocollo tra scheda e PC

La scheda e il programma `companion` si scambiano messaggi JSON sulla porta seriale USB,
uno per riga, in UTF-8. Ogni messaggio ha il campo `t` (tipo).

Il programma riconosce la scheda dagli identificativi USB `303A:4003` e tiene attivo il segnale
DTR, senza il quale la scheda non invia nulla.

Sulla stessa porta passano i log del firmware: chi riceve ignora le righe che non
iniziano con `{`, quelle non valide e i tipi che non conosce. Una riga ha al massimo
1023 byte.

## Dalla scheda al PC

| Messaggio | Significato |
|---|---|
| `{"t":"hello","v":1}` | Richiede tutti i dati. Inviato finché il PC non risponde. `v` è la versione del protocollo. |
| `{"t":"volume","v":40}` | Imposta il volume, da 0 a 100. |
| `{"t":"mute","v":true}` | Attiva o disattiva il muto. |
| `{"t":"brightness","v":70}` | Imposta la luminosità, da 0 a 100. |
| `{"t":"media","v":"playpause"}` | Preme un tasto multimediale: `previous`, `playpause` o `next`. |
| `{"t":"move","x":12,"y":-5}` | Sposta il puntatore del mouse rispetto a dov'è, al massimo di 2000 punti per asse. |
| `{"t":"button","v":"left","down":true}` | Preme, o con `false` rilascia, il pulsante `left` o `right`. Ripetuto ogni mezzo secondo mentre resta premuto. |
| `{"t":"click","v":"left"}` | Fa clic. Inviato solo dal firmware 0.4.0. |
| `{"t":"scroll","v":-40}` | Gira la rotellina: 120 è uno scatto verso l'alto. |
| `{"t":"camera","v":true,"w":240,"h":168}` | Accende la webcam e chiede un'anteprima che stia in queste dimensioni. Ripetuto ogni secondo: dopo 3 secondi di silenzio il PC la spegne. Con `"v":false` la spegne subito. |
| `{"t":"shoot"}` | Scatta una foto, se la webcam è accesa. |
| `{"t":"got","id":3,"v":2880}` | Ha ricevuto i primi 2880 byte dell'immagine 3. |
| `{"t":"launch","v":2}` | Preme il pulsante in posizione 2 della scheda App, contando da 0. |

La scheda non invia mai comandi, tasti o percorsi: per i pulsanti della scheda App indica solo una posizione
nell'elenco `config.toml` del PC. Il trackpad però muove il mouse e fa clic, come un mouse USB: chi
usa la scheda può fare tutto ciò che si fa con il mouse.

## Dal PC alla scheda

| Messaggio | Significato |
|---|---|
| `{"t":"state","cpu":12,"ram":58,"temp":47,"gpu":18,"gputemp":46,"vol":40,"mute":false,"bri":70,"mouse":true,"drag":true,"camera":true}` | Stato del PC, inviato ogni secondo. `temp` e `gputemp` sono le temperature di CPU e GPU in °C, `cpu`, `gpu` e `ram` percentuali. Un valore non disponibile è `null`. `mouse` e `drag` indicano che il programma accetta i comandi del trackpad: il firmware 0.4.0 guarda il primo, i successivi il secondo. `camera` indica che sa usare la webcam. Mentre il mouse si muove i valori restano quelli dell'ultima lettura. |
| `{"t":"time","v":1798918199}` | Ora locale del PC: secondi dal 1970 contati senza fuso orario. Inviata al collegamento, ogni minuto e appena l'orologio del PC cambia, per esempio con l'ora legale. |
| `{"t":"apps","names":["Browser","Annulla"],"kinds":"pk"}` | Pulsanti della scheda App, al massimo 12. `kinds` ha una lettera per pulsante: `p` apre un programma, `k` preme una combinazione di tasti, `a` esegue un'azione pronta. Se manca sono tutti programmi. |
| `{"t":"track","playing":true,"title":"…","artist":"…"}` | Brano in riproduzione, inviato solo quando cambia. Titolo e artista sono vuoti se la scheda non ha i caratteri per scriverli. Senza `playing` nessun programma sta riproducendo. |
| `{"t":"alert","v":"permission","folder":"Progetto"}` | Avviso di Claude Code: `permission` chiede un permesso, `question` aspetta una risposta, `done` ha finito. `folder` è il nome della cartella di lavoro. |
| `{"t":"claude","error":"","session":{"pct":6,"reset":"19:50, tra 4h 25m"},"week":{…}}` | Limiti del piano Claude: 5 ore e settimana. `error` non vuoto segnala che l'ultima lettura non è riuscita: i valori, se presenti, sono i precedenti. |
| `{"t":"camera","error":"Webcam non disponibile"}` | Esito dell'accensione della webcam; `error` è vuoto se funziona. |
| `{"t":"image","id":3,"size":41230,"photo":"2027-01-01 10.00.00"}` | Inizia un'immagine JPG di `size` byte. `photo` è il nome della foto scattata e manca nei fotogrammi dell'anteprima. Con `"cover":true` è la copertina del brano, 40×40. |
| `{"t":"data","id":3,"at":720,"v":"…"}` | Byte dell'immagine in base64, 720 al massimo, dalla posizione `at`. |
| `{"t":"error","text":"…"}` | Avviso da mostrare, es. un'applicazione che non si avvia. |

Le immagini si inviano una alla volta; con **Fotocamera** aperta la copertina aspetta. Il PC non supera 5760 byte senza conferma, perché la scheda
perderebbe quelli in più; la scheda conferma ogni 2880 byte e alla fine. Se una conferma non arriva
entro un secondo, il PC riprende dall'ultimo byte confermato, e dopo 5 secondi rinuncia.

Il programma rilascia da solo un pulsante del mouse se il collegamento si chiude, o se la scheda non
manda comandi del mouse per 2 secondi: così non resta mai premuto.

Se non arriva nulla per 5 secondi, la scheda considera il PC scollegato.

Il primo messaggio valido fa anche scomparire l'[unità di installazione](hardware.md#usb).
