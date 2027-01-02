#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

#include "App.h"

/// Ciò che serve ad AppManager per mostrare un'app a schermo.
class AppHost {
public:
    virtual ~AppHost() = default;

    /// Prepara la vista di un'app e restituisce il contenitore da riempire.
    virtual lv_obj_t* openAppView(const AppDescriptor& app) = 0;

    /// Elimina la vista dell'app e torna alla schermata principale.
    virtual void closeAppView() = 0;
};

/**
 * Gestisce il ciclo di vita delle applicazioni: ne è aperta al massimo una.
 *
 * open() e close() registrano solo la richiesta, eseguita dal successivo
 * update(). Così un'app può chiudersi da un proprio pulsante senza che LVGL
 * si ritrovi a gestire l'evento di un oggetto già eliminato.
 */
class AppManager {
public:
    AppManager(const AppDescriptor* apps, size_t count, AppContext& context, AppHost& host);
    ~AppManager();

    AppManager(const AppManager&) = delete;
    AppManager& operator=(const AppManager&) = delete;

    /// Chiede di aprire un'app. Restituisce false se l'indice non esiste.
    bool open(size_t index);

    /// Chiede di aprire un'app dato il suo id. Restituisce false se non esiste.
    bool open(const char* id);

    /// Chiede di chiudere l'app aperta.
    void close();

    /// Tasto Indietro: l'app può tornare a una propria schermata, altrimenti si chiude.
    void back();

    /// Chiede di richiudere e riaprire l'app aperta, per esempio dopo una rotazione.
    void restart();

    /// Esegue le richieste in sospeso e fa avanzare l'app aperta.
    void update(uint32_t nowMs);

    /// App aperta, oppure nullptr se è visibile la schermata principale.
    const AppDescriptor* current() const { return current_; }

    /// Vero se l'app aperta vuole lo schermo acceso.
    bool keepsAwake() const { return app_ && app_->keepsAwake(); }

private:
    enum class Request { None, Open, Close, Restart };

    void start(const AppDescriptor& app);
    void stop();

    const AppDescriptor* apps_;
    size_t count_;
    AppContext& context_;
    AppHost& host_;

    Request request_ = Request::None;
    const AppDescriptor* requested_ = nullptr;

    std::unique_ptr<App> app_;
    const AppDescriptor* current_ = nullptr;
};
