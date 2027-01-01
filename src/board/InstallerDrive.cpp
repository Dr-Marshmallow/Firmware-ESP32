#include "InstallerDrive.h"

#include <USB.h>
#include <class/msc/msc_device.h>
#include <esp32-hal-tinyusb.h>
#include <esp_partition.h>

#include <algorithm>
#include <atomic>
#include <cstring>

namespace {
constexpr uint32_t kSectorSize = 2048;
// Il programma già installato si collega entro pochi secondi.
constexpr uint32_t kInsertDelayMs = 15000;

const esp_partition_t* partition = nullptr;
uint32_t sectorCount = 0;

// Le richieste SCSI arrivano dal task USB, l'inserimento dal ciclo principale.
std::atomic<bool> discPresent{false};
std::atomic<bool> discChanged{false};   // Da segnalare al comando TEST UNIT READY.
std::atomic<bool> eventPending{false};  // Da segnalare a GET EVENT STATUS.

/// Numero di settori dell'immagine ISO 9660, o zero se non è valida.
uint32_t readSectorCount() {
    // Descrittore del volume: settore 16, tipo 1, firma "CD001", dimensione all'offset 80.
    uint8_t descriptor[84];
    if (esp_partition_read(partition, 16 * kSectorSize, descriptor, sizeof(descriptor)) != ESP_OK ||
        descriptor[0] != 1 || std::memcmp(descriptor + 1, "CD001", 5) != 0) {
        return 0;
    }
    uint32_t sectors;
    std::memcpy(&sectors, descriptor + 80, sizeof(sectors));
    return sectors <= partition->size / kSectorSize ? sectors : 0;
}

uint16_t loadDescriptor(uint8_t* destination, uint8_t* interface) {
    const uint8_t name = tinyusb_add_string_descriptor("PC Deck Installer");
    const uint8_t endpoint = tinyusb_get_free_duplex_endpoint();
    if (endpoint == 0) return 0;
    const uint8_t descriptor[] = {TUD_MSC_DESCRIPTOR(
        *interface, name, endpoint, static_cast<uint8_t>(0x80 | endpoint), CFG_TUD_ENDPOINT_SIZE)};
    *interface += 1;
    std::memcpy(destination, descriptor, sizeof(descriptor));
    return sizeof(descriptor);
}

int32_t fail(uint8_t lun, uint8_t senseKey, uint8_t code) {
    tud_msc_set_sense(lun, senseKey, code, 0);
    return TUD_MSC_RET_ERROR;
}

void putBigEndian(uint8_t* out, uint32_t value, int bytes) {
    for (int i = bytes - 1; i >= 0; --i, value >>= 8) out[i] = static_cast<uint8_t>(value);
}

void putAddress(uint8_t* out, uint32_t sector, bool minutes) {
    if (!minutes) return putBigEndian(out, sector, 4);
    const uint32_t frames = sector + 150;  // Ogni CD inizia dopo due secondi, di 75 settori.
    out[0] = 0;
    out[1] = static_cast<uint8_t>(frames / 75 / 60);
    out[2] = static_cast<uint8_t>(frames / 75 % 60);
    out[3] = static_cast<uint8_t>(frames % 75);
}

/// Indice del disco: una sola traccia di dati, oppure una sola sessione.
int32_t readToc(const uint8_t* command, uint8_t* out) {
    const bool minutes = command[1] & 0x02;
    const uint8_t format = (command[2] & 0x0F) ? (command[2] & 0x0F) : command[9] >> 6;
    if (format > 1) return -1;
    const int32_t length = format == 0 ? 20 : 12;
    putBigEndian(out, static_cast<uint32_t>(length - 2), 2);
    out[2] = out[3] = 1;  // Prima e ultima traccia o sessione.
    out[5] = 0x14;        // Traccia di dati.
    out[6] = 1;
    putAddress(out + 8, 0, minutes);
    if (format == 0) {
        out[13] = 0x14;
        out[14] = 0xAA;  // Fine del disco.
        putAddress(out + 16, sectorCount, minutes);
    }
    return length;
}

/// Caratteristiche del lettore: un semplice CD-ROM.
int32_t getConfiguration(uint8_t* out) {
    const bool present = discPresent;
    putBigEndian(out, 12, 4);
    out[7] = present ? 0x08 : 0;  // Profilo attuale: CD-ROM.
    out[10] = 0x03;               // Elenco dei profili: persistente e attuale.
    out[11] = 4;
    out[13] = 0x08;
    out[14] = present;
    return 16;
}

/// Novità sul disco: così Windows si accorge dell'inserimento e della rimozione.
int32_t getEventStatus(const uint8_t* command, uint8_t* out) {
    constexpr uint8_t kMediaClass = 0x10;
    if (!(command[1] & 0x01)) return -1;  // Solo interrogazione, senza attese.
    out[3] = kMediaClass;
    if (!(command[4] & kMediaClass)) {
        out[1] = 2;
        out[2] = 0x80;  // Nessuna delle categorie richieste è gestita.
        return 4;
    }
    const bool present = discPresent;
    out[1] = 6;
    out[2] = 0x04;
    if (eventPending.exchange(false)) out[4] = present ? 2 : 3;  // Inserito o tolto.
    out[5] = present ? 0x02 : 0;
    return 8;
}

int32_t readDiscInformation(uint8_t* out) {
    out[1] = 32;
    out[2] = 0x0E;  // Disco e sessione completi.
    out[3] = out[4] = out[5] = out[6] = 1;
    return 34;
}

int32_t modeSense(const uint8_t* command, uint8_t* out) {
    constexpr uint8_t kCapabilitiesPage = 0x2A;
    const uint8_t page = command[2] & 0x3F;
    int32_t length = 8;
    if (page == kCapabilitiesPage || page == 0x3F) {
        out[8] = kCapabilitiesPage;
        out[9] = 20;
        out[14] = 0x28;  // Cassetto, con espulsione.
        length += 22;
    }
    putBigEndian(out, static_cast<uint32_t>(length - 2), 2);
    return length;
}
}  // namespace

// --- Richieste del PC, gestite da TinyUSB ------------------------------------

extern "C" {
uint32_t tud_msc_inquiry2_cb(uint8_t, scsi_inquiry_resp_t* response, uint32_t) {
    response->peripheral_device_type = 0x05;  // CD-ROM.
    response->is_removable = 1;
    std::memcpy(response->vendor_id, "ESP32   ", 8);
    std::memcpy(response->product_id, "PC Deck         ", 16);
    std::memcpy(response->product_rev, "1.0 ", 4);
    return sizeof(*response);
}

void tud_msc_inquiry_cb(uint8_t, uint8_t[8], uint8_t[16], uint8_t[4]) {}

bool tud_msc_test_unit_ready_cb(uint8_t lun) {
    if (!discPresent) {
        fail(lun, SCSI_SENSE_NOT_READY, 0x3A);  // Disco assente.
        return false;
    }
    if (discChanged.exchange(false)) {
        fail(lun, SCSI_SENSE_UNIT_ATTENTION, 0x28);  // Disco appena inserito.
        return false;
    }
    return true;
}

void tud_msc_capacity_cb(uint8_t, uint32_t* count, uint16_t* size) {
    *count = discPresent ? sectorCount : 0;
    *size = discPresent ? kSectorSize : 0;
}

bool tud_msc_start_stop_cb(uint8_t, uint8_t, bool start, bool eject) {
    if (eject && !start) discPresent = false;
    return true;
}

bool tud_msc_is_writable_cb(uint8_t) { return false; }

int32_t tud_msc_read10_cb(uint8_t lun, uint32_t sector, uint32_t offset, void* buffer,
                          uint32_t size) {
    if (!discPresent) return fail(lun, SCSI_SENSE_NOT_READY, 0x3A);
    const size_t address = static_cast<size_t>(sector) * kSectorSize + offset;
    if (esp_partition_read(partition, address, buffer, size) != ESP_OK) {
        return fail(lun, SCSI_SENSE_MEDIUM_ERROR, 0x11);
    }
    return static_cast<int32_t>(size);
}

int32_t tud_msc_write10_cb(uint8_t, uint32_t, uint32_t, uint8_t*, uint32_t) {
    return TUD_MSC_RET_ERROR;
}

int32_t tud_msc_scsi_cb(uint8_t lun, const uint8_t command[16], void* buffer, uint16_t size) {
    uint8_t out[40] = {};
    int32_t length = -1;
    uint32_t allowed = (static_cast<uint32_t>(command[7]) << 8) | command[8];
    switch (command[0]) {
        case 0x43:
        case 0x51:
            if (!discPresent) return fail(lun, SCSI_SENSE_NOT_READY, 0x3A);
            length = command[0] == 0x43 ? readToc(command, out) : readDiscInformation(out);
            break;
        case 0x46:
            length = getConfiguration(out);
            break;
        case 0x4A:
            length = getEventStatus(command, out);
            break;
        case 0x5A:
            length = modeSense(command, out);
            break;
        case SCSI_CMD_PREVENT_ALLOW_MEDIUM_REMOVAL:
            return 0;
        default:
            return fail(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20);  // Comando sconosciuto.
    }
    if (length < 0) return fail(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x24);  // Parametro non valido.
    length = static_cast<int32_t>(
        std::min({static_cast<uint32_t>(length), allowed, static_cast<uint32_t>(size)}));
    std::memcpy(buffer, out, static_cast<size_t>(length));
    return length;
}
}

// --- Inserimento del disco ---------------------------------------------------

void InstallerDrive::begin() {
    partition = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY,
                                         "installer");
    if (partition) sectorCount = readSectorCount();
    available_ = sectorCount > 0 &&
                 tinyusb_enable_interface(USB_INTERFACE_MSC, TUD_MSC_DESC_LEN, loadDescriptor) ==
                     ESP_OK;
}

void InstallerDrive::update(uint32_t nowMs, bool pcConnected) {
    if (!available_) return;
    const bool mounted = USB;
    if (mounted != mounted_) {
        // Un nuovo collegamento può essere con un altro PC.
        mounted_ = mounted;
        mountedMs_ = nowMs;
        installed_ = false;
        discPresent = false;
    }
    if (!mounted || installed_) return;
    if (pcConnected) {
        installed_ = true;
        eventPending = discPresent.exchange(false);
    } else if (mountedMs_ != 0 && nowMs - mountedMs_ >= kInsertDelayMs) {
        mountedMs_ = 0;  // Una volta sola: se l'utente lo espelle non ricompare.
        discPresent = true;
        discChanged = true;
        eventPending = true;
    }
}
