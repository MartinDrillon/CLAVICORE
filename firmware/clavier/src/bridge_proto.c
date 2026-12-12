#include "bridge_proto.h"

#include <string.h>

static bool bridge_fail(bridge_error_t *error, uint8_t rejected_type, uint8_t reason) {
    if (error != NULL) {
        error->rejected_type = rejected_type;
        error->reason = reason;
    }
    return false;
}

static bool bridge_is_out_type(uint8_t type) {
    switch (type) {
        case BRIDGE_MSG_VIRT_KEY_EVENTS:
        case BRIDGE_MSG_VIRT_RELEASE_ALL:
        case BRIDGE_MSG_GET_STATUS:
        case BRIDGE_MSG_SET_HOST_KBD:
            return true;
        default:
            return false;
    }
}

bool bridge_decode_out(const uint8_t *report, size_t length,
                       bridge_message_t *message, bridge_error_t *error) {
    const uint8_t *payload;
    uint8_t type;
    uint8_t payload_len;

    if (message == NULL) {
        return false;
    }
    *message = (bridge_message_t){0};
    if (error != NULL) {
        *error = (bridge_error_t){0};
    }

    if (report == NULL) {
        return bridge_fail(error, 0u, BRIDGE_REASON_BAD_LENGTH);
    }
    if (length < 4u || length > BRIDGE_REPORT_SIZE) {
        const uint8_t rejected_type = (length >= 2u) ? report[1] : 0u;

        return bridge_fail(error, rejected_type, BRIDGE_REASON_BAD_LENGTH);
    }
    if (report[0] != BRIDGE_VERSION) {
        return bridge_fail(error, report[1], BRIDGE_REASON_BAD_VERSION);
    }

    type = report[1];
    payload_len = report[2];
    if (!bridge_is_out_type(type)) {
        return bridge_fail(error, type, BRIDGE_REASON_UNKNOWN_TYPE);
    }
    if (payload_len > BRIDGE_MAX_PAYLOAD ||
        (size_t)payload_len + 3u > length) {
        return bridge_fail(error, type, BRIDGE_REASON_BAD_LENGTH);
    }

    payload = &report[3];
    message->type = type;
    message->payload_len = payload_len;

    switch (type) {
        case BRIDGE_MSG_VIRT_KEY_EVENTS: {
            const uint8_t count = (uint8_t)(payload_len / 2u);

            if (payload_len < 2u || payload_len > 60u ||
                (payload_len % 2u) != 0u) {
                return bridge_fail(error, type, BRIDGE_REASON_BAD_LENGTH);
            }

            for (uint8_t index = 0u; index < count; ++index) {
                const uint8_t position = payload[index * 2u];
                const uint8_t pressed = payload[index * 2u + 1u];

                if (position < 1u || position > BRIDGE_MAX_POSITION) {
                    return bridge_fail(error, type, BRIDGE_REASON_BAD_POSITION);
                }
                if (pressed > 1u) {
                    return bridge_fail(error, type, BRIDGE_REASON_BAD_LENGTH);
                }
                message->keys[index].position = position;
                message->keys[index].pressed = (pressed != 0u);
            }
            message->key_count = count;
            return true;
        }
        case BRIDGE_MSG_VIRT_RELEASE_ALL:
        case BRIDGE_MSG_GET_STATUS:
            if (payload_len != 0u) {
                return bridge_fail(error, type, BRIDGE_REASON_BAD_LENGTH);
            }
            return true;
        case BRIDGE_MSG_SET_HOST_KBD:
            if (payload_len != 1u || payload[0] > 1u) {
                return bridge_fail(error, type, BRIDGE_REASON_BAD_LENGTH);
            }
            message->host_kbd_enabled = (payload[0] != 0u);
            return true;
        default:
            return bridge_fail(error, type, BRIDGE_REASON_UNKNOWN_TYPE);
    }
}

static bool bridge_prepare(uint8_t *report, size_t length, uint8_t type,
                           uint8_t payload_len) {
    if (report == NULL || length < BRIDGE_REPORT_SIZE) {
        return false;
    }

    report[0] = BRIDGE_VERSION;
    report[1] = type;
    report[2] = payload_len;
    memset(&report[3], 0, BRIDGE_REPORT_SIZE - 3u);
    return true;
}

bool bridge_encode_key_events(uint8_t *report, size_t length, uint8_t msg_type,
                              const bridge_key_event_t *events, uint8_t count) {
    if (events == NULL || count == 0u || count > BRIDGE_MAX_PAIRS) {
        return false;
    }
    if (msg_type != BRIDGE_MSG_VIRT_KEY_EVENTS &&
        msg_type != BRIDGE_MSG_PHYS_KEY_EVENTS) {
        return false;
    }

    for (uint8_t index = 0u; index < count; ++index) {
        if (events[index].position < 1u ||
            events[index].position > BRIDGE_MAX_POSITION) {
            return false;
        }
    }

    if (!bridge_prepare(report, length, msg_type, (uint8_t)(count * 2u))) {
        return false;
    }
    for (uint8_t index = 0u; index < count; ++index) {
        report[3u + index * 2u] = events[index].position;
        report[4u + index * 2u] = events[index].pressed ? 1u : 0u;
    }
    return true;
}

bool bridge_encode_status(uint8_t *report, size_t length,
                          bool host_kbd_enabled, bool maintenance,
                          bool local_solenoids, bool usb_midi_out,
                          uint8_t keymap_position_count,
                          uint8_t virt_held_count, uint8_t phys_held_count) {
    uint8_t flags = 0u;

    if (!bridge_prepare(report, length, BRIDGE_MSG_STATUS, 4u)) {
        return false;
    }

    if (host_kbd_enabled) {
        flags |= 0x01u;
    }
    if (maintenance) {
        flags |= 0x02u;
    }
    if (local_solenoids) {
        flags |= 0x04u;
    }
    if (usb_midi_out) {
        flags |= 0x08u;
    }

    report[3] = flags;
    report[4] = keymap_position_count;
    report[5] = virt_held_count;
    report[6] = phys_held_count;
    return true;
}

bool bridge_encode_protocol_error(uint8_t *report, size_t length,
                                  uint8_t rejected_type, uint8_t reason) {
    if (!bridge_prepare(report, length, BRIDGE_MSG_PROTOCOL_ERROR, 2u)) {
        return false;
    }

    report[3] = rejected_type;
    report[4] = reason;
    return true;
}
