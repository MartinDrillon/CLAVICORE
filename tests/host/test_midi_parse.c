// Tests unitaires hôte des décodeurs MIDI purs (ADR-0032) : flux d'octets DIN
// (Running Status, Real-Time, SysEx, messages non gérés) et paquets USB-MIDI.
#include <stdio.h>

#include "midi_parse.h"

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

static midi_stream_parser_t g_parser;
static midi_event_t g_event;

static void parser_begin(void) {
    midi_stream_parser_init(&g_parser);
    g_event = (midi_event_t){0};
}

static bool feed(uint8_t byte) {
    return midi_stream_parser_feed(&g_parser, byte, &g_event);
}

static void test_note_on_off(void) {
    parser_begin();
    CHECK(!feed(0x90u));
    CHECK(!feed(60u));
    CHECK(feed(100u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_ON);
    CHECK(g_event.channel == 0u);
    CHECK(g_event.data1 == 60u);
    CHECK(g_event.data2 == 100u);

    CHECK(!feed(0x82u));
    CHECK(!feed(60u));
    CHECK(feed(0u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_OFF);
    CHECK(g_event.channel == 2u);
    CHECK(g_event.data1 == 60u);
}

static void test_note_on_velocity_zero_is_off(void) {
    parser_begin();
    CHECK(!feed(0x95u));
    CHECK(!feed(64u));
    CHECK(feed(0u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_OFF);
    CHECK(g_event.channel == 5u);
    CHECK(g_event.data1 == 64u);
}

static void test_control_change(void) {
    parser_begin();
    CHECK(!feed(0xB3u));
    CHECK(!feed(7u));
    CHECK(feed(100u));
    CHECK(g_event.type == MIDI_EVENT_CC);
    CHECK(g_event.channel == 3u);
    CHECK(g_event.data1 == 7u);
    CHECK(g_event.data2 == 100u);
}

static void test_running_status(void) {
    parser_begin();
    CHECK(!feed(0x90u));
    CHECK(!feed(60u));
    CHECK(feed(100u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_ON);
    CHECK(g_event.data1 == 60u);

    // Running Status : pas de nouveau statut.
    CHECK(!feed(62u));
    CHECK(feed(0u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_OFF);
    CHECK(g_event.data1 == 62u);
    CHECK(g_event.channel == 0u);

    CHECK(!feed(64u));
    CHECK(feed(80u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_ON);
    CHECK(g_event.data1 == 64u);
}

static void test_real_time_interleaved(void) {
    parser_begin();
    CHECK(!feed(0x90u));
    CHECK(!feed(0xF8u));  // clock
    CHECK(!feed(60u));
    CHECK(!feed(0xFEu));  // active sensing
    CHECK(feed(100u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_ON);
    CHECK(g_event.data1 == 60u);
    CHECK(g_event.channel == 0u);

    // Le Running Status survit aux messages Real-Time.
    CHECK(!feed(62u));
    CHECK(feed(0u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_OFF);
    CHECK(g_event.data1 == 62u);
}

static void test_sysex_long_then_note(void) {
    parser_begin();
    CHECK(!feed(0x90u));
    CHECK(!feed(60u));
    CHECK(feed(100u));

    CHECK(!feed(0xF0u));
    for (uint16_t i = 0u; i < 300u; ++i) {
        CHECK(!feed((uint8_t)(i & 0x7Fu)));
    }
    CHECK(!feed(0xF7u));

    // Le SysEx annule le Running Status : données seules ignorées.
    CHECK(!feed(62u));
    CHECK(!feed(100u));

    CHECK(!feed(0x90u));
    CHECK(!feed(62u));
    CHECK(feed(100u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_ON);
    CHECK(g_event.data1 == 62u);
}

static void test_sysex_with_real_time(void) {
    parser_begin();
    CHECK(!feed(0xF0u));
    CHECK(!feed(0x01u));
    CHECK(!feed(0xF8u));
    CHECK(!feed(0x02u));
    CHECK(!feed(0xF7u));

    CHECK(!feed(0x90u));
    CHECK(!feed(64u));
    CHECK(feed(90u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_ON);
    CHECK(g_event.data1 == 64u);
}

static void test_system_common_cancels_running_status(void) {
    parser_begin();
    CHECK(!feed(0x90u));
    CHECK(!feed(60u));
    CHECK(feed(100u));

    // MTC quarter frame (un octet de données) : annule le Running Status.
    CHECK(!feed(0xF1u));
    CHECK(!feed(0x00u));
    CHECK(!feed(62u));
    CHECK(!feed(100u));

    CHECK(!feed(0x90u));
    CHECK(!feed(62u));
    CHECK(feed(100u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_ON);
}

static void test_one_byte_channel_message(void) {
    // Program Change (0xC0) : 1 octet de données, ne désynchronise pas.
    parser_begin();
    CHECK(!feed(0xC4u));
    CHECK(!feed(5u));
    CHECK(!feed(60u));

    CHECK(!feed(0x90u));
    CHECK(!feed(60u));
    CHECK(feed(100u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_ON);
    CHECK(g_event.channel == 0u);
}

static void test_unsupported_channel_message(void) {
    parser_begin();
    // Polyphonic key pressure (0xA0) : 2 octets consommés, aucun événement.
    CHECK(!feed(0xA0u));
    CHECK(!feed(60u));
    CHECK(!feed(40u));

    CHECK(!feed(0x90u));
    CHECK(!feed(61u));
    CHECK(feed(80u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_ON);
}

static void test_interrupted_message_resets(void) {
    parser_begin();
    CHECK(!feed(0x90u));
    CHECK(!feed(60u));
    // Un nouveau statut remplace le message partiel sans produire d'événement.
    CHECK(!feed(0x80u));
    CHECK(!feed(60u));
    CHECK(feed(0u));
    CHECK(g_event.type == MIDI_EVENT_NOTE_OFF);
    CHECK(g_event.data1 == 60u);
}

static void test_data_without_status_ignored(void) {
    parser_begin();
    CHECK(!feed(60u));
    CHECK(!feed(100u));
    CHECK(!feed(0x00u));
}

static void test_usb_packets(void) {
    const uint8_t note_on[4] = {0x09u, 0x90u, 60u, 100u};
    const uint8_t note_on_vel0[4] = {0x09u, 0x92u, 61u, 0u};
    const uint8_t note_off[4] = {0x08u, 0x83u, 62u, 0u};
    const uint8_t cc[4] = {0x0Bu, 0xB5u, 123u, 0u};
    const uint8_t poly_pressure[4] = {0x0Au, 0xA0u, 60u, 40u};
    const uint8_t program_change[4] = {0x0Cu, 0xC0u, 5u, 0u};
    const uint8_t mismatch[4] = {0x09u, 0xB0u, 7u, 100u};
    const uint8_t bad_status[4] = {0x09u, 0x10u, 60u, 100u};

    CHECK(midi_usb_packet_decode(note_on, &g_event));
    CHECK(g_event.type == MIDI_EVENT_NOTE_ON);
    CHECK(g_event.channel == 0u);
    CHECK(g_event.data1 == 60u);
    CHECK(g_event.data2 == 100u);

    CHECK(midi_usb_packet_decode(note_on_vel0, &g_event));
    CHECK(g_event.type == MIDI_EVENT_NOTE_OFF);
    CHECK(g_event.channel == 2u);
    CHECK(g_event.data1 == 61u);

    CHECK(midi_usb_packet_decode(note_off, &g_event));
    CHECK(g_event.type == MIDI_EVENT_NOTE_OFF);
    CHECK(g_event.channel == 3u);
    CHECK(g_event.data1 == 62u);

    CHECK(midi_usb_packet_decode(cc, &g_event));
    CHECK(g_event.type == MIDI_EVENT_CC);
    CHECK(g_event.channel == 5u);
    CHECK(g_event.data1 == 123u);

    CHECK(!midi_usb_packet_decode(poly_pressure, &g_event));
    CHECK(!midi_usb_packet_decode(program_change, &g_event));
    CHECK(!midi_usb_packet_decode(mismatch, &g_event));
    CHECK(!midi_usb_packet_decode(bad_status, &g_event));
    CHECK(!midi_usb_packet_decode(NULL, &g_event));
}

int main(void) {
    test_note_on_off();
    test_note_on_velocity_zero_is_off();
    test_control_change();
    test_running_status();
    test_real_time_interleaved();
    test_sysex_long_then_note();
    test_sysex_with_real_time();
    test_system_common_cancels_running_status();
    test_one_byte_channel_message();
    test_unsupported_channel_message();
    test_interrupted_message_resets();
    test_data_without_status_ignored();
    test_usb_packets();

    printf("test_midi_parse: %d verifications, %d echecs\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
