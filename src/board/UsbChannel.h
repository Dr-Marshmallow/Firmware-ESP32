#pragma once

#include "PcLink.h"

/// Porta seriale sulla USB dell'ESP32-S3, usata anche per i log.
class UsbChannel : public ByteChannel {
public:
    /// Apre la porta. Va chiamato prima di ogni uso di Serial.
    void begin();

    int read() override;
    bool write(const char* data, size_t length) override;
};
