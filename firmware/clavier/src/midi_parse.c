#include "midi_parse.h"

#include <stddef.h>

// Nombre d'octets de données attendus pour un statut canal donné (0x80..0xEF).
static uint8_t midi_status_data_count(uint8_t status) {
    const uint8_t type = (uint8_t)(status & 0xF0u);

    if (type == 0xC0u || type == 0xD0u) {
        return 1u;
    }
    return 2u;
}

void midi_stream_parser_init(midi_stream_parser_t *parser) {
    if (parser == NULL) {
        return;
    }
    *parser = (midi_stream_parser_t){0};
}

bool midi_stream_parser_feed(midi_stream_parser_t *parser, uint8_t byte,
                             midi_event_t *event) {
    uint8_t needed;
    uint8_t type;

    if (parser == NULL || event == NULL) {
        return false;
    }

    // System Real-Time : peut s'insérer n'importe où, y compris dans un SysEx
    // ou entre deux octets de données ; il ne change aucun état.
    if (byte >= 0xF8u) {
        return false;
    }

    if (parser->in_sysex) {
        if (byte == 0xF7u) {
            // Fin explicite du SysEx : le Running Status est déjà annulé.
            parser->in_sysex = false;
            parser->running_status = 0u;
            parser->data_count = 0u;
            return false;
        }
        if (byte < 0x80u) {
            // Données SysEx : consommées silencieusement.
            return false;
        }
        // Tout autre statut termine le SysEx ; il est traité ci-dessous.
        parser->in_sysex = false;
    }

    if (byte >= 0x80u) {
        if (byte >= 0xF0u) {
            // System Common : annule le Running Status. Les octets de données
            // éventuels (F1/F2/F3) sont ignorés puisque running_status = 0.
            parser->running_status = 0u;
            parser->data_count = 0u;
            if (byte == 0xF0u) {
                parser->in_sysex = true;
            }
            return false;
        }

        parser->running_status = byte;
        parser->data_count = 0u;
        return false;
    }

    // Octet de données.
    if (parser->running_status == 0u) {
        return false;
    }

    needed = midi_status_data_count(parser->running_status);
    parser->data[parser->data_count] = byte;
    ++parser->data_count;
    if (parser->data_count < needed) {
        return false;
    }
    parser->data_count = 0u;

    event->channel = (uint8_t)(parser->running_status & 0x0Fu);
    event->data1 = parser->data[0];
    event->data2 = (needed == 2u) ? parser->data[1] : 0u;

    type = (uint8_t)(parser->running_status & 0xF0u);
    if (type == 0x90u) {
        // Note On vel 0 = Note Off (équivalent standard).
        event->type = (event->data2 == 0u) ? MIDI_EVENT_NOTE_OFF : MIDI_EVENT_NOTE_ON;
        return true;
    }
    if (type == 0x80u) {
        event->type = MIDI_EVENT_NOTE_OFF;
        return true;
    }
    if (type == 0xB0u) {
        event->type = MIDI_EVENT_CC;
        return true;
    }

    // Autre message canal (aftertouch, program change, pitch bend) : consommé
    // sans produire d'événement, Running Status conservé.
    event->type = MIDI_EVENT_NONE;
    return false;
}

bool midi_usb_packet_decode(const uint8_t packet[4], midi_event_t *event) {
    uint8_t cin;
    uint8_t status;
    uint8_t type;

    if (packet == NULL || event == NULL) {
        return false;
    }

    cin = (uint8_t)(packet[0] & 0x0Fu);
    status = packet[1];
    if (status < 0x80u) {
        return false;
    }
    type = (uint8_t)(status & 0xF0u);

    // Seuls les paquets Note On (0x9), Note Off (0x8) et CC (0xB) sont gérés.
    if (cin != 0x09u && cin != 0x08u && cin != 0x0Bu) {
        return false;
    }
    if ((type == 0x90u && cin != 0x09u) ||
        (type == 0x80u && cin != 0x08u) ||
        (type == 0xB0u && cin != 0x0Bu)) {
        return false;
    }

    event->channel = (uint8_t)(status & 0x0Fu);
    event->data1 = packet[2];
    event->data2 = packet[3];

    if (type == 0x90u) {
        event->type = (event->data2 == 0u) ? MIDI_EVENT_NOTE_OFF : MIDI_EVENT_NOTE_ON;
        return true;
    }
    if (type == 0x80u) {
        event->type = MIDI_EVENT_NOTE_OFF;
        return true;
    }

    event->type = MIDI_EVENT_CC;
    return true;
}
