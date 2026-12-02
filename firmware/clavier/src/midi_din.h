#ifndef MIDI_DIN_H
#define MIDI_DIN_H

#include <stdbool.h>
#include <stdint.h>

#include "midi_parse.h"

// ADR-0032 : pilote MIDI DIN sur UART1 (GPIO4 TX / GPIO5 RX), 31 250 bauds,
// 8N1, non inversé, sans contrôle de flux. Réception et émission strictement
// non bloquantes.

void midi_din_init(void);

// Consomme au plus `max_events` événements depuis le FIFO matériel, borné en
// octets lus par appel. Les SysEx et messages non gérés sont consommés par le
// parseur sans désynchronisation.
uint8_t midi_din_receive(midi_event_t *events, uint8_t max_events);

// Émission non bloquante. Un message de 3 octets est admis en entier ou
// abandonné en entier : jamais de message partiel, jamais d'attente.
bool midi_din_note_on(uint8_t channel, uint8_t note, uint8_t velocity);
bool midi_din_note_off(uint8_t channel, uint8_t note);

// Vide opportunément l'anneau TX vers le FIFO matériel, sans bloquer.
void midi_din_task(void);

#endif
