#include "position_arbiter.h"

#include <stddef.h>

static bool position_is_valid(uint8_t position) {
    return position >= 1u && position <= POSITION_ARBITER_POSITION_COUNT;
}

void position_arbiter_init(position_arbiter_t *arbiter) {
    if (arbiter == NULL) {
        return;
    }

    *arbiter = (position_arbiter_t){0};
}

static bool apply_source(bool *source_held, position_arbiter_t *arbiter,
                         uint8_t position, bool pressed,
                         position_arbiter_event_t *event) {
    bool effective;

    source_held[position] = pressed;
    effective = arbiter->phys_held[position] || arbiter->virt_held[position];
    if (effective == arbiter->effective_held[position]) {
        return false;
    }

    arbiter->effective_held[position] = effective;
    if (event != NULL) {
        event->position = position;
        event->pressed = effective;
    }
    return true;
}

bool position_arbiter_apply_phys(position_arbiter_t *arbiter, uint8_t position,
                                 bool pressed, position_arbiter_event_t *event) {
    if (arbiter == NULL || !position_is_valid(position)) {
        return false;
    }

    return apply_source(arbiter->phys_held, arbiter, position, pressed, event);
}

bool position_arbiter_apply_virt(position_arbiter_t *arbiter, uint8_t position,
                                 bool pressed, position_arbiter_event_t *event) {
    if (arbiter == NULL || !position_is_valid(position)) {
        return false;
    }

    return apply_source(arbiter->virt_held, arbiter, position, pressed, event);
}

uint8_t position_arbiter_release_all_virt(position_arbiter_t *arbiter,
                                          position_arbiter_event_t *events,
                                          uint8_t max_events) {
    uint8_t written = 0u;

    if (arbiter == NULL) {
        return 0u;
    }

    for (uint8_t position = 1u; position <= POSITION_ARBITER_POSITION_COUNT;
         ++position) {
        bool effective;

        if (!arbiter->virt_held[position]) {
            continue;
        }

        arbiter->virt_held[position] = false;
        effective = arbiter->phys_held[position];
        if (effective == arbiter->effective_held[position]) {
            continue;
        }

        arbiter->effective_held[position] = effective;
        if (events != NULL && written < max_events) {
            events[written].position = position;
            events[written].pressed = false;
            ++written;
        }
    }

    return written;
}

static uint8_t count_held(const bool *held) {
    uint8_t count = 0u;

    for (uint8_t position = 1u; position <= POSITION_ARBITER_POSITION_COUNT;
         ++position) {
        if (held[position]) {
            ++count;
        }
    }
    return count;
}

uint8_t position_arbiter_phys_held_count(const position_arbiter_t *arbiter) {
    if (arbiter == NULL) {
        return 0u;
    }
    return count_held(arbiter->phys_held);
}

uint8_t position_arbiter_virt_held_count(const position_arbiter_t *arbiter) {
    if (arbiter == NULL) {
        return 0u;
    }
    return count_held(arbiter->virt_held);
}

bool position_arbiter_is_effective(const position_arbiter_t *arbiter,
                                   uint8_t position) {
    if (arbiter == NULL || !position_is_valid(position)) {
        return false;
    }
    return arbiter->effective_held[position];
}
