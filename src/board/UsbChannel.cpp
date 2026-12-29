#include "UsbChannel.h"

#include <Arduino.h>

void UsbChannel::begin() {
    // Contiene la riga più lunga del protocollo anche se il ciclo principale è in ritardo.
    Serial.setRxBufferSize(2 * (PcLink::kMaxLine + 1));
    Serial.begin(115200);
    // Se il PC non legge i dati si perdono, invece di bloccare l'interfaccia.
    Serial.setTxTimeoutMs(0);
}

int UsbChannel::read() { return Serial.read(); }

bool UsbChannel::write(const char* data, size_t length) {
    // Una riga scritta a metà sarebbe inutile: o tutta o niente.
    if (static_cast<size_t>(Serial.availableForWrite()) < length) return false;
    return Serial.write(reinterpret_cast<const uint8_t*>(data), length) == length;
}
