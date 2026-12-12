// Tests unitaires hôte du protocole Raw HID v1 (ADR-0033). Module C pur :
// aucune dépendance Pico SDK ni TinyUSB.
#include <stdio.h>
#include <string.h>

#include "bridge_proto.h"

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_failures;                                                    \
            printf("ECHEC %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
        }                                                                    \
    } while (0)

static void make_header(uint8_t report[BRIDGE_REPORT_SIZE], uint8_t version,
                        uint8_t type, uint8_t payload_len) {
    memset(report, 0, BRIDGE_REPORT_SIZE);
    report[0] = version;
    report[1] = type;
    report[2] = payload_len;
}

static void test_decode_bad_headers(void) {
    bridge_message_t message;
    bridge_error_t error;
    uint8_t report[BRIDGE_REPORT_SIZE];

    CHECK(!bridge_decode_out(NULL, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_BAD_LENGTH);

    make_header(report, 0x02u, BRIDGE_MSG_GET_STATUS, 0u);
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_BAD_VERSION);
    CHECK(error.rejected_type == BRIDGE_MSG_GET_STATUS);

    make_header(report, BRIDGE_VERSION, 0x05u, 0u);
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_UNKNOWN_TYPE);
    CHECK(error.rejected_type == 0x05u);

    // Types IN renvoyés par l'hôte : rejetés comme type inconnu en OUT.
    make_header(report, BRIDGE_VERSION, BRIDGE_MSG_PHYS_KEY_EVENTS, 2u);
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_UNKNOWN_TYPE);

    make_header(report, BRIDGE_VERSION, BRIDGE_MSG_GET_STATUS, 0u);
    CHECK(!bridge_decode_out(report, 3u, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_BAD_LENGTH);
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE + 1u, &message, &error));
}

static void test_decode_virt_key_events(void) {
    bridge_message_t message;
    bridge_error_t error;
    uint8_t report[BRIDGE_REPORT_SIZE];

    make_header(report, BRIDGE_VERSION, BRIDGE_MSG_VIRT_KEY_EVENTS, 6u);
    report[3] = 1u;
    report[4] = 1u;
    report[5] = 84u;
    report[6] = 0u;
    report[7] = 42u;
    report[8] = 1u;

    CHECK(bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(message.type == BRIDGE_MSG_VIRT_KEY_EVENTS);
    CHECK(message.payload_len == 6u);
    CHECK(message.key_count == 3u);
    CHECK(message.keys[0].position == 1u && message.keys[0].pressed);
    CHECK(message.keys[1].position == 84u && !message.keys[1].pressed);
    CHECK(message.keys[2].position == 42u && message.keys[2].pressed);

    // Longueurs invalides : vide, impaire, au-delà de 60 octets utiles.
    make_header(report, BRIDGE_VERSION, BRIDGE_MSG_VIRT_KEY_EVENTS, 0u);
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_BAD_LENGTH);

    make_header(report, BRIDGE_VERSION, BRIDGE_MSG_VIRT_KEY_EVENTS, 3u);
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_BAD_LENGTH);

    make_header(report, BRIDGE_VERSION, BRIDGE_MSG_VIRT_KEY_EVENTS, 62u);
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_BAD_LENGTH);

    // Contenu invalide : position 0, position 85, appui 2.
    make_header(report, BRIDGE_VERSION, BRIDGE_MSG_VIRT_KEY_EVENTS, 2u);
    report[3] = 0u;
    report[4] = 1u;
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_BAD_POSITION);

    report[3] = 85u;
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_BAD_POSITION);

    report[3] = 12u;
    report[4] = 2u;
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_BAD_LENGTH);
}

static void test_decode_controls(void) {
    bridge_message_t message;
    bridge_error_t error;
    uint8_t report[BRIDGE_REPORT_SIZE];

    make_header(report, BRIDGE_VERSION, BRIDGE_MSG_VIRT_RELEASE_ALL, 0u);
    CHECK(bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(message.type == BRIDGE_MSG_VIRT_RELEASE_ALL);

    make_header(report, BRIDGE_VERSION, BRIDGE_MSG_VIRT_RELEASE_ALL, 1u);
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_BAD_LENGTH);

    make_header(report, BRIDGE_VERSION, BRIDGE_MSG_GET_STATUS, 0u);
    CHECK(bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));

    make_header(report, BRIDGE_VERSION, BRIDGE_MSG_SET_HOST_KBD, 1u);
    report[3] = 1u;
    CHECK(bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(message.host_kbd_enabled);

    report[3] = 0u;
    CHECK(bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(!message.host_kbd_enabled);

    report[3] = 2u;
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_BAD_LENGTH);

    make_header(report, BRIDGE_VERSION, BRIDGE_MSG_SET_HOST_KBD, 0u);
    CHECK(!bridge_decode_out(report, BRIDGE_REPORT_SIZE, &message, &error));
    CHECK(error.reason == BRIDGE_REASON_BAD_LENGTH);
}

static void test_encode_key_events(void) {
    bridge_key_event_t events[BRIDGE_MAX_PAIRS];
    bridge_message_t message;
    bridge_error_t error;
    uint8_t report[BRIDGE_REPORT_SIZE];

    events[0].position = 3u;
    events[0].pressed = true;
    events[1].position = 80u;
    events[1].pressed = false;

    memset(report, 0xAA, sizeof(report));
    CHECK(bridge_encode_key_events(report, sizeof(report),
                                   BRIDGE_MSG_PHYS_KEY_EVENTS, events, 2u));
    CHECK(report[0] == BRIDGE_VERSION);
    CHECK(report[1] == BRIDGE_MSG_PHYS_KEY_EVENTS);
    CHECK(report[2] == 4u);
    CHECK(report[3] == 3u && report[4] == 1u);
    CHECK(report[5] == 80u && report[6] == 0u);
    for (size_t index = 7u; index < BRIDGE_REPORT_SIZE; ++index) {
        CHECK(report[index] == 0u);
    }

    // Aller-retour via le décodeur VIRT.
    CHECK(bridge_encode_key_events(report, sizeof(report),
                                   BRIDGE_MSG_VIRT_KEY_EVENTS, events, 2u));
    CHECK(report[1] == BRIDGE_MSG_VIRT_KEY_EVENTS);
    CHECK(bridge_decode_out(report, sizeof(report), &message, &error));
    CHECK(message.key_count == 2u);
    CHECK(message.keys[0].position == 3u && message.keys[0].pressed);
    CHECK(message.keys[1].position == 80u && !message.keys[1].pressed);

    // Cas invalides, sans écriture du tampon.
    memset(report, 0xAA, sizeof(report));
    CHECK(!bridge_encode_key_events(report, sizeof(report),
                                    BRIDGE_MSG_PHYS_KEY_EVENTS, events, 0u));
    CHECK(!bridge_encode_key_events(report, sizeof(report),
                                    BRIDGE_MSG_PHYS_KEY_EVENTS, events,
                                    BRIDGE_MAX_PAIRS + 1u));
    CHECK(!bridge_encode_key_events(report, sizeof(report),
                                    BRIDGE_MSG_STATUS, events, 1u));
    CHECK(!bridge_encode_key_events(report, BRIDGE_REPORT_SIZE - 1u,
                                    BRIDGE_MSG_PHYS_KEY_EVENTS, events, 1u));

    events[0].position = 0u;
    CHECK(!bridge_encode_key_events(report, sizeof(report),
                                    BRIDGE_MSG_PHYS_KEY_EVENTS, events, 1u));
    events[0].position = 85u;
    CHECK(!bridge_encode_key_events(report, sizeof(report),
                                    BRIDGE_MSG_PHYS_KEY_EVENTS, events, 1u));
}

static void test_encode_status_and_error(void) {
    uint8_t report[BRIDGE_REPORT_SIZE];

    memset(report, 0xAA, sizeof(report));
    CHECK(bridge_encode_status(report, sizeof(report), true, false, true, false,
                               84u, 7u, 12u));
    CHECK(report[0] == BRIDGE_VERSION);
    CHECK(report[1] == BRIDGE_MSG_STATUS);
    CHECK(report[2] == 4u);
    CHECK(report[3] == 0x05u);
    CHECK(report[4] == 84u);
    CHECK(report[5] == 7u);
    CHECK(report[6] == 12u);
    CHECK(report[7] == 0u);

    CHECK(bridge_encode_status(report, sizeof(report), false, true, false, true,
                               84u, 0u, 0u));
    CHECK(report[3] == 0x0Au);

    CHECK(bridge_encode_protocol_error(report, sizeof(report),
                                       BRIDGE_MSG_VIRT_KEY_EVENTS,
                                       BRIDGE_REASON_REJECTED_IN_MODE));
    CHECK(report[1] == BRIDGE_MSG_PROTOCOL_ERROR);
    CHECK(report[2] == 2u);
    CHECK(report[3] == BRIDGE_MSG_VIRT_KEY_EVENTS);
    CHECK(report[4] == BRIDGE_REASON_REJECTED_IN_MODE);

    CHECK(!bridge_encode_status(report, 10u, false, false, false, false,
                                84u, 0u, 0u));
    CHECK(!bridge_encode_protocol_error(report, 10u, 0u, 0u));
}

int main(void) {
    test_decode_bad_headers();
    test_decode_virt_key_events();
    test_decode_controls();
    test_encode_key_events();
    test_encode_status_and_error();

    printf("test_bridge_proto: %d verifications, %d echecs\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
