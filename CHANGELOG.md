# Changelog

Il formato segue [Keep a Changelog](https://keepachangelog.com/it-IT/1.1.0/) e le versioni
il [versionamento semantico](https://semver.org/lang/it/).

## [Non pubblicato]

## [0.13.0] - 2027-01-02

Si aggiornano la scheda e il programma per Windows.

### Aggiunto

- **Impostazioni > Riposo**: dopo alcuni minuti senza tocchi parte uno screen saver, e poi si può
  spegnere lo schermo. Il primo tocco lo riaccende senza premere nulla.
- **Ora** nella schermata principale e nel nuovo screen saver **Orologio**, ricevuta dal PC.
- **Avvisi di Claude**, da attivare nel menu di PC Deck: una fascia sulla scheda e il LED segnalano
  quando Claude Code chiede un permesso, aspetta una risposta o ha finito.
- **PC Deck**: i pulsanti della scheda App possono anche premere una combinazione di tasti, bloccare il
  PC, catturare lo schermo, silenziare il microfono o mostrare il desktop. Si scelgono da una finestra
  sul PC.
- **PC Deck**: la scheda Media mostra titolo, artista e copertina del brano, e il tasto centrale indica
  se è in riproduzione o in pausa.
- Pagina web per [provare il firmware nel browser](https://dr-marshmallow.github.io/Firmware-ESP32/),
  senza scheda. PC, webcam, scheda SD e microfono sono simulati.

### Rimosso

- La sezione **Screen saver** della schermata principale: gli screen saver si scelgono in
  **Impostazioni > Riposo**, dove **Prova** li mostra subito.

## [0.12.0] - 2027-01-02

Si aggiorna solo la scheda.

### Aggiunto

- **Piano**: un pianoforte da suonare con il tocco, anche con due tasti insieme, attraverso un
  altoparlante collegato alla scheda. Ottava e volume si regolano e restano memorizzati.

### Modificato

- Con nove applicazioni la schermata principale scorre in verticale, dove non ci stanno tutte.

## [0.11.0] - 2027-01-02

Si aggiornano la scheda e il programma per Windows.

### Modificato

- **Fotocamera**: le foto sono al massimo di 1280×720 pixel e più compresse. Pesano circa un terzo di
  prima, così si salvano e si aprono più in fretta.

### Corretto

- **Fonometro**: negli stili Mosaico e Tascabile le barre già disegnate non cambiano più altezza.

## [0.10.1] - 2027-01-02

Si aggiorna solo il programma per Windows.

### Corretto

- **PC Deck**: le applicazioni avviate dalla scheda si aprono in primo piano, invece che dietro la
  finestra in uso.

## [0.10.0] - 2027-01-02

Si aggiorna solo la scheda: il programma per Windows non cambia.

### Aggiunto

- **Giochi**: una partita interrotta riprende da dove era, anche dopo aver spento la scheda. Tetris
  riparte in pausa, con il nuovo pulsante **Ricomincia**.
- **SD card**: il cestino elimina la foto mostrata, dopo una conferma.

### Modificato

- **SD card**: le foto vanno dalla più recente alla più vecchia, e dopo l'ultima si riparte dalla
  prima.

## [0.9.0] - 2027-01-02

Si aggiorna solo la scheda: il programma per Windows non cambia.

### Aggiunto

- **Blackjack**: **Dividi** separa una coppia in due mani, ognuna con la sua puntata.

### Modificato

- **Blackjack**: le carte arrivano dal mazzo una alla volta. A fine partita una fascia colorata mostra
  il risultato e i gettoni vinti o persi, e la partita successiva inizia con **Nuova mano**.

## [0.8.0] - 2027-01-02

Si aggiorna solo la scheda: il programma per Windows non cambia.

### Aggiunto

- **Stile**: in **Impostazioni > Stile** si sceglie l'aspetto dell'interfaccia tra Classica, Mosaico,
  Cruscotto, Metropolitana e Tascabile. La scelta resta memorizzata.

### Modificato

- Nelle Impostazioni gli strumenti sono disposti in due colonne, per far posto a **Stile**.

## [0.7.0] - 2027-01-02

Si aggiorna solo la scheda: il programma per Windows non cambia.

### Aggiunto

- **Fonometro**: nuova sezione che misura i decibel con il microfono della scheda e mostra il grafico
  degli ultimi 3 minuti. I valori sono indicativi: non sono stati
  confrontati con un fonometro vero.

## [0.6.0] - 2027-01-02

La fotocamera richiede anche il nuovo programma per Windows: aprendo l'installer si aggiorna quello
presente.

### Aggiunto

- **Fotocamera**: nuova sezione che mostra l'anteprima della webcam del PC, scatta foto e le salva
  nella cartella `Fotocamera` della scheda SD. La webcam è accesa solo mentre la sezione è aperta.

### Modificato

- Le icone della schermata principale si adattano all'altezza dello schermo, per starci tutte.

## [0.5.1] - 2027-01-01

Per avere la correzione basta aggiornare il programma per Windows: la scheda non cambia.

### Corretto

- **PC Deck per Windows**: con **Avvia con Windows** il programma partiva anche uno o due minuti dopo
  l'accesso, in coda agli altri. Ora usa un'attività pianificata e non li aspetta.

### Modificato

- **PC Deck per Windows**: l'installer è più piccolo di circa un quarto.

## [0.5.0] - 2027-01-01

Il trackpad richiede anche il nuovo programma per Windows: aprendo l'installer si aggiorna quello
presente.

### Aggiunto

- **Trackpad**: trascinamento. Tocca, ritocca subito e muovi il dito; alzandolo il pulsante si
  rilascia. Si rilascia anche se la scheda si scollega.

### Corretto

- **Trackpad**: lo scorrimento con due dita non aveva effetto in molti programmi e si fermava con le
  dita vicine.
- **Trackpad**: il puntatore andava a scatti. Ora segue il dito con un movimento filtrato, senza
  l'accelerazione di Windows.
- **PC Deck per Windows**: la lettura del volume non blocca più il programma per quasi due decimi
  di secondo ogni secondo.

## [0.4.0] - 2027-01-01

Il trackpad richiede anche il nuovo programma per Windows: aprendo l'installer si aggiorna quello
presente. Finora il trackpad è stato provato solo nei test sul PC, non ancora sulla scheda reale.

### Aggiunto

- **PC Deck**: nuova scheda **Trackpad** per comandare il mouse del PC. Un tocco con un dito è il clic
  sinistro, con due dita il clic destro; due dita scorrono la pagina.

### Modificato

- **PC Deck**: i limiti di Claude si trovano nella scheda **Monitor**, in un blocco separato da
  quello del PC. La scheda **Claude** non c'è più.

## [0.3.0] - 2027-01-01

### Aggiunto

- **LED**: nuova sezione per accendere il LED RGB e sceglierne colore, saturazione e intensità.
- **SD card**: nuova sezione per sfogliare le foto JPG e PNG della scheda SD e ingrandirle con due
  dita o con un doppio tocco.
- Licenza MIT, valida anche per le versioni precedenti, ed elenco dei componenti di terze parti.

### Modificato

- **Test schermo** e **Sistema** si trovano ora nelle **Impostazioni**, in un gruppo separato
  dall'orientamento.

## [0.2.0] - 2027-01-01

### Modificato

- L'orientamento dello schermo si sceglie nelle **Impostazioni**, direttamente tra le quattro
  posizioni. Il pulsante in alto a destra non c'è più.

## [0.1.0] - 2027-01-01

Prima versione provata sulla scheda.

### Aggiunto

- **PC Deck**: uso e temperatura della GPU.
- **PC Deck**: pulsanti per brano precedente, play/pausa e successivo.
- **Giochi**: nuova sezione con Tetris, Prato fiorito e Blackjack. Record e gettoni restano
  memorizzati.
- **PC Deck**: Gestione attività, Terminale, Claude e Pannello di controllo tra le applicazioni
  iniziali. Chi non ha modificato `config.toml` le riceve aggiornando il programma.
- **Impostazioni**: calibrazione del tocco con quattro mirini.
- **Orientamento orizzontale**: un pulsante in ogni schermata ruota l'interfaccia di un quarto di
  giro. Acquario e caminetto hanno sfondi più larghi.
- **Installazione dalla scheda**: collegata a un PC nuovo, mostra un'unità con l'installer del
  programma per Windows.
- **Programma per Windows**: icona accanto all'orologio per disattivarlo, riattivarlo e chiuderlo,
  installazione e rimozione senza Python né diritti di amministratore.

### Modificato

- **PC Deck**: CPU, GPU e RAM sono nella scheda Monitor, separate da volume, luminosità e
  riproduzione, nella scheda Media con cursori larghi quanto lo schermo. La temperatura
  della CPU è accanto alla sua percentuale.
- La porta USB ha nuovi identificativi: firmware e programma per Windows vanno aggiornati insieme.
- Le partizioni della flash sono cambiate: il passaggio da una versione precedente va fatto via
  USB.

### Rimosso

- `install.ps1`, sostituito dall'installer.

### Corretto

- L'immagine sul display non è più specchiata e coincide con i punti toccati.

## [0.1.0-beta.1] - 2026-12-30

Prima versione, preliminare: compila e supera i test sul PC, ma **non è ancora stata provata
sulla scheda**.

### Aggiunto

- Base modulare per la Freenove FNK0104B, con schermata principale e gestione delle app.
- **PC Deck**: volume e luminosità del PC, CPU, RAM e temperatura, avvio di applicazioni e
  limiti di Claude con l'orario di reset, tramite un programma per Windows via USB.
- **Screen saver**: acquario, caminetto e Game of Life.
- **Impostazioni**, **Sistema** e **Test schermo**.
