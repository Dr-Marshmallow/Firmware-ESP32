#pragma once

#include <cstdint>
#include <memory>

// Dichiarazione anticipata: il nucleo non dipende da LVGL e si può testare da solo.
typedef struct _lv_obj_t lv_obj_t;

struct AppContext;

/**
 * Classe base di ogni applicazione.
 *
 * L'oggetto nasce quando l'utente apre l'app e viene distrutto quando la chiude,
 * quindi un'app chiusa non occupa RAM. Tutti i metodi sono chiamati dal task
 * principale e non devono bloccare: niente delay() né attese di rete.
 */
class App {
public:
    virtual ~App() = default;

    /// Crea l'interfaccia dentro `parent`, che viene eliminato dal sistema alla chiusura.
    virtual void onStart(lv_obj_t* parent) = 0;

    /// Chiamato di continuo mentre l'app è aperta.
    virtual void onTick(uint32_t nowMs) { (void)nowMs; }

    /// Chiamato prima della chiusura, con l'interfaccia ancora valida.
    virtual void onStop() {}

    /// Chiamato dal tasto Indietro. Restituisce true se l'app è tornata a una propria
    /// schermata precedente, false per chiudersi.
    virtual bool onBack() { return false; }

    /// Se è true, dopo una rotazione dello schermo lo stesso oggetto riceve onStop() e poi
    /// di nuovo onStart(), invece di essere ricreato: così conserva il proprio stato.
    virtual bool survivesRestart() const { return false; }
};

/// Voce del registro delle applicazioni.
struct AppDescriptor {
    const char* id;    ///< Identificatore stabile e univoco, es. "settings".
    const char* name;  ///< Nome mostrato all'utente.
    const char* icon;  ///< Simbolo LVGL, es. LV_SYMBOL_SETTINGS.
    std::unique_ptr<App> (*create)(AppContext& context);
};

/// Funzione di creazione pronta all'uso per AppDescriptor::create.
template <typename T>
std::unique_ptr<App> makeApp(AppContext& context) {
    return std::unique_ptr<App>(new T(context));
}
