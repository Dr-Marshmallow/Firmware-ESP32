#pragma once

#include "Alerts.h"
#include "AppContext.h"
#include "AppManager.h"
#include "IdleScreen.h"
#include "Shell.h"

/// Ciò che vale in qualsiasi app: l'ora nella schermata principale, gli avvisi e il riposo.
class SystemLayer {
public:
    SystemLayer(AppContext& context, const AppManager& apps, Shell& shell)
        : clock_(context.pc.clock()), apps_(apps), shell_(shell), alerts_(context), idle_(context) {}

    /// Va chiamato di continuo, dopo AppManager::update().
    void update(uint32_t nowMs);

private:
    void showTime();

    const Clock& clock_;
    const AppManager& apps_;
    Shell& shell_;
    Alerts alerts_;
    IdleScreen idle_;
    int shownMinute_ = -1;
};
