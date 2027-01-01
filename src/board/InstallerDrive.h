#pragma once

#include <cstdint>

/**
 * Lettore CD USB, di sola lettura, con dentro l'installer del programma per Windows.
 *
 * Il contenuto è l'immagine ISO della partizione `installer`. Windows non avvia
 * programmi da un dispositivo USB: con un CD può però proporre l'installazione,
 * e la scelta resta all'utente.
 */
class InstallerDrive {
public:
    /// Registra l'unità, se l'immagine è presente. Va chiamato prima di USB.begin().
    void begin();

    /// Inserisce il disco se nessun programma risponde e lo toglie appena risponde.
    void update(uint32_t nowMs, bool pcConnected);

private:
    bool available_ = false;
    bool mounted_ = false;
    bool installed_ = false;  ///< Il programma ha risposto da quando la USB è collegata.
    uint32_t mountedMs_ = 0;
};
