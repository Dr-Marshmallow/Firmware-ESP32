# Aggiungere uno screen saver

**Impostazioni > Riposo** mostra l'elenco di `lib/screensavers`. Ogni screen saver è una classe
più una riga nel registro: schermo intero, uscita con un tocco e memoria sono già gestiti.

## 1. Crea la classe

`lib/screensavers/src/Snow.h`:

```cpp
#pragma once

#include "Random.h"
#include "ScreenSaver.h"

class Snow : public ScreenSaver {
public:
    explicit Snow(uint32_t seed) : random_(seed) {}

    bool draw(const Frame& frame, uint32_t elapsedMs) override {
        (void)elapsedMs;
        for (int i = 0; i < frame.width * frame.height; ++i) {
            frame.pixels[i] = random_.next() & 1 ? 0xFFFF : 0x0000;
        }
        return true;
    }

private:
    Random random_;
};
```

`draw()` riceve i millisecondi trascorsi dal disegno precedente e restituisce `false` se
l'immagine non è cambiata. Lo schermo può essere 240×320 o 320×240: usa sempre
`frame.width` e `frame.height`. I colori sono RGB565; `Rgb565.h` ed
`Effects.h` contengono i calcoli più comuni.

Chi ha bisogno dell'ora ridefinisce `setTime()`, chiamato prima di ogni disegno: riceve `nullptr`
finché il PC non l'ha comunicata. Un esempio è `ClockSaver`.

Se lo sfondo è un'immagine fissa, falla di 320×320 pixel e disegnala attraverso `Scene.h`: in
verticale se ne vede la parte centrale, in orizzontale tutta la larghezza.

## 2. Registralo

In `lib/screensavers/src/ScreenSaverRegistry.cpp`:

```cpp
{"Neve", makeScreenSaver<Snow>},
```

Aggiungilo in fondo: **Impostazioni > Riposo** memorizza la posizione nell'elenco.

## 3. Provalo

```powershell
pio test -e native
```

I test disegnano da soli ogni screen saver registrato, anche con dimensioni diverse da quelle
dello schermo, e lo aprono dall'app. Con la variabile d'ambiente `SNAPSHOT_DIR` salvano
un'immagine di ciascuno.

## Regole

- **Niente LVGL né driver**: si disegna solo in `frame`, senza uscire dai bordi.
- **Non bloccare**: `draw()` è chiamato al massimo 25 volte al secondo e deve durare
  meno di 30 ms, perché nel frattempo il resto del firmware è fermo.
- Il movimento dipende da `elapsedMs`, non dal numero di disegni.
- Lo screen saver può restare acceso per giorni: non sommare il tempo in un `float`, che
  perderebbe precisione.

## Grafica di acquario e caminetto

Fondali, pesci e piante sono disegnati da `tools/screensaver_art` e salvati in
`lib/screensavers/src/assets`. Per modificarli servono Python, numpy e Pillow:

```powershell
python tools/screensaver_art/generate.py --preview anteprima.png
python tools/screensaver_art/generate.py hearth    # solo il caminetto
```

I caratteri dell'orologio si rigenerano con `python tools/clock_font.py`.
