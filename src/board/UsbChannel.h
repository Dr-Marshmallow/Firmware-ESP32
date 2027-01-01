#pragma once

#include <USB.h>
#include <USBCDC.h>

#include "PcLink.h"

/// Porta seriale USB, condivisa dai messaggi per il PC e da quelli di diagnosi.
extern USBCDC usbSerial;

/// Canale verso il PC sulla porta seriale USB.
class UsbChannel : public ByteChannel {
public:
    /// Prepara la porta. Va chiamato prima di USB.begin().
    void begin();

    int read() override;
    bool write(const char* data, size_t length) override;
};
