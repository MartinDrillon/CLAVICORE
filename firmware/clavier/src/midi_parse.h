#ifndef MIDI_PARSE_H
#define MIDI_PARSE_H

#include <stdbool.h>
#include <stdint.h>

// ADR-0032 : décodeurs MIDI purs, sans dépendance Pico SDK ni TinyUSB. Ils
// produisent un événement commun pour le flux DIN (octets) et les paquets
// USB-MIDI de 4 octets.

typedef enum {
    MIDI_EVENT_NONE = 0,
    MIDI_EVENT_NOTE_ON,
    MIDI_EVENT_NOTE_OFF,
    MIDI_EVENT_CC,
} midi_event_type_t;

typedef struct {
    midi_event_type_t type;
    uint8_t channel;  // 0..15 (canal MIDI 1..16)
    uint8_t data1;    // note ou numéro de CC
    uint8_t data2;    // vélocité ou valeur de CC
} midi_event_t;

// Parseur de flux d'octets (DIN). Gère le Running Status, normalise un
// Note On de vélocité 0 en Note Off, tolère les octets System Real-Time
// (0xF8..0xFF) sans casser le message en cours, et consomme sans
// désynchronisation les SysEx et les autres messages système/canal non gérés.
typedef struct {
    uint8_t running_status;  // 0 = aucun Running Status
    uint8_t data[2];
    uint8_t data_count;
    bool in_sysex;
} midi_stream_parser_t;

void midi_stream_parser_init(midi_stream_parser_t *parser);

// Consomme un octet. Retourne true et remplit `event` si un événement géré
// (Note On, Note Off, CC) est complet.
bool midi_stream_parser_feed(midi_stream_parser_t *parser, uint8_t byte,
                             midi_event_t *event);

// Décode un paquet USB-MIDI de 4 octets. Retourne true et remplit `event` si
// le paquet transporte un Note On, un Note Off (ou Note On vel 0) ou un CC.
bool midi_usb_packet_decode(const uint8_t packet[4], midi_event_t *event);

#endif
