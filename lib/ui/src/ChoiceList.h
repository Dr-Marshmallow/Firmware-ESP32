#pragma once

#include <lvgl.h>

#include <cstddef>

// Elenco di scelte a tutta larghezza, come gli screen saver e i giochi.
namespace ui {
/// Dispone in colonna ciò che viene aggiunto a `parent`.
void beginChoices(lv_obj_t* parent);

/// Aggiunge una voce; `last` è l'ultima. `onChosen` riceve `user`; la posizione si legge con
/// choiceIndex().
void addChoice(lv_obj_t* parent, const char* name, size_t index, bool last,
               lv_event_cb_t onChosen, void* user);

/// Posizione della voce che ha generato l'evento.
size_t choiceIndex(lv_event_t* event);
}  // namespace ui
