#include "midi.h"

#include "tusb.h"

static bool s_was_mounted = false;
static bool s_disconnect_pending = false;

void midi_init(void) {
    tusb_init();
    s_was_mounted = false;
    s_disconnect_pending = false;
}

void midi_task(void) {
    bool mounted;

    tud_task();

    mounted = tud_mounted();
    if (s_was_mounted && !mounted) {
        s_disconnect_pending = true;
    }
    s_was_mounted = mounted;
}

bool midi_usb_take_disconnect(void) {
    const bool pending = s_disconnect_pending;

    s_disconnect_pending = false;
    return pending;
}

static bool midi_send_message(uint8_t status, uint8_t note, uint8_t velocity) {
    const uint8_t message[] = {status, note, velocity};

    if (!tud_mounted()) {
        return false;
    }

    return tud_midi_stream_write(0u, message, sizeof(message)) == sizeof(message);
}

bool midi_usb_note_on(uint8_t channel, uint8_t note, uint8_t velocity) {
    if (channel > 15u || note > 127u) {
        return false;
    }
    return midi_send_message((uint8_t)(0x90u | channel), note, velocity);
}

bool midi_usb_note_off(uint8_t channel, uint8_t note) {
    if (channel > 15u || note > 127u) {
        return false;
    }
    return midi_send_message((uint8_t)(0x80u | channel), note, 0u);
}

bool midi_note_on(uint8_t note, uint8_t velocity) {
    return midi_usb_note_on(0u, note, velocity);
}

bool midi_note_off(uint8_t note) {
    return midi_usb_note_off(0u, note);
}

uint8_t midi_usb_receive(midi_event_t *events, uint8_t max_events) {
    uint8_t count = 0u;
    uint8_t packets = 0u;

    if (events == NULL || max_events == 0u) {
        return 0u;
    }

    while (count < max_events && packets < max_events && tud_midi_available()) {
        uint8_t packet[4];

        ++packets;
        if (!tud_midi_packet_read(packet)) {
            break;
        }
        if (midi_usb_packet_decode(packet, &events[count])) {
            ++count;
        }
    }

    return count;
}
