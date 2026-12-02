// Tests unitaires hôte de l'arbitre multi-sources solénoïdes et du routage
// MIDI (ADR-0032), sans SDK ni matériel.
#include <stdio.h>

#include "midi_router.h"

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

#define MAX_RECORDS 64

typedef struct {
    uint8_t note;
    bool on;
} record_t;

static record_t g_records[MAX_RECORDS];
static int g_record_count = 0;

static void record_on(uint8_t note, void *context) {
    (void)context;
    if (g_record_count < MAX_RECORDS) {
        g_records[g_record_count].note = note;
        g_records[g_record_count].on = true;
        ++g_record_count;
    }
}

static void record_off(uint8_t note, void *context) {
    (void)context;
    if (g_record_count < MAX_RECORDS) {
        g_records[g_record_count].note = note;
        g_records[g_record_count].on = false;
        ++g_record_count;
    }
}

static midi_router_t g_router;

static void begin(void) {
    const midi_router_callbacks_t callbacks = {record_on, record_off, NULL};

    g_record_count = 0;
    midi_router_init(&g_router, &callbacks);
}

static midi_event_t make_event(midi_event_type_t type, uint8_t channel,
                               uint8_t data1, uint8_t data2) {
    const midi_event_t event = {type, channel, data1, data2};

    return event;
}

static bool handle(midi_route_source_t source, midi_event_t event) {
    return midi_router_handle_event(&g_router, source, &event, false);
}

static void test_defaults(void) {
    begin();
    CHECK(g_router.local_solenoids);
    CHECK(g_router.usb_out);
    CHECK(!g_router.din_out);
    CHECK(g_router.usb_in);
    CHECK(g_router.din_in);
    CHECK(g_router.rx_channel == 0u);
    CHECK(g_router.tx_channel == 0u);
    CHECK(!midi_router_any_active(&g_router));
    CHECK(g_record_count == 0);
}

static void test_local_count_and_transitions(void) {
    begin();
    CHECK(midi_router_local_press(&g_router, 60u));
    CHECK(g_record_count == 1);
    CHECK(g_records[0].note == 60u && g_records[0].on);

    // Deuxième touche locale sur la même note : aucun doublon ON.
    CHECK(midi_router_local_press(&g_router, 60u));
    CHECK(g_record_count == 1);

    // Premier relâchement : la note reste tenue.
    CHECK(midi_router_local_release(&g_router, 60u));
    CHECK(g_record_count == 1);

    // Dernier relâchement : OFF une seule fois.
    CHECK(midi_router_local_release(&g_router, 60u));
    CHECK(g_record_count == 2);
    CHECK(g_records[1].note == 60u && !g_records[1].on);

    // Relâchement sans détenteur : aucune trame.
    CHECK(!midi_router_local_release(&g_router, 60u));
    CHECK(g_record_count == 2);
}

static void test_local_out_of_range_and_disabled(void) {
    begin();
    CHECK(!midi_router_local_press(&g_router, 35u));
    CHECK(!midi_router_local_press(&g_router, 85u));
    CHECK(g_record_count == 0);

    CHECK(midi_router_set_local_solenoids(&g_router, false));
    CHECK(!midi_router_local_press(&g_router, 60u));
    CHECK(g_record_count == 0);
}

static void test_usb_basic_and_channel_filter(void) {
    begin();
    // Canal 1 (0) : accepté par défaut.
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 60u, 100u)));
    CHECK(g_record_count == 1);
    CHECK(g_records[0].on);

    // Répétition sur la même source : effective mais idempotente.
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 60u, 90u)));
    CHECK(g_record_count == 1);

    // Mauvais canal : ignoré.
    CHECK(!handle(MIDI_ROUTE_SOURCE_USB_IN,
                  make_event(MIDI_EVENT_NOTE_ON, 1u, 61u, 100u)));
    CHECK(g_record_count == 1);

    // Hors tessiture : ignoré.
    CHECK(!handle(MIDI_ROUTE_SOURCE_USB_IN,
                  make_event(MIDI_EVENT_NOTE_ON, 0u, 35u, 100u)));
    CHECK(!handle(MIDI_ROUTE_SOURCE_USB_IN,
                  make_event(MIDI_EVENT_NOTE_ON, 0u, 85u, 100u)));
    CHECK(g_record_count == 1);

    // Note Off répété : effectif mais idempotent.
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_OFF, 0u, 60u, 0u)));
    CHECK(g_record_count == 2);
    CHECK(!g_records[1].on);
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_OFF, 0u, 60u, 0u)));
    CHECK(g_record_count == 2);
}

static void test_source_disabled(void) {
    begin();
    CHECK(midi_router_set_usb_in(&g_router, false));
    CHECK(!handle(MIDI_ROUTE_SOURCE_USB_IN,
                  make_event(MIDI_EVENT_NOTE_ON, 0u, 60u, 100u)));
    CHECK(g_record_count == 0);

    CHECK(midi_router_set_din_in(&g_router, false));
    CHECK(!handle(MIDI_ROUTE_SOURCE_DIN_IN,
                  make_event(MIDI_EVENT_NOTE_ON, 0u, 60u, 100u)));
    CHECK(g_record_count == 0);
}

static void test_superposition_sources(void) {
    begin();
    // LOCAL puis USB IN puis DIN IN sur la même note : un seul ON.
    CHECK(midi_router_local_press(&g_router, 60u));
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 60u, 100u)));
    CHECK(handle(MIDI_ROUTE_SOURCE_DIN_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 60u, 100u)));
    CHECK(g_record_count == 1);

    // Relâchements partiels : aucun OFF tant qu'une source tient.
    CHECK(midi_router_local_release(&g_router, 60u));
    CHECK(g_record_count == 1);
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_OFF, 0u, 60u, 0u)));
    CHECK(g_record_count == 1);

    // Dernière source : OFF unique.
    CHECK(handle(MIDI_ROUTE_SOURCE_DIN_IN,
                 make_event(MIDI_EVENT_NOTE_OFF, 0u, 60u, 0u)));
    CHECK(g_record_count == 2);
    CHECK(!g_records[1].on);
}

static void test_note_on_velocity_zero_via_router(void) {
    begin();
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 60u, 100u)));
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 60u, 0u)));
    CHECK(g_record_count == 2);
    CHECK(!g_records[1].on);
}

static void test_cc_purges_only_source(void) {
    begin();
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 60u, 100u)));
    CHECK(handle(MIDI_ROUTE_SOURCE_DIN_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 61u, 100u)));
    CHECK(g_record_count == 2);
    CHECK(midi_router_any_active(&g_router));

    // CC 123 sur USB IN : seule la note USB est relâchée.
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_CC, 0u, 123u, 0u)));
    CHECK(g_record_count == 3);
    CHECK(g_records[2].note == 60u && !g_records[2].on);
    CHECK(g_router.din_in_active[61u - MIDI_ROUTER_BASE_NOTE]);

    // CC 120 sur DIN IN : relâche la note DIN.
    CHECK(handle(MIDI_ROUTE_SOURCE_DIN_IN,
                 make_event(MIDI_EVENT_CC, 0u, 120u, 0u)));
    CHECK(g_record_count == 4);
    CHECK(g_records[3].note == 61u && !g_records[3].on);
    CHECK(!midi_router_any_active(&g_router));

    // Autre CC : non effectif, aucune purge.
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 62u, 100u)));
    CHECK(!handle(MIDI_ROUTE_SOURCE_USB_IN,
                  make_event(MIDI_EVENT_CC, 0u, 7u, 0u)));
    CHECK(g_router.usb_in_active[62u - MIDI_ROUTER_BASE_NOTE]);

    // Mauvais canal : même CC ignoré.
    CHECK(!handle(MIDI_ROUTE_SOURCE_USB_IN,
                  make_event(MIDI_EVENT_CC, 1u, 123u, 0u)));
    CHECK(g_router.usb_in_active[62u - MIDI_ROUTER_BASE_NOTE]);
}

static void test_local_solenoids_toggle_purges_local_only(void) {
    begin();
    CHECK(midi_router_local_press(&g_router, 60u));
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 61u, 100u)));
    CHECK(g_record_count == 2);

    CHECK(midi_router_set_local_solenoids(&g_router, false));
    CHECK(g_record_count == 3);
    CHECK(g_records[2].note == 60u && !g_records[2].on);
    CHECK(g_router.usb_in_active[61u - MIDI_ROUTER_BASE_NOTE]);

    // Retour ON : rien n'est réactivé rétroactivement.
    CHECK(midi_router_set_local_solenoids(&g_router, true));
    CHECK(g_record_count == 3);
    CHECK(g_router.local_count[60u - MIDI_ROUTER_BASE_NOTE] == 0u);
}

static void test_usb_and_din_toggle_purge(void) {
    begin();
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 60u, 100u)));
    CHECK(handle(MIDI_ROUTE_SOURCE_DIN_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 61u, 100u)));
    CHECK(g_record_count == 2);

    CHECK(midi_router_set_usb_in(&g_router, false));
    CHECK(g_record_count == 3);
    CHECK(g_records[2].note == 60u && !g_records[2].on);
    CHECK(g_router.din_in_active[61u - MIDI_ROUTER_BASE_NOTE]);

    CHECK(midi_router_set_din_in(&g_router, false));
    CHECK(g_record_count == 4);
    CHECK(g_records[3].note == 61u && !g_records[3].on);
    CHECK(!midi_router_any_active(&g_router));
}

static void test_rx_channel_change_purges_both(void) {
    begin();
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 60u, 100u)));
    CHECK(handle(MIDI_ROUTE_SOURCE_DIN_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 61u, 100u)));
    CHECK(g_record_count == 2);

    CHECK(midi_router_set_rx_channel(&g_router, 5u));
    CHECK(g_record_count == 4);
    CHECK(g_records[2].note == 60u && !g_records[2].on);
    CHECK(g_records[3].note == 61u && !g_records[3].on);
    CHECK(g_router.rx_channel == 5u);
    CHECK(!midi_router_any_active(&g_router));

    // Même canal : aucun changement, aucune purge.
    CHECK(!midi_router_set_rx_channel(&g_router, 5u));
    CHECK(!midi_router_set_rx_channel(&g_router, 16u));

    // Le nouveau canal est bien filtré.
    CHECK(!handle(MIDI_ROUTE_SOURCE_USB_IN,
                  make_event(MIDI_EVENT_NOTE_ON, 0u, 62u, 100u)));
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 5u, 62u, 100u)));
}

static void test_purge_all_and_any_active(void) {
    begin();
    CHECK(midi_router_local_press(&g_router, 60u));
    CHECK(handle(MIDI_ROUTE_SOURCE_USB_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 61u, 100u)));
    CHECK(handle(MIDI_ROUTE_SOURCE_DIN_IN,
                 make_event(MIDI_EVENT_NOTE_ON, 0u, 62u, 100u)));
    CHECK(midi_router_any_active(&g_router));

    midi_router_purge_all(&g_router);
    CHECK(!midi_router_any_active(&g_router));
    CHECK(g_record_count == 6);
    CHECK(!g_records[3].on && !g_records[4].on && !g_records[5].on);
}

static void test_maintenance_ignores_rx(void) {
    begin();
    CHECK(!midi_router_handle_event(
        &g_router, MIDI_ROUTE_SOURCE_USB_IN,
        &(midi_event_t){MIDI_EVENT_NOTE_ON, 0u, 60u, 100u}, true));
    CHECK(!midi_router_handle_event(
        &g_router, MIDI_ROUTE_SOURCE_DIN_IN,
        &(midi_event_t){MIDI_EVENT_NOTE_ON, 0u, 61u, 100u}, true));
    CHECK(g_record_count == 0);
    CHECK(!midi_router_any_active(&g_router));
}

static void test_out_and_tx_setters(void) {
    begin();
    CHECK(midi_router_set_usb_out(&g_router, false));
    CHECK(!midi_router_set_usb_out(&g_router, false));
    CHECK(midi_router_set_din_out(&g_router, true));
    CHECK(!midi_router_set_din_out(&g_router, true));
    CHECK(midi_router_set_tx_channel(&g_router, 10u));
    CHECK(!midi_router_set_tx_channel(&g_router, 10u));
    CHECK(!midi_router_set_tx_channel(&g_router, 16u));
    CHECK(g_router.tx_channel == 10u);
    // Aucune de ces bascules ne purge les notes tenues.
    CHECK(midi_router_local_press(&g_router, 60u));
    CHECK(midi_router_set_usb_out(&g_router, true));
    CHECK(midi_router_set_din_out(&g_router, false));
    CHECK(g_record_count == 1);
}

int main(void) {
    test_defaults();
    test_local_count_and_transitions();
    test_local_out_of_range_and_disabled();
    test_usb_basic_and_channel_filter();
    test_source_disabled();
    test_superposition_sources();
    test_note_on_velocity_zero_via_router();
    test_cc_purges_only_source();
    test_local_solenoids_toggle_purges_local_only();
    test_usb_and_din_toggle_purge();
    test_rx_channel_change_purges_both();
    test_purge_all_and_any_active();
    test_maintenance_ignores_rx();
    test_out_and_tx_setters();

    printf("test_midi_router: %d verifications, %d echecs\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
