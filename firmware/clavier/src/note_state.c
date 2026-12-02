#include "note_state.h"

#include <stddef.h>

static uint8_t clamp_midi_note(int16_t note) {
    if (note < 0) {
        return 0u;
    }
    if (note > 127) {
        return 127u;
    }
    return (uint8_t)note;
}

void note_state_init(note_state_t *state) {
    if (state != NULL) {
        *state = (note_state_t){0};
    }
}

bool note_state_press(note_state_t *state, const keycode_state_t *keycode_state,
                      uint8_t position, uint8_t base_midi_note, int8_t temp_direction,
                      int16_t momentary_delta, uint8_t *midi_note) {
    int16_t resolved_note;

    if (state == NULL || keycode_state == NULL || midi_note == NULL || position == 0u ||
        position > KEYMAP_POSITION_COUNT || base_midi_note > 127u) {
        return false;
    }

    // ADR-0029 §6 : note physique → armure/surcouche ALT → TEMP → transposition
    // → bornage. Le delta TEMP porte sur la note déjà résolue.
    resolved_note = (int16_t)base_midi_note +
                    keycode_alteration_for_note(keycode_state, base_midi_note);
    if (temp_direction >= 0) {
        resolved_note += keycode_temp_delta((keycode_temp_t)temp_direction, resolved_note);
    }
    // ADR-0030 : la transposition momentanée du côté s'ajoute à la
    // transposition persistante, avant le bornage.
    resolved_note += keycode_transposition_for_position(keycode_state, position);
    resolved_note += momentary_delta;
    *midi_note = clamp_midi_note(resolved_note);
    if (!state->active[position]) {
        ++state->active_count;
    }
    state->midi_note[position] = *midi_note;
    state->active[position] = true;
    return true;
}

bool note_state_release(note_state_t *state, uint8_t position, uint8_t *midi_note) {
    if (state == NULL || midi_note == NULL || position == 0u ||
        position > KEYMAP_POSITION_COUNT || !state->active[position]) {
        return false;
    }

    *midi_note = state->midi_note[position];
    state->active[position] = false;
    if (state->active_count > 0u) {
        --state->active_count;
    }
    return true;
}

bool note_state_any_active(const note_state_t *state) {
    return state != NULL && state->active_count > 0u;
}

static bool note_state_position_valid(uint8_t position) {
    return position <= KEYMAP_POSITION_COUNT;
}

void note_state_set_local_contribute(note_state_t *state, uint8_t position, bool contributes) {
    if (state == NULL || !note_state_position_valid(position)) {
        return;
    }
    state->local_contribute[position] = contributes;
}

bool note_state_local_contributes(const note_state_t *state, uint8_t position) {
    if (state == NULL || !note_state_position_valid(position)) {
        return false;
    }
    return state->local_contribute[position];
}

void note_state_clear_local_contribute_all(note_state_t *state) {
    uint8_t position;

    if (state == NULL) {
        return;
    }
    for (position = 0u; position <= KEYMAP_POSITION_COUNT; ++position) {
        state->local_contribute[position] = false;
    }
}

void note_state_set_tx(note_state_t *state, uint8_t position, uint8_t note,
                       uint8_t channel, bool sent_usb, bool sent_din) {
    if (state == NULL || !note_state_position_valid(position)) {
        return;
    }
    state->tx_valid[position] = true;
    state->tx_note[position] = note;
    state->tx_channel[position] = channel;
    state->tx_sent_usb[position] = sent_usb;
    state->tx_sent_din[position] = sent_din;
}

bool note_state_get_tx(const note_state_t *state, uint8_t position, uint8_t *note,
                       uint8_t *channel, bool *sent_usb, bool *sent_din) {
    if (state == NULL || note == NULL || channel == NULL || sent_usb == NULL ||
        sent_din == NULL || !note_state_position_valid(position) ||
        !state->tx_valid[position]) {
        return false;
    }

    *note = state->tx_note[position];
    *channel = state->tx_channel[position];
    *sent_usb = state->tx_sent_usb[position];
    *sent_din = state->tx_sent_din[position];
    return true;
}

void note_state_clear_tx(note_state_t *state, uint8_t position) {
    if (state == NULL || !note_state_position_valid(position)) {
        return;
    }
    state->tx_valid[position] = false;
    state->tx_note[position] = 0u;
    state->tx_channel[position] = 0u;
    state->tx_sent_usb[position] = false;
    state->tx_sent_din[position] = false;
}