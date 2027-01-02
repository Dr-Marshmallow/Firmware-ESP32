# Aggiungere un gioco

Un gioco è un'[applicazione](nuova-app.md) che compare nell'elenco **Giochi** invece che nella
schermata principale.

1. Scrivi le regole in `lib/games/src`, senza LVGL né orologio: il tempo arriva come
   `update(elapsedMs)` e il caso da un seme. Così si provano in `test/test_games`.
2. Crea la classe con l'interfaccia in `lib/apps/src`, come `TetrisApp`.
3. Registrala in `lib/apps/src/GameRegistry.cpp`:

   ```cpp
   {"snake", "Snake", LV_SYMBOL_PLAY, makeApp<SnakeApp>},
   ```

## Differenze da un'app normale

- `parent` occupa tutto lo spazio sotto la barra del titolo: 240×280 in verticale e 320×200 in
  orizzontale. Ha un margine: toglilo con `lv_obj_set_style_pad_all(parent, 0, 0)`.
- Il tasto Indietro chiude il gioco e torna all'elenco.
- Salva record e punteggi con `hal.saveInt()`, solo quando cambiano.
- Uscendo la partita va conservata: salva lo stato in `onStop()` con `SavedGame` e riprendilo nel
  costruttore. Per un gioco a tempo riparti in pausa, come `TetrisApp`. Se cambi i campi dello stato,
  aumenta il numero di versione.
- I comandi devono funzionare con un dito alla volta: prevedi pulsanti di almeno 44 pixel.
