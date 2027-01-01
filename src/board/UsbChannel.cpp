#include "UsbChannel.h"

USBCDC usbSerial;

void UsbChannel::begin() {
    // Contiene la riga più lunga del protocollo anche se il ciclo principale è in ritardo.
    usbSerial.setRxBufferSize(2 * (PcLink::kMaxLine + 1));
    usbSerial.begin();
    // Se il PC non legge i dati si perdono, invece di bloccare l'interfaccia.
    usbSerial.setTxTimeoutMs(0);
}

int UsbChannel::read() { return usbSerial.read(); }

bool UsbChannel::write(const char* data, size_t length) {
    // Una riga scritta a metà sarebbe inutile: o tutta o niente.
    if (static_cast<size_t>(usbSerial.availableForWrite()) < length) return false;
    const bool sent = usbSerial.write(reinterpret_cast<const uint8_t*>(data), length) == length;
    usbSerial.flush();
    return sent;
}
