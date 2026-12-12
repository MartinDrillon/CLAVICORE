#include "usb_bridge.h"

#include <string.h>

#include "bridge_proto.h"
#include "tusb.h"

// Profondeur volontairement bornée : la boucle principale draine quelques
// trames par tour (ADR-0033 IMP-002), une file pleine est signalée par le
// retour false de usb_bridge_send_report(), jamais silencieuse.
#define BRIDGE_RX_QUEUE_DEPTH 16u
#define BRIDGE_TX_QUEUE_DEPTH 8u

static uint8_t s_rx_queue[BRIDGE_RX_QUEUE_DEPTH][BRIDGE_REPORT_SIZE];
static uint8_t s_rx_head;
static uint8_t s_rx_tail;

static uint8_t s_tx_queue[BRIDGE_TX_QUEUE_DEPTH][BRIDGE_REPORT_SIZE];
static uint8_t s_tx_head;
static uint8_t s_tx_tail;

void usb_bridge_init(void) {
    usb_bridge_reset();
}

void usb_bridge_reset(void) {
    s_rx_head = 0u;
    s_rx_tail = 0u;
    s_tx_head = 0u;
    s_tx_tail = 0u;
}

bool usb_bridge_mounted(void) {
    return tud_mounted();
}

static void copy_report(uint8_t destination[BRIDGE_REPORT_SIZE],
                        const uint8_t *source, size_t length) {
    size_t copy_length = length;

    if (copy_length > BRIDGE_REPORT_SIZE) {
        copy_length = BRIDGE_REPORT_SIZE;
    }
    memset(destination, 0, BRIDGE_REPORT_SIZE);
    if (source != NULL && copy_length > 0u) {
        memcpy(destination, source, copy_length);
    }
}

bool usb_bridge_send_report(const uint8_t *report, size_t length) {
    const uint8_t next = (uint8_t)((s_tx_head + 1u) % BRIDGE_TX_QUEUE_DEPTH);

    if (report == NULL || length == 0u || length > BRIDGE_REPORT_SIZE) {
        return false;
    }
    if (next == s_tx_tail) {
        return false;
    }

    copy_report(s_tx_queue[s_tx_head], report, length);
    s_tx_head = next;
    return true;
}

void usb_bridge_task(void) {
    while (s_tx_tail != s_tx_head && tud_hid_ready()) {
        if (!tud_hid_report(0u, s_tx_queue[s_tx_tail], BRIDGE_REPORT_SIZE)) {
            break;
        }
        s_tx_tail = (uint8_t)((s_tx_tail + 1u) % BRIDGE_TX_QUEUE_DEPTH);
    }
}

uint8_t usb_bridge_receive(uint8_t *reports, uint8_t max_reports) {
    uint8_t count = 0u;

    if (reports == NULL) {
        return 0u;
    }

    while (s_rx_tail != s_rx_head && count < max_reports) {
        memcpy(&reports[(size_t)count * BRIDGE_REPORT_SIZE],
               s_rx_queue[s_rx_tail], BRIDGE_REPORT_SIZE);
        s_rx_tail = (uint8_t)((s_rx_tail + 1u) % BRIDGE_RX_QUEUE_DEPTH);
        ++count;
    }
    return count;
}

// Appelé par TinyUSB à la réception d'un SET_REPORT ou d'un paquet OUT. Ne
// bloque jamais : si l'anneau RX est plein, la trame est perdue et la boucle
// principale le constate indirectement par l'absence d'événement. La profondeur
// de 16 trames couvre largement le drainage borné de chaque tour.
void tud_hid_set_report_cb(uint8_t instance, uint8_t report_id,
                           hid_report_type_t report_type,
                           uint8_t const *buffer, uint16_t bufsize) {
    const uint8_t next = (uint8_t)((s_rx_head + 1u) % BRIDGE_RX_QUEUE_DEPTH);

    (void)instance;
    (void)report_id;
    if (report_type != HID_REPORT_TYPE_OUTPUT || buffer == NULL || bufsize == 0u) {
        return;
    }
    if (next == s_rx_tail) {
        return;
    }

    copy_report(s_rx_queue[s_rx_head], buffer, (size_t)bufsize);
    s_rx_head = next;
}

// GET_REPORT n'est pas utilisé par le protocole v1 (aucun état de rapport à
// relire) : renvoyer des zéros évite un STALL qui ferait échouer l'énumération
// de certains clients Raw HID.
uint16_t tud_hid_get_report_cb(uint8_t instance, uint8_t report_id,
                               hid_report_type_t report_type,
                               uint8_t *buffer, uint16_t reqlen) {
    uint16_t length = reqlen;

    (void)instance;
    (void)report_id;
    (void)report_type;
    if (buffer == NULL) {
        return 0u;
    }
    if (length > BRIDGE_REPORT_SIZE) {
        length = BRIDGE_REPORT_SIZE;
    }
    memset(buffer, 0, length);
    return length;
}
