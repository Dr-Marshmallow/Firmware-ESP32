# Aggiungere un'applicazione

Ogni app è una classe in `lib/apps/src` più una riga nel registro. L'icona nella schermata
principale, la barra con il titolo e il tasto Indietro sono già gestiti.

## 1. Crea la classe

`lib/apps/src/CounterApp.h`:

```cpp
#pragma once

#include <lvgl.h>

#include "App.h"
#include "AppContext.h"
#include "Draw.h"
#include "Skin.h"

class CounterApp : public App {
public:
    explicit CounterApp(AppContext&) {}

    void onStart(lv_obj_t* parent) override {
        const ui::Skin& skin = ui::skin();
        label_ = ui::createLabel(parent, "", skin.fonts.title, skin.colors.text);
        lv_obj_center(label_);
    }

    void onTick(uint32_t nowMs) override {
        lv_label_set_text_fmt(label_, "%u s", static_cast<unsigned>(nowMs / 1000));
    }

private:
    lv_obj_t* label_ = nullptr;
};
```

| Metodo | Quando | Uso |
|---|---|---|
| `onStart(parent)` | All'apertura | Crea l'interfaccia dentro `parent` |
| `onTick(nowMs)` | Di continuo, mentre è aperta | Aggiorna i dati |
| `onStop()` | Prima della chiusura | Salva i dati, ferma ciò che hai avviato |
| `onBack()` | Al tasto Indietro | Facoltativo: torna a una schermata precedente dell'app |
| `keepsAwake()` | Di continuo, mentre è aperta | Facoltativo: `true` se lo schermo deve restare acceso anche senza tocchi, come durante una partita |

## 2. Registrala

In `lib/apps/src/AppRegistry.cpp`:

```cpp
{"counter", "Contatore", LV_SYMBOL_PLAY, makeApp<CounterApp>},
```

## 3. Provala

```powershell
pio test -e native
```

Il test `test_ui` apre e chiude da solo ogni app registrata.

## Regole

- **Non bloccare**: niente `delay()` o attese di rete in `onStart`, `onTick` e `onStop`. Un
  lavoro lungo va in `Hal::runInBackground()`: non deve chiamare LVGL e può finire dopo la
  chiusura dell'app, quindi i suoi dati vanno condivisi con `shared_ptr`, come in `SdCardApp`.
- **Usa i servizi di `AppContext`**, non i driver: l'app resta provabile sul PC. Se manca
  una funzione hardware, aggiungila a `Hal`, a `DeviceHal`, a `FakeHal` e a
  `WebHal` in `web/main.cpp`, che serve alla [pagina di prova](simulatore.md).
- L'app esiste solo mentre è aperta. Ciò che deve continuare a funzionare in sottofondo è
  un servizio di `AppContext`, come `PcLink`.
- **Prevedi le due orientazioni**: usa larghezze in percentuale o `ui::gridItemWidth()` e, se
  serve, `ui::isLandscape()` da `UiLayout.h`. Ruotando lo schermo l'app viene chiusa e riaperta,
  quindi `onStart()` trova sempre le dimensioni definitive. `test_ui` prova tutto in verticale e
  in orizzontale.
- **Segui lo stile scelto**: crea i componenti con `ui::skin()` (`createSection()`,
  `createButton()`, `createSlider()`…) e prendi da lì font, colori e misure; sono descritti in
  `Skin.h`. Così l'app funziona in tutti gli stili. `test_ui` la prova in ognuno.
- Nella schermata principale un'app nuova usa in tutti gli stili l'icona del registro e un colore
  neutro. Per dargliene di propri aggiungi il suo `id` ad `appSymbol()` in `Skin.cpp`, a
  `tileColor()` in `MosaicSkin.cpp` e a `lineColor()` in `MetroSkin.cpp`; i disegni delle icone sono
  in `tools/ui_fonts.py`.
