#ifndef MIDI_H
#define MIDI_H

#include <stdbool.h>
#include <stdint.h>

#include "midi_parse.h"

#define MIDI_NOTE_VELOCITY 100u

void midi_init(void);
void midi_task(void);

// ADR-0032 : service de déconnexion USB (tud_mounted() true -> false). Retourne
// true une seule fois par transition pour purger la source USB IN.
bool midi_usb_take_disconnect(void);

// Émission USB-MIDI OUT sur un canal 0..15, non bloquante et best-effort.
bool midi_usb_note_on(uint8_t channel, uint8_t note, uint8_t velocity);
bool midi_usb_note_off(uint8_t channel, uint8_t note);

// Compatibilité (canal 1, 0 en encodage MIDI).
bool midi_note_on(uint8_t note, uint8_t velocity);
bool midi_note_off(uint8_t note);

// Drainage borné des paquets USB-MIDI entrants. Retourne le nombre
// d'événements gérés écrits dans `events` (au plus `max_events`).
uint8_t midi_usb_receive(midi_event_t *events, uint8_t max_events);

#endif
