// Tests unitaires hôte des keycodes de commande MIDI (ADR-0032). Aucune
// position de keymap n'est supposée : on vérifie l'encodage, les kinds et les
// noms publics.
#include <stdio.h>
#include <string.h>

#include "keycode.h"

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_failures;                                                    \
            printf("ECHEC %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
        }                                                                    \
    } while (0)

static const uint16_t k_listen_values[16] = {
    midi_listen_1,  midi_listen_2,  midi_listen_3,  midi_listen_4,
    midi_listen_5,  midi_listen_6,  midi_listen_7,  midi_listen_8,
    midi_listen_9,  midi_listen_10, midi_listen_11, midi_listen_12,
    midi_listen_13, midi_listen_14, midi_listen_15, midi_listen_16,
};

static const uint16_t k_send_values[16] = {
    midi_send_1,  midi_send_2,  midi_send_3,  midi_send_4,
    midi_send_5,  midi_send_6,  midi_send_7,  midi_send_8,
    midi_send_9,  midi_send_10, midi_send_11, midi_send_12,
    midi_send_13, midi_send_14, midi_send_15, midi_send_16,
};

static const char *const k_listen_names[16] = {
    "MIDI_LISTEN_1",  "MIDI_LISTEN_2",  "MIDI_LISTEN_3",  "MIDI_LISTEN_4",
    "MIDI_LISTEN_5",  "MIDI_LISTEN_6",  "MIDI_LISTEN_7",  "MIDI_LISTEN_8",
    "MIDI_LISTEN_9",  "MIDI_LISTEN_10", "MIDI_LISTEN_11", "MIDI_LISTEN_12",
    "MIDI_LISTEN_13", "MIDI_LISTEN_14", "MIDI_LISTEN_15", "MIDI_LISTEN_16",
};

static const char *const k_send_names[16] = {
    "MIDI_SEND_1",  "MIDI_SEND_2",  "MIDI_SEND_3",  "MIDI_SEND_4",
    "MIDI_SEND_5",  "MIDI_SEND_6",  "MIDI_SEND_7",  "MIDI_SEND_8",
    "MIDI_SEND_9",  "MIDI_SEND_10", "MIDI_SEND_11", "MIDI_SEND_12",
    "MIDI_SEND_13", "MIDI_SEND_14", "MIDI_SEND_15", "MIDI_SEND_16",
};

static void test_enum_values_preserved(void) {
    // Les kinds 0..15 ne sont jamais renumérotés.
    CHECK(KEYCODE_NONE == 0);
    CHECK(KEYCODE_NOTE == 1);
    CHECK(KEYCODE_CLE == 12);
    CHECK(KEYCODE_TEMP == 13);
    CHECK(KEYCODE_TEMP_TRANSPOSE_ST == 14);
    CHECK(KEYCODE_TEMP_TRANSPOSE_OCT == 15);

    // ADR-0032 : nouveaux kinds en fin d'enum.
    CHECK(KEYCODE_ONOFF_SOLENOID == 16);
    CHECK(KEYCODE_ONOFF_USB_OUT == 17);
    CHECK(KEYCODE_ONOFF_DIN_OUT == 18);
    CHECK(KEYCODE_ONOFF_USB_IN_SOLENOID == 19);
    CHECK(KEYCODE_ONOFF_DIN_IN_SOLENOID == 20);
    CHECK(KEYCODE_MIDI_LISTEN == 21);
    CHECK(KEYCODE_MIDI_SEND == 22);

    // ADR-0033 : mode Clavier PC, ajouté en fin d'enum.
    CHECK(KEYCODE_HOST_KBD == 23);
}

static void test_host_kbd_keycode(void) {
    keycode_state_t state;

    CHECK(host_kbd == 0x1700u);
    CHECK(((host_kbd >> 8u) & 0xFFu) == (uint16_t)KEYCODE_HOST_KBD);
    CHECK((host_kbd & 0xFFu) == 0u);
    CHECK(strcmp(keycode_name(KEYCODE_BEHAVIOR(KEYCODE_HOST_KBD)),
                 "HOST_KBD") == 0);
    CHECK(keycode_is_behavior(KEYCODE_BEHAVIOR(KEYCODE_HOST_KBD)));

    // keycode_press reste inerte : la bascule vit dans main.c.
    keycode_state_init(&state);
    keycode_press(&state, KEYCODE_BEHAVIOR(KEYCODE_HOST_KBD));
    CHECK(state.global_semitones == 0);
    CHECK(state.left_octaves == 0);
    CHECK(state.right_octaves == 0);
    CHECK(state.change_counter == 0u);
    CHECK(state.armure_change == 0u);
}

static void test_toggle_macros(void) {
    CHECK(onoff_solenoid == 0x1000u);
    CHECK(onoff_usb_out == 0x1100u);
    CHECK(onoff_din_out == 0x1200u);
    CHECK(onoff_usb_in_solenoid == 0x1300u);
    CHECK(onoff_din_in_solenoid == 0x1400u);

    CHECK(((onoff_solenoid >> 8u) & 0xFFu) == (uint16_t)KEYCODE_ONOFF_SOLENOID);
    CHECK(((onoff_usb_out >> 8u) & 0xFFu) == (uint16_t)KEYCODE_ONOFF_USB_OUT);
    CHECK(((onoff_din_out >> 8u) & 0xFFu) == (uint16_t)KEYCODE_ONOFF_DIN_OUT);
    CHECK(((onoff_usb_in_solenoid >> 8u) & 0xFFu) ==
          (uint16_t)KEYCODE_ONOFF_USB_IN_SOLENOID);
    CHECK(((onoff_din_in_solenoid >> 8u) & 0xFFu) ==
          (uint16_t)KEYCODE_ONOFF_DIN_IN_SOLENOID);
}

static void test_channel_macros(void) {
    for (uint8_t index = 0u; index < 16u; ++index) {
        CHECK(((k_listen_values[index] >> 8u) & 0xFFu) ==
              (uint16_t)KEYCODE_MIDI_LISTEN);
        CHECK((k_listen_values[index] & 0xFFu) == (uint16_t)index);
        CHECK(((k_send_values[index] >> 8u) & 0xFFu) ==
              (uint16_t)KEYCODE_MIDI_SEND);
        CHECK((k_send_values[index] & 0xFFu) == (uint16_t)index);
    }

    // L'encodage 16 bits (kind << 8) | value est conservé.
    CHECK(midi_listen_1 == KEYCODE_STORAGE_PACK(KEYCODE_MIDI_LISTEN, 0u));
    CHECK(midi_listen_16 == KEYCODE_STORAGE_PACK(KEYCODE_MIDI_LISTEN, 15u));
    CHECK(midi_send_1 == KEYCODE_STORAGE_PACK(KEYCODE_MIDI_SEND, 0u));
    CHECK(midi_send_16 == KEYCODE_STORAGE_PACK(KEYCODE_MIDI_SEND, 15u));
}

static void test_names(void) {
    CHECK(strcmp(keycode_name(KEYCODE_BEHAVIOR(KEYCODE_ONOFF_SOLENOID)),
                 "ONOFF_SOLENOID") == 0);
    CHECK(strcmp(keycode_name(KEYCODE_BEHAVIOR(KEYCODE_ONOFF_USB_OUT)),
                 "ONOFF_USB_OUT") == 0);
    CHECK(strcmp(keycode_name(KEYCODE_BEHAVIOR(KEYCODE_ONOFF_DIN_OUT)),
                 "ONOFF_DIN_OUT") == 0);
    CHECK(strcmp(keycode_name(KEYCODE_BEHAVIOR(KEYCODE_ONOFF_USB_IN_SOLENOID)),
                 "ONOFF_USB_IN_SOLENOID") == 0);
    CHECK(strcmp(keycode_name(KEYCODE_BEHAVIOR(KEYCODE_ONOFF_DIN_IN_SOLENOID)),
                 "ONOFF_DIN_IN_SOLENOID") == 0);

    for (uint8_t index = 0u; index < 16u; ++index) {
        const keycode_t listen = {KEYCODE_MIDI_LISTEN, index};
        const keycode_t send = {KEYCODE_MIDI_SEND, index};

        CHECK(strcmp(keycode_name(listen), k_listen_names[index]) == 0);
        CHECK(strcmp(keycode_name(send), k_send_names[index]) == 0);
    }

    CHECK(strcmp(keycode_name((keycode_t){KEYCODE_MIDI_LISTEN, 16u}),
                 "MIDI_LISTEN_invalid") == 0);
    CHECK(strcmp(keycode_name((keycode_t){KEYCODE_MIDI_SEND, 16u}),
                 "MIDI_SEND_invalid") == 0);
}

static void test_behavior_and_press_inert(void) {
    keycode_state_t state;
    uint8_t index;

    keycode_state_init(&state);
    CHECK(keycode_is_behavior(KEYCODE_BEHAVIOR(KEYCODE_ONOFF_SOLENOID)));
    CHECK(keycode_is_behavior(KEYCODE_BEHAVIOR(KEYCODE_MIDI_LISTEN)));
    CHECK(keycode_is_behavior(KEYCODE_BEHAVIOR(KEYCODE_MIDI_SEND)));

    // keycode_press ne doit pas modifier l'état musical pour ces commandes.
    keycode_press(&state, KEYCODE_BEHAVIOR(KEYCODE_ONOFF_SOLENOID));
    keycode_press(&state, KEYCODE_BEHAVIOR(KEYCODE_MIDI_SEND));
    for (index = 0u; index < 16u; ++index) {
        keycode_press(&state, (keycode_t){KEYCODE_MIDI_LISTEN, index});
    }
    CHECK(state.global_semitones == 0);
    CHECK(state.left_octaves == 0);
    CHECK(state.right_octaves == 0);
    CHECK(state.change_counter == 0u);
    CHECK(state.armure_change == 0u);
}

int main(void) {
    test_enum_values_preserved();
    test_toggle_macros();
    test_channel_macros();
    test_names();
    test_behavior_and_press_inert();
    test_host_kbd_keycode();

    printf("test_midi_keycodes: %d verifications, %d echecs\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
