#ifndef NOTE_STATE_H
#define NOTE_STATE_H

#include <stdbool.h>
#include <stdint.h>

#include "keycode.h"
#include "keymap.h"

// L'index 0 est réservé à la note de sortie de combo (position physique 0) :
// elle n'est pas suivie par `active`, mais ses métadonnées ADR-0032 (LOCAL et
// TX) y sont mémorisées comme pour une position physique.
typedef struct {
    bool active[KEYMAP_POSITION_COUNT + 1u];
    uint8_t midi_note[KEYMAP_POSITION_COUNT + 1u];
    uint8_t active_count;
    // ADR-0032 : la position contribue-t-elle actuellement à la source LOCAL
    // de l'arbitre solénoïde ? Invalidée lors d'une coupure ONOFF_SOLENOID.
    bool local_contribute[KEYMAP_POSITION_COUNT + 1u];
    // Destination TX mémorisée au moment du Note On (note, canal, sorties).
    bool tx_valid[KEYMAP_POSITION_COUNT + 1u];
    uint8_t tx_note[KEYMAP_POSITION_COUNT + 1u];
    uint8_t tx_channel[KEYMAP_POSITION_COUNT + 1u];
    bool tx_sent_usb[KEYMAP_POSITION_COUNT + 1u];
    bool tx_sent_din[KEYMAP_POSITION_COUNT + 1u];
} note_state_t;

void note_state_init(note_state_t *state);
// ADR-0029 : temp_direction = KEYCODE_TEMP_FLAT/_SHARP si TEMP est actif,
// -1 sinon. Le delta TEMP est appliqué après l'armure/ALT, avant transposition.
// ADR-0030 : momentary_delta est la transposition temporaire du côté de la
// position, ajoutée dans la même étape que la transposition persistante,
// avant le bornage (0 en maintenance).
bool note_state_press(note_state_t *state, const keycode_state_t *keycode_state,
                      uint8_t position, uint8_t base_midi_note, int8_t temp_direction,
                      int16_t momentary_delta, uint8_t *midi_note);
bool note_state_release(note_state_t *state, uint8_t position, uint8_t *midi_note);
bool note_state_any_active(const note_state_t *state);

// ADR-0032 : métadonnées par position (0 = sortie de combo, 1..84 = physique).
void note_state_set_local_contribute(note_state_t *state, uint8_t position, bool contributes);
bool note_state_local_contributes(const note_state_t *state, uint8_t position);
void note_state_clear_local_contribute_all(note_state_t *state);

void note_state_set_tx(note_state_t *state, uint8_t position, uint8_t note,
                       uint8_t channel, bool sent_usb, bool sent_din);
bool note_state_get_tx(const note_state_t *state, uint8_t position, uint8_t *note,
                       uint8_t *channel, bool *sent_usb, bool *sent_din);
void note_state_clear_tx(note_state_t *state, uint8_t position);

#endif