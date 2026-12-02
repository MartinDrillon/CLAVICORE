#ifndef MIDI_ROUTER_H
#define MIDI_ROUTER_H

#include <stdbool.h>
#include <stdint.h>

#include "midi_parse.h"

// ADR-0032 : arbitre pur des solénoïdes (Local, USB IN, DIN IN) et état du
// routage MIDI. Aucune dépendance Pico SDK ni TinyUSB : testable sur hôte.
//
// Les sorties CAN sont observées via des callbacks : un Note On n'est émis
// qu'à la transition 0 -> >= 1 source active sur la note, un Note Off qu'à la
// transition >= 1 -> 0.

#define MIDI_ROUTER_BASE_NOTE 36u
#define MIDI_ROUTER_NOTE_COUNT 49u  // notes MIDI 36..84 (DO2..DO6)

typedef enum {
    MIDI_ROUTE_SOURCE_LOCAL = 0,
    MIDI_ROUTE_SOURCE_USB_IN = 1,
    MIDI_ROUTE_SOURCE_DIN_IN = 2,
} midi_route_source_t;

typedef struct {
    void (*note_on)(uint8_t note, void *context);
    void (*note_off)(uint8_t note, void *context);
    void *context;
} midi_router_callbacks_t;

typedef struct {
    // Routage configurable en RAM (défauts ADR-0032, jamais persistés).
    bool local_solenoids;
    bool usb_out;
    bool din_out;
    bool usb_in;
    bool din_in;
    uint8_t rx_channel;  // 0..15
    uint8_t tx_channel;  // 0..15

    // Arbitre multi-sources, indexé par note - MIDI_ROUTER_BASE_NOTE.
    uint8_t local_count[MIDI_ROUTER_NOTE_COUNT];
    bool usb_in_active[MIDI_ROUTER_NOTE_COUNT];
    bool din_in_active[MIDI_ROUTER_NOTE_COUNT];

    midi_router_callbacks_t callbacks;
} midi_router_t;

// Initialise les défauts (local_solenoids ON, usb_out ON, din_out OFF,
// usb_in ON, din_in ON, rx_channel 0, tx_channel 0) et les callbacks.
void midi_router_init(midi_router_t *router, const midi_router_callbacks_t *callbacks);

// Source locale : compteur de touches/combos tenant la note. Refusée si les
// solénoïdes locaux sont coupés ou si la note est hors 36..84.
bool midi_router_local_press(midi_router_t *router, uint8_t note);
bool midi_router_local_release(midi_router_t *router, uint8_t note);

// Réception USB IN / DIN IN. Ignorée en maintenance, si la source est coupée,
// ou si le canal ne correspond pas à rx_channel. Retourne true si l'événement
// est effectif (même si une autre source tenait déjà la note), pour permettre
// la mise à jour de last_note_event_ms.
bool midi_router_handle_event(midi_router_t *router, midi_route_source_t source,
                              const midi_event_t *event, bool maintenance);

// Purges anti-notes-collées. `purge_source` ne touche qu'une source ;
// `purge_rx` relâche USB IN et DIN IN ; `purge_all` relâche les trois.
void midi_router_purge_source(midi_router_t *router, midi_route_source_t source);
void midi_router_purge_rx(midi_router_t *router);
void midi_router_purge_all(midi_router_t *router);

// Réglages avec purge immédiate des sources coupées. Retourne true si la
// valeur a effectivement changé.
bool midi_router_set_local_solenoids(midi_router_t *router, bool enabled);
bool midi_router_set_usb_out(midi_router_t *router, bool enabled);
bool midi_router_set_din_out(midi_router_t *router, bool enabled);
bool midi_router_set_usb_in(midi_router_t *router, bool enabled);
bool midi_router_set_din_in(midi_router_t *router, bool enabled);
bool midi_router_set_rx_channel(midi_router_t *router, uint8_t channel);
bool midi_router_set_tx_channel(midi_router_t *router, uint8_t channel);

// Vrai si au moins une des 49 notes est tenue par une source.
bool midi_router_any_active(const midi_router_t *router);

#endif
