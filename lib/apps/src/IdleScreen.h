#pragma once

#include "AppContext.h"
#include "SaverPlayer.h"

/**
 * Riposo: dopo un tempo senza tocchi mostra lo screen saver scelto, più tardi spegne lo schermo.
 * Il tocco che risveglia non fa altro, e si ritrova la schermata di prima.
 */
class IdleScreen {
public:
    explicit IdleScreen(AppContext& context)
        : settings_(context.settings), clock_(context.pc.clock()) {}

    /// Con `awake` il riposo non inizia, e se è in corso finisce.
    void update(uint32_t nowMs, bool awake);

private:
    void wake();

    Settings& settings_;
    const Clock& clock_;
    SaverPlayer player_;
    bool resting_ = false;
    bool off_ = false;      ///< Schermo spento.
    bool failed_ = false;   ///< Memoria insufficiente: si riprova dopo il prossimo tocco.
    uint32_t startMs_ = 0;
};
