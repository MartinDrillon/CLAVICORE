#include "midi_din.h"

#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/uart.h"

#include "hal/pinmap.generated.h"

#define MIDI_DIN_BAUD 31250u
#define MIDI_DIN_TX_RING_SIZE 256u
#define MIDI_DIN_RX_BYTES_PER_CALL 16u
#define MIDI_DIN_TX_BYTES_PER_CALL 32u

static uint8_t s_tx_ring[MIDI_DIN_TX_RING_SIZE];
static uint16_t s_tx_head;
static uint16_t s_tx_tail;
static uint16_t s_tx_count;
static midi_stream_parser_t s_parser;

void midi_din_init(void) {
    s_tx_head = 0u;
    s_tx_tail = 0u;
    s_tx_count = 0u;
    midi_stream_parser_init(&s_parser);

    gpio_set_function(PIN_TX_PICO_MIDI, GPIO_FUNC_UART);
    gpio_set_function(PIN_RX_PICO_MIDI, GPIO_FUNC_UART);

    uart_init(uart1, MIDI_DIN_BAUD);
    uart_set_format(uart1, 8, 1, UART_PARITY_NONE);
    uart_set_hw_flow(uart1, false, false);
    uart_set_fifo_enabled(uart1, true);
}

// Admet un message complet ou l'abandonne entièrement si l'anneau n'a pas la
// place nécessaire. Aucune écriture partielle.
static bool midi_din_queue(const uint8_t *bytes, uint8_t length) {
    uint16_t index;

    if (bytes == NULL || length == 0u) {
        return false;
    }
    if ((uint16_t)(MIDI_DIN_TX_RING_SIZE - s_tx_count) < (uint16_t)length) {
        return false;
    }

    for (index = 0u; index < (uint16_t)length; ++index) {
        s_tx_ring[s_tx_head] = bytes[index];
        s_tx_head = (uint16_t)((s_tx_head + 1u) % MIDI_DIN_TX_RING_SIZE);
    }
    s_tx_count = (uint16_t)(s_tx_count + (uint16_t)length);
    return true;
}

void midi_din_task(void) {
    uint16_t budget = MIDI_DIN_TX_BYTES_PER_CALL;

    while (s_tx_count > 0u && budget > 0u && uart_is_writable(uart1)) {
        uart_putc_raw(uart1, s_tx_ring[s_tx_tail]);
        s_tx_tail = (uint16_t)((s_tx_tail + 1u) % MIDI_DIN_TX_RING_SIZE);
        --s_tx_count;
        --budget;
    }
}

bool midi_din_note_on(uint8_t channel, uint8_t note, uint8_t velocity) {
    const uint8_t message[3] = {
        (uint8_t)(0x90u | (channel & 0x0Fu)),
        note,
        velocity,
    };

    if (channel > 15u || note > 127u) {
        return false;
    }
    if (!midi_din_queue(message, (uint8_t)sizeof(message))) {
        return false;
    }
    midi_din_task();
    return true;
}

bool midi_din_note_off(uint8_t channel, uint8_t note) {
    const uint8_t message[3] = {
        (uint8_t)(0x80u | (channel & 0x0Fu)),
        note,
        0u,
    };

    if (channel > 15u || note > 127u) {
        return false;
    }
    if (!midi_din_queue(message, (uint8_t)sizeof(message))) {
        return false;
    }
    midi_din_task();
    return true;
}

uint8_t midi_din_receive(midi_event_t *events, uint8_t max_events) {
    uint8_t count = 0u;
    uint8_t budget = MIDI_DIN_RX_BYTES_PER_CALL;

    if (events == NULL || max_events == 0u) {
        return 0u;
    }

    while (count < max_events && budget > 0u && uart_is_readable(uart1)) {
        const uint8_t byte = (uint8_t)uart_getc(uart1);

        --budget;
        if (midi_stream_parser_feed(&s_parser, byte, &events[count])) {
            ++count;
        }
    }

    return count;
}
