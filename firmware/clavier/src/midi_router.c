#include "midi_router.h"

#include <stddef.h>

static bool midi_router_note_in_range(uint8_t note) {
    return note >= MIDI_ROUTER_BASE_NOTE &&
           note < (uint8_t)(MIDI_ROUTER_BASE_NOTE + MIDI_ROUTER_NOTE_COUNT);
}

static uint8_t midi_router_index(uint8_t note) {
    return (uint8_t)(note - MIDI_ROUTER_BASE_NOTE);
}

// Vrai si au moins une source tient la note. Les transitions CAN sont
// calculées sur ce résultat global, pas sur la seule source modifiée.
static bool midi_router_index_active(const midi_router_t *router, uint8_t index) {
    return router->local_count[index] != 0u || router->usb_in_active[index] ||
           router->din_in_active[index];
}

static void midi_router_emit_on(midi_router_t *router, uint8_t note) {
    if (router->callbacks.note_on != NULL) {
        router->callbacks.note_on(note, router->callbacks.context);
    }
}

static void midi_router_emit_off(midi_router_t *router, uint8_t note) {
    if (router->callbacks.note_off != NULL) {
        router->callbacks.note_off(note, router->callbacks.context);
    }
}

void midi_router_init(midi_router_t *router, const midi_router_callbacks_t *callbacks) {
    if (router == NULL) {
        return;
    }

    *router = (midi_router_t){0};
    router->local_solenoids = true;
    router->usb_out = true;
    router->din_out = false;
    router->usb_in = true;
    router->din_in = true;
    router->rx_channel = 0u;
    router->tx_channel = 0u;

    if (callbacks != NULL) {
        router->callbacks = *callbacks;
    }
}

bool midi_router_local_press(midi_router_t *router, uint8_t note) {
    uint8_t index;

    if (router == NULL || !router->local_solenoids || !midi_router_note_in_range(note)) {
        return false;
    }

    index = midi_router_index(note);
    {
        const bool was_active = midi_router_index_active(router, index);

        if (router->local_count[index] < 255u) {
            ++router->local_count[index];
        }
        if (!was_active && midi_router_index_active(router, index)) {
            midi_router_emit_on(router, note);
        }
    }
    return true;
}

bool midi_router_local_release(midi_router_t *router, uint8_t note) {
    uint8_t index;

    if (router == NULL || !midi_router_note_in_range(note)) {
        return false;
    }

    index = midi_router_index(note);
    if (router->local_count[index] == 0u) {
        return false;
    }

    {
        const bool was_active = midi_router_index_active(router, index);

        --router->local_count[index];
        if (was_active && !midi_router_index_active(router, index)) {
            midi_router_emit_off(router, note);
        }
    }
    return true;
}

void midi_router_purge_source(midi_router_t *router, midi_route_source_t source) {
    uint8_t index;

    if (router == NULL) {
        return;
    }

    for (index = 0u; index < MIDI_ROUTER_NOTE_COUNT; ++index) {
        const uint8_t note = (uint8_t)(MIDI_ROUTER_BASE_NOTE + index);
        const bool was_active = midi_router_index_active(router, index);

        switch (source) {
            case MIDI_ROUTE_SOURCE_LOCAL:
                router->local_count[index] = 0u;
                break;
            case MIDI_ROUTE_SOURCE_USB_IN:
                router->usb_in_active[index] = false;
                break;
            case MIDI_ROUTE_SOURCE_DIN_IN:
                router->din_in_active[index] = false;
                break;
            default:
                break;
        }

        if (was_active && !midi_router_index_active(router, index)) {
            midi_router_emit_off(router, note);
        }
    }
}

void midi_router_purge_rx(midi_router_t *router) {
    midi_router_purge_source(router, MIDI_ROUTE_SOURCE_USB_IN);
    midi_router_purge_source(router, MIDI_ROUTE_SOURCE_DIN_IN);
}

void midi_router_purge_all(midi_router_t *router) {
    midi_router_purge_source(router, MIDI_ROUTE_SOURCE_LOCAL);
    midi_router_purge_rx(router);
}

static bool midi_router_source_enabled(const midi_router_t *router,
                                       midi_route_source_t source) {
    if (source == MIDI_ROUTE_SOURCE_USB_IN) {
        return router->usb_in;
    }
    if (source == MIDI_ROUTE_SOURCE_DIN_IN) {
        return router->din_in;
    }
    return false;
}

bool midi_router_handle_event(midi_router_t *router, midi_route_source_t source,
                              const midi_event_t *event, bool maintenance) {
    uint8_t index;
    bool *active;
    bool was_active;
    bool turn_on;

    if (router == NULL || event == NULL || maintenance) {
        return false;
    }
    if (source == MIDI_ROUTE_SOURCE_LOCAL) {
        return false;
    }
    if (!midi_router_source_enabled(router, source)) {
        return false;
    }
    if (event->channel != router->rx_channel) {
        return false;
    }

    switch (event->type) {
        case MIDI_EVENT_NOTE_ON:
        case MIDI_EVENT_NOTE_OFF:
            if (!midi_router_note_in_range(event->data1)) {
                return false;
            }
            index = midi_router_index(event->data1);
            active = (source == MIDI_ROUTE_SOURCE_USB_IN)
                         ? &router->usb_in_active[index]
                         : &router->din_in_active[index];
            turn_on = (event->type == MIDI_EVENT_NOTE_ON) && (event->data2 != 0u);
            was_active = midi_router_index_active(router, index);
            *active = turn_on;
            if (!was_active && midi_router_index_active(router, index)) {
                midi_router_emit_on(router, event->data1);
            } else if (was_active && !midi_router_index_active(router, index)) {
                midi_router_emit_off(router, event->data1);
            }
            // Un Note On/Note Off répété reste un événement effectif.
            return true;

        case MIDI_EVENT_CC:
            if (event->data1 == 120u || event->data1 == 123u) {
                // All Sound Off / All Notes Off : seule la source concernée
                // est relâchée.
                midi_router_purge_source(router, source);
                return true;
            }
            return false;

        default:
            return false;
    }
}

bool midi_router_set_local_solenoids(midi_router_t *router, bool enabled) {
    if (router == NULL || router->local_solenoids == enabled) {
        return false;
    }
    router->local_solenoids = enabled;
    if (!enabled) {
        midi_router_purge_source(router, MIDI_ROUTE_SOURCE_LOCAL);
    }
    return true;
}

bool midi_router_set_usb_out(midi_router_t *router, bool enabled) {
    if (router == NULL || router->usb_out == enabled) {
        return false;
    }
    router->usb_out = enabled;
    return true;
}

bool midi_router_set_din_out(midi_router_t *router, bool enabled) {
    if (router == NULL || router->din_out == enabled) {
        return false;
    }
    router->din_out = enabled;
    return true;
}

bool midi_router_set_usb_in(midi_router_t *router, bool enabled) {
    if (router == NULL || router->usb_in == enabled) {
        return false;
    }
    router->usb_in = enabled;
    if (!enabled) {
        midi_router_purge_source(router, MIDI_ROUTE_SOURCE_USB_IN);
    }
    return true;
}

bool midi_router_set_din_in(midi_router_t *router, bool enabled) {
    if (router == NULL || router->din_in == enabled) {
        return false;
    }
    router->din_in = enabled;
    if (!enabled) {
        midi_router_purge_source(router, MIDI_ROUTE_SOURCE_DIN_IN);
    }
    return true;
}

bool midi_router_set_rx_channel(midi_router_t *router, uint8_t channel) {
    if (router == NULL || channel > 15u || router->rx_channel == channel) {
        return false;
    }
    // Relâcher les sources RX AVANT d'appliquer le nouveau canal.
    midi_router_purge_rx(router);
    router->rx_channel = channel;
    return true;
}

bool midi_router_set_tx_channel(midi_router_t *router, uint8_t channel) {
    if (router == NULL || channel > 15u || router->tx_channel == channel) {
        return false;
    }
    router->tx_channel = channel;
    return true;
}

bool midi_router_any_active(const midi_router_t *router) {
    uint8_t index;

    if (router == NULL) {
        return false;
    }

    for (index = 0u; index < MIDI_ROUTER_NOTE_COUNT; ++index) {
        if (router->local_count[index] != 0u || router->usb_in_active[index] ||
            router->din_in_active[index]) {
            return true;
        }
    }
    return false;
}
