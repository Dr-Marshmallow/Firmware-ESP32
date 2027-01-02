# Firmware per Freenove ESP32-S3 Display 2.8"

Firmware modulare per la scheda **Freenove FNK0104B**: ESP32-S3 con display IPS 240×320 e
touch capacitivo. Dalla schermata principale si aprono le applicazioni, e aggiungerne una
richiede solo una classe e una riga nel registro.

## TRY ME

**[Prova il firmware nel browser](https://dr-marshmallow.github.io/Firmware-ESP32/)**, senza scheda e
senza installare nulla, dal computer o dal telefono. L'interfaccia è quella vera; PC, webcam, scheda SD
e microfono sono simulati con dati inventati, e il tuo computer non viene letto né comandato.

## Applicazioni

| App | Funzione |
|---|---|
| **PC Deck** | Uso di CPU, GPU e RAM, temperature e limiti di Claude; volume, luminosità e brano in riproduzione; pulsanti per applicazioni, combinazioni di tasti e azioni; avvisi di Claude Code; trackpad |
| **Screen saver** | Acquario tropicale, caminetto, Game of Life e orologio a tutto schermo |
| **Giochi** | Tetris, Prato fiorito e Blackjack |
| **Impostazioni** | Stile dell'interfaccia, luminosità e orientamento del display della scheda, riposo dello schermo, calibrazione del tocco, test dello schermo, versione del firmware, memoria e batteria |
| **LED** | Colore e intensità del LED RGB della scheda |
| **SD card** | Foto della scheda SD, da sfogliare e ingrandire con il tocco |
| **Fotocamera** | Scatta foto con la webcam del PC e le salva nella scheda SD |
| **Fonometro** | Decibel misurati dal microfono della scheda e andamento degli ultimi 3 minuti |
| **Piano** | Pianoforte da suonare con il tocco, con un altoparlante collegato alla scheda |

### Cambiare stile

In **Impostazioni > Stile** scegli l'aspetto dell'interfaccia. Cambia subito, resta memorizzato e vale
per tutte le sezioni, in verticale e in orizzontale. Gli screen saver sono uguali in ogni stile.

| Stile | Aspetto |
|---|---|
| **Classica** | Fondo scuro e pulsanti blu: quello iniziale |
| **Mosaico** | Riquadri colorati da bordo a bordo |
| **Cruscotto** | Manopole, lancette e cursori da strumento |
| **Metropolitana** | Linee e fermate su fondo chiaro, un colore per sezione |
| **Tascabile** | Quattro toni di verde e caratteri a pixel, da console portatile |

### Girare lo schermo

In **Impostazioni > Orientamento** scegli tra verticale, orizzontale e le due versioni capovolte.
La scelta resta memorizzata. È manuale perché la scheda non ha un sensore di orientamento.

### Far riposare lo schermo

In **Impostazioni > Riposo** scegli dopo quanti minuti senza tocchi parte uno screen saver, quale, e dopo
quanto si spegne lo schermo. All'inizio è su **Mai**. Il primo tocco riaccende lo schermo senza premere
nulla, e ritrovi l'app com'era.

Il riposo non parte durante una partita, una calibrazione o con **Fotocamera** e **Fonometro** aperti. Con
la scheda Monitor di PC Deck aperta lo schermo resta acceso, se non scegli diversamente.

L'ora compare nella schermata principale e nello screen saver **Orologio** dopo il collegamento al PC: la
scheda non ha un orologio proprio. Se poi la scolleghi dal PC ma resta accesa, con la batteria, prosegue da sola.

### Calibrare il tocco

Se devi premere più in alto o di lato rispetto a un elemento, apri **Impostazioni > Calibra il
tocco** e tocca i quattro mirini come fai di solito. Basta una volta per tutti gli orientamenti;
se in uno il tocco resta impreciso, ripeti la calibrazione con quell'orientamento. Senza tocchi
per 20 secondi si annulla.

## Regolare il LED

In **LED** scegli colore, saturazione e intensità del LED RGB della scheda: cambia mentre muovi i
cursori. Con la saturazione a zero la luce è bianca. Il LED resta acceso anche quando esci, e la
scelta viene ripresa alla riaccensione.

## Vedere le foto

Inserisci una scheda microSD e apri **SD card**. Le foto si cercano anche nelle sottocartelle e
si vedono dalla più recente alla più vecchia; dopo l'ultima si riparte dalla prima.

| Gesto | Effetto |
|---|---|
| Trascina di lato | Foto successiva o precedente |
| Allarga o avvicina due dita | Ingrandisce o rimpicciolisce |
| Doppio tocco | Ingrandisce in quel punto, o torna alla foto intera |
| Trascina una foto ingrandita | La sposta |
| Tocca una volta | Mostra o nasconde il nome e il cestino |
| Tocca il cestino | Elimina la foto, dopo una conferma |

- La scheda SD deve essere in **FAT32**. Quelle oltre 32 GB sono di solito in exFAT, che non viene
  letto.
- Si aprono **JPG** e **PNG** non interlacciate, queste ultime larghe fino a 4096 pixel. Le foto
  HEIC degli iPhone vanno prima convertite.
- Le foto grandi vengono ridotte durante la lettura a circa 2 megapixel. I JPG progressivi, comuni
  tra le immagini scaricate dal web, si vedono a un ottavo della risoluzione.
- L'ordine segue la data scritta nel nome del file, come quelle di **Fotocamera** e di molti
  telefoni. Se manca, vale la data di modifica del file.
- Una foto eliminata non si può recuperare. Nient'altro viene modificato: **SD card** cancella solo le
  foto che scegli e **Fotocamera** aggiunge solo le sue.

## Scattare foto

**Fotocamera** mostra l'anteprima della webcam del PC: il pulsante rotondo scatta, e la foto finisce
nella cartella `Fotocamera` della scheda SD, con data e ora come nome. La ritrovi in **SD card**.

- Servono la scheda collegata al PC, PC Deck 0.6.0 o successivo e una microSD in FAT32.
- La webcam si accende quando apri la sezione e si spegne quando esci, o se la scheda si scollega.
- Le foto sono JPG fino a 1280×720, leggere da salvare e da aprire sulla scheda. Sul PC non ne resta
  nessuna copia.
- Se l'anteprima è nera, controlla lo sportellino o il tasto che copre la webcam.

## Misurare il rumore

**Fonometro** usa il microfono della scheda: il PC non serve. Mostra i decibel attuali, aggiornati
quattro volte al secondo, e il grafico degli ultimi 3 minuti con il minimo e il massimo.

- I valori sono **indicativi**: si basano sulla sensibilità dichiarata dal costruttore del microfono,
  senza una taratura con un fonometro vero. Non usarli per verifiche di sicurezza o di legge.
- Sono decibel pesati come l'orecchio umano (curva A). Ogni punto del grafico è la media di un secondo.
- Sotto i 30 dB si misurerebbe il rumore del microfono stesso: il valore si ferma lì.
- La misura parte quando apri la sezione e si azzera quando esci. I suoni non vengono registrati.

## Suonare il pianoforte

**Piano** richiede un altoparlante passivo collegato alla presa **Speaker** della scheda, a 2 poli da
1,25 mm: al massimo 1,5 W con 8 Ω o 2 W con 4 Ω. Collegalo a scheda spenta e non confondere la presa
con quella della batteria, che è uguale e sta accanto al tasto BOOT.

- La tastiera copre un'ottava, da Do a Do. Con le frecce scegli quale, dalla 2 alla 6: quella del Do
  centrale è la 4.
- Si suonano al massimo **due tasti insieme**, quanti ne riconosce il touch. Scorrendo il dito si passa
  da una nota all'altra.
- La nota si spegne a poco a poco mentre tieni il tasto e si ferma quando lo lasci.
- Gli altoparlanti piccoli rendono poco le note gravi. Se il suono gracchia, abbassa il volume.
- In orizzontale i tasti sono più larghi. Ottava e volume restano memorizzati.

## Collegare un PC

PC Deck richiede un [programma per Windows](companion/README.md), che la scheda porta con sé:

1. Collega la scheda al PC via USB e attendi circa 15 secondi.
2. Compare l'unità **PC Deck**. Windows può proporre di aprire l'installazione; altrimenti
   apri l'unità da Esplora file e fai doppio clic su `Installa-PC-Deck.exe`.
3. Conferma. Non servono Python né diritti di amministratore.

Da quel momento il programma parte con Windows e mostra un'icona accanto all'orologio, da cui
si può disattivare, riattivare o chiudere. L'unità scompare quando il programma risponde.
Windows non permette a un dispositivo USB di avviare programmi da solo: il primo clic è
sempre necessario.

### Vedere il brano, usare i pulsanti e ricevere gli avvisi

Servono la scheda e il programma per Windows aggiornati alla stessa versione.

- La scheda **Media** mostra titolo, artista e copertina di ciò che il PC riproduce. In orizzontale c'è
  solo una riga con titolo e artista, in alto.
- I pulsanti della scheda **App** aprono un programma, premono una combinazione di tasti o eseguono
  un'azione pronta, come bloccare il PC. Li scegli sul PC dal menu dell'icona, con
  [Scegli le applicazioni](companion/README.md#pulsanti-della-scheda-app).
- Dallo stesso menu attivi gli [avvisi di Claude](companion/README.md#avvisi-di-claude): una fascia e il
  LED ti avvertono quando Claude Code chiede un permesso, aspetta una risposta o ha finito.

### Usare il trackpad

Nella scheda **Trackpad** lo schermo comanda il mouse del PC. Serve il programma per Windows 0.5.0
o successivo.

| Gesto | Effetto |
|---|---|
| Muovi un dito | Sposta il puntatore, più lontano se vai veloce |
| Tocca con un dito | Clic sinistro; due tocchi rapidi fanno un doppio clic |
| Tocca, ritocca subito e muovi | Trascina, finché alzi il dito |
| Tocca con due dita | Clic destro |
| Muovi due dita in verticale | Scorre la pagina sotto il puntatore |

Mentre sono appoggiate due dita compare la scritta "Due dita". Se non compare, tienile un po' più
lontane: troppo vicine, il touch ne vede una sola.

Windows non permette al programma di fare clic nelle finestre aperte come amministratore, per esempio
Gestione attività.

## Schermate

Le immagini sono disegnate dal codice del firmware durante i test sul PC, con dati di esempio. Da
sinistra a destra: Classica, Mosaico, Cruscotto, Metropolitana e Tascabile.

**Schermata principale**

![Icone delle applicazioni nei cinque stili](docs/images/schermata-principale.png)

**PC Deck**

![Uso e temperature del PC e limiti di Claude nei cinque stili](docs/images/pc-deck.png)

**Impostazioni**

![Luminosità, orientamento e strumenti nei cinque stili](docs/images/impostazioni.png)

## Giochi

Il tasto Indietro torna all'elenco dei giochi. La partita interrotta riprende da dove era quando riapri
il gioco, anche dopo aver spento la scheda; Tetris riparte in pausa, da cui puoi anche ricominciare. Se
scolleghi la scheda mentre giochi, in Tetris puoi perdere gli ultimi 10 secondi.

| Gioco | Comandi |
|---|---|
| **Tetris** | Pulsanti per spostare, abbassare, ruotare e far cadere il pezzo. Spostamento e discesa si ripetono tenendo premuto. |
| **Prato fiorito** | Un tocco scopre una casella, un tocco lungo mette una bandierina. Con **Bandierina** attivo basta un tocco breve. Toccando un numero con tutte le sue bandierine si scoprono le caselle vicine. |
| **Blackjack** | Scegli la puntata e premi **Gioca**. I gettoni sono finti, si parte da 100. Il banco si ferma a 17 e il blackjack paga 3 a 2. Con due carte dello stesso valore compare **Dividi**: giochi due mani, ognuna con la stessa puntata. Si divide una volta sola, e agli assi divisi spetta una carta ciascuno. A fine partita il risultato resta sul tavolo finché non premi **Nuova mano**. |

## Installare una versione pronta

Le versioni pubblicate sono nella pagina
[Releases](https://github.com/Dr-Marshmallow/Firmware-ESP32/releases). Scarica il file
`firmware-fnk0104b-….bin`, chiudi PC Deck e scrivilo all'indirizzo `0x0`:

```powershell
python -m pip install esptool
python -m esptool --chip esp32s3 write-flash 0x0 firmware-fnk0104b-vX.Y.Z.bin
```

Così si sostituisce tutto il contenuto della scheda, comprese le impostazioni salvate. Il file
contiene anche l'installer di PC Deck.

## Compilare e caricare

Serve [PlatformIO](https://platformio.org/install), come estensione di VS Code o da riga di
comando.

```powershell
pio run                 # compila
pio run -t upload       # compila e carica sulla scheda via USB
pio device monitor      # mostra i log
pio test -e native      # esegue i test sul PC, senza scheda (serve GCC)
```

Prima di caricare disattiva PC Deck dall'icona accanto all'orologio, perché occupa la porta
USB. Se la scheda non viene riconosciuta, tieni premuto BOOT mentre la colleghi.

L'installer contenuto nella scheda si crea e si carica a parte, perché cambia di rado e
richiede un paio di minuti: vedi [PC Deck per Windows](companion/README.md#creare-linstaller).

## Architettura

![Schema dei moduli del firmware e del programma per Windows](docs/images/architettura.svg)

Le app usano solo i servizi di `AppContext`, mai i driver. Nei test sul PC, `FakeHal` e
`FakeChannel` prendono il posto della scheda e del collegamento USB, mentre il codice in `lib/`
resta lo stesso, interfaccia compresa.

Sulla porta USB la scheda presenta due dispositivi: la porta seriale dei messaggi e un lettore CD
di sola lettura (`InstallerDrive`), che contiene l'installer.

PC Deck e il programma per Windows dialogano così:

![Messaggi scambiati tra la scheda e il PC](docs/images/dialogo-pc-deck.svg)

La scheda invia solo la posizione del pulsante nell'elenco, mai un comando, un tasto o un percorso. I messaggi
sono descritti nel [protocollo](docs/protocollo-pc-deck.md).

## Struttura

```text
src/               avvio e driver della scheda (display, touch, USB, unità di installazione)
lib/app_core/      ciclo di vita delle applicazioni
lib/apps/          applicazioni e loro registro
lib/games/         regole dei giochi, senza grafica
lib/ui/            stili, schermata principale, cornice comune e font
lib/screensavers/  screen saver e loro grafica
lib/photos/        ricerca, lettura, ingrandimento e salvataggio delle foto
lib/sound/         calcolo dei decibel, storia del fonometro e suono del pianoforte
lib/hal/           interfaccia verso l'hardware e impostazioni
lib/pc_link/       collegamento con il PC
companion/         programma per Windows
web/               pagina per provare il firmware nel browser
test/              test eseguiti sul PC
tools/             script di build, generatori della grafica e delle immagini
docs/              documentazione
licenses/          licenze dei componenti di terze parti
```

Guide:

- [Aggiungere un'applicazione](docs/nuova-app.md)
- [Aggiungere un gioco](docs/nuovo-gioco.md)
- [Aggiungere uno screen saver](docs/nuovo-screen-saver.md)
- [Hardware e piedinatura](docs/hardware.md)
- [Protocollo tra scheda e PC](docs/protocollo-pc-deck.md)
- [Pagina per provare il firmware](docs/simulatore.md)

## Sviluppo

- `main` contiene solo codice che compila e supera i test. Ogni novità nasce in un ramo
  `feature/…` o `fix/…`.
- I messaggi dei commit seguono [Conventional Commits](https://www.conventionalcommits.org/it/).
- A ogni push GitHub Actions compila firmware e programma per Windows, esegue tutti i test e
  aggiorna la pagina di prova.
- Le versioni seguono il [versionamento semantico](https://semver.org/lang/it/) e sono
  mostrate dal firmware in **Impostazioni > Sistema**.
- Password e chiavi non vanno mai nel repository.

I font in `lib/ui/src/fonts` si rigenerano con [`tools/ui_fonts.py`](tools/ui_fonts.py); per
`ui_font_*` il comando è in testa al file.
Le immagini di questo README si aggiornano con [`tools/readme_images.py`](tools/readme_images.py).

### Pubblicare una versione

1. In [`CHANGELOG.md`](CHANGELOG.md) rinomina "Non pubblicato" con numero e data.
2. Porta la modifica in `main`, poi crea e invia il tag:

   ```powershell
   git tag -a v1.2.0 -m "v1.2.0"
   git push origin v1.2.0
   ```

GitHub Actions ripete i test e pubblica la release con il firmware, il programma per Windows e
le note prese dal changelog. Un tag con un suffisso, come `v1.2.0-beta.1`, crea una
versione preliminare.

## Licenza

Il progetto è distribuito con licenza [MIT](LICENSE), valida anche per le versioni già pubblicate.
Font e librerie di terze parti mantengono la propria: l'elenco è in [`licenses`](licenses/README.md).
