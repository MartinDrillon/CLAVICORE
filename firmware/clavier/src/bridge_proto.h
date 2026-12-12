#ifndef BRIDGE_PROTO_H
#define BRIDGE_PROTO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ADR-0033 : protocole binaire Raw HID v1 entre le Clavicore et le compagnon
// PC. Module C pur, sans dépendance Pico SDK ni TinyUSB, testable sur hôte.

#define BRIDGE_REPORT_SIZE 64u
#define BRIDGE_VERSION 0x01u
#define BRIDGE_MAX_PAYLOAD 61u
#define BRIDGE_MAX_PAIRS 30u
#define BRIDGE_MAX_POSITION 84u

typedef enum {
    // Hôte PC -> Clavicore.
    BRIDGE_MSG_VIRT_KEY_EVENTS = 0x01,
    BRIDGE_MSG_VIRT_RELEASE_ALL = 0x02,
    BRIDGE_MSG_GET_STATUS = 0x03,
    BRIDGE_MSG_SET_HOST_KBD = 0x04,
    // Clavicore -> hôte PC.
    BRIDGE_MSG_PHYS_KEY_EVENTS = 0x81,
    BRIDGE_MSG_STATUS = 0x82,
    BRIDGE_MSG_PROTOCOL_ERROR = 0x83,
} bridge_msg_type_t;

typedef enum {
    BRIDGE_REASON_BAD_VERSION = 1,
    BRIDGE_REASON_UNKNOWN_TYPE = 2,
    BRIDGE_REASON_BAD_LENGTH = 3,
    BRIDGE_REASON_BAD_POSITION = 4,
    BRIDGE_REASON_REJECTED_IN_MODE = 5,
} bridge_error_reason_t;

typedef struct {
    uint8_t position;  // 1..BRIDGE_MAX_POSITION
    bool pressed;
} bridge_key_event_t;

typedef struct {
    uint8_t type;
    uint8_t payload_len;
    // VIRT_KEY_EVENTS : paires décodées et validées.
    uint8_t key_count;
    bridge_key_event_t keys[BRIDGE_MAX_PAIRS];
    // SET_HOST_KBD : état demandé.
    bool host_kbd_enabled;
} bridge_message_t;

typedef struct {
    uint8_t rejected_type;
    uint8_t reason;  // bridge_error_reason_t
} bridge_error_t;

// Décode une trame OUT de 64 octets. Valide version, type, longueur et
// contenu (positions 1..84, appui 0/1). En cas d'échec, `error` reçoit le type
// rejeté et le motif ; `message` est laissé à zéro.
bool bridge_decode_out(const uint8_t *report, size_t length,
                       bridge_message_t *message, bridge_error_t *error);

// Encode une trame KEY_EVENTS (PHYS ou VIRT). `count` doit être dans 1..30 et
// chaque position dans 1..84. La trame de 64 octets est entièrement écrite,
// octets non utilisés zéro-paddés. Retourne false sans rien écrire si une
// valeur est invalide ou si `length` < 64.
bool bridge_encode_key_events(uint8_t *report, size_t length, uint8_t msg_type,
                              const bridge_key_event_t *events, uint8_t count);

// Encode une trame STATUS (payload_len = 4).
bool bridge_encode_status(uint8_t *report, size_t length,
                          bool host_kbd_enabled, bool maintenance,
                          bool local_solenoids, bool usb_midi_out,
                          uint8_t keymap_position_count,
                          uint8_t virt_held_count, uint8_t phys_held_count);

// Encode une trame PROTOCOL_ERROR (payload_len = 2).
bool bridge_encode_protocol_error(uint8_t *report, size_t length,
                                  uint8_t rejected_type, uint8_t reason);

#endif
