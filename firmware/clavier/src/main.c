#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/time.h"

#include "can_link.h"
#include "bringup_console.h"
#include "bridge_proto.h"
#include "combo.h"
#include "diag_log.h"
#include "diag_out.h"
#include "keycode.h"
#include "keymap.h"
#include "matrix_scan.h"
#include "midi.h"
#include "midi_din.h"
#include "midi_router.h"
#include "note_state.h"
#include "position_arbiter.h"
#include "can_protocol.h"
#include "usb_bridge.h"
#include "usb_log.h"

typedef struct {
    uint8_t position;
    bool pressed;
} matrix_event_t;

// ADR-0033 : un lot de scan physique (≤ MATRIX_KEY_COUNT transitions) et un lot
// virtuel (≤ BRIDGE_MAX_PAIRS) doivent pouvoir cohabiter dans la même itération
// sans perte silencieuse. Toute insertion au-delà de cette capacité est
// journalisée par enqueue_matrix_event().
#define MATRIX_EVENT_QUEUE_CAPACITY (MATRIX_KEY_COUNT + BRIDGE_MAX_PAIRS)
_Static_assert(MATRIX_EVENT_QUEUE_CAPACITY <= 255u,
               "matrix event queue count must fit in uint8_t");

// ADR-0033 : drainage RX borné par tour, comme MIDI_RX_EVENTS_PER_LOOP.
#define BRIDGE_RX_REPORTS_PER_LOOP 4u

typedef struct {
    keycode_state_t keycode;
    note_state_t notes;
    uint32_t last_note_event_ms;
    bool maintenance_mode;
    bool maintenance_active;
    bool maintenance_timed_out;
    uint8_t maintenance_position;
    uint8_t maintenance_midi_note;
    uint32_t maintenance_started_ms;
    // ADR-0026 / ADR-0029 / ADR-0030 : modificateurs maintenus ALT/CLE/TEMP/
    // TEMP_ST/TEMP_OCT, hors keycode_state_t (que untranspose remet à zéro).
    // La dernière direction encore enfoncée gagne, par famille et par côté.
    keycode_modifiers_t modifiers;
    // File d'un lot de scan, vidée après le poll (≤ capacité ci-dessus).
    matrix_event_t matrix_events[MATRIX_EVENT_QUEUE_CAPACITY];
    uint8_t matrix_event_count;
    // ADR-0031 : état du moteur de combos de positions.
    combo_state_t combo;
    // ADR-0032 : arbitre multi-sources des solénoïdes et routage MIDI (RAM).
    midi_router_t router;
    // ADR-0033 : arbitre phys/virt des positions 1..84 et mode Clavier PC.
    position_arbiter_t arbiter;
    bool host_kbd_mode;
    // Lot de transitions physiques brutes à émettre en PHYS_KEY_EVENTS.
    bridge_key_event_t phys_batch[BRIDGE_MAX_PAIRS];
    uint8_t phys_batch_count;
} clavier_state_t;

static void dispatch_keycode(clavier_state_t *state, uint8_t position,
                             keycode_t keycode, bool pressed);

// Borne de la coupure EXPLICITE de la poussée maintenance envoyée par le Clavier
// (trame OFF). Couplée à SOLENOID_MAINT_MAX_MS du Moteur (ADR-0012) : elle doit
// rester inférieure ou égale à cette borne locale, qui est la dernière barrière
// du driver.
#define MAINTENANCE_TIMEOUT_MS 20000u

// ADR-0032 §5 : réception MIDI bornée par itération pour qu'un flot ou un
// SysEx ne retarde jamais le scan matriciel ni le CAN.
#define MIDI_RX_EVENTS_PER_LOOP 8u

static void emit_diag_line(size_t (*formatter)(char *, size_t, bool), bool value) {
    char line[DIAG_LOG_LINE_MAX];

    if (formatter(line, sizeof(line), value) != 0u) {
        diag_out_printf("%s\n", line);
    }
}

static void emit_status(diag_status_code_t code) {
    char line[DIAG_LOG_LINE_MAX];

    if (diag_format_status_line(line, sizeof(line), code) != 0u) {
        diag_out_printf("%s\n", line);
    }
}

static void emit_mode(bool maintenance_enabled) {
    emit_diag_line(diag_format_mode_line, maintenance_enabled);
}

// ADR-0033 : met une transition effective dans la file du lot courant. Une
// saturation est une erreur explicite, jamais une perte silencieuse.
static void enqueue_matrix_event(clavier_state_t *state, uint8_t position, bool pressed) {
    if (state == NULL) {
        return;
    }
    if (state->matrix_event_count >= MATRIX_EVENT_QUEUE_CAPACITY) {
        diag_out_printf_class(DIAG_CLASS_ALWAYS,
                              "[BRIDGE] error=queue_full pos=%u state=%s\n",
                              position, pressed ? "pressed" : "released");
        return;
    }

    state->matrix_events[state->matrix_event_count].position = position;
    state->matrix_events[state->matrix_event_count].pressed = pressed;
    ++state->matrix_event_count;
}

// ADR-0033 : trame STATUS (flags, 84, compteurs virt/phys). Aucune trame n'est
// empilée avant énumération USB : le compagnon peut toujours demander GET_STATUS.
static void bridge_emit_status(const clavier_state_t *state) {
    uint8_t report[BRIDGE_REPORT_SIZE];

    if (state == NULL || !usb_bridge_mounted()) {
        return;
    }

    if (!bridge_encode_status(report, sizeof(report),
                              state->host_kbd_mode, state->maintenance_mode,
                              state->router.local_solenoids, state->router.usb_out,
                              (uint8_t)KEYMAP_POSITION_COUNT,
                              position_arbiter_virt_held_count(&state->arbiter),
                              position_arbiter_phys_held_count(&state->arbiter))) {
        return;
    }
    if (!usb_bridge_send_report(report, sizeof(report))) {
        diag_out_printf_class(DIAG_CLASS_ALWAYS, "[BRIDGE] error=tx_full msg=status\n");
    }
}

static void bridge_send_error(const clavier_state_t *state, uint8_t rejected_type,
                              uint8_t reason) {
    uint8_t report[BRIDGE_REPORT_SIZE];

    if (state == NULL || !usb_bridge_mounted()) {
        return;
    }

    if (bridge_encode_protocol_error(report, sizeof(report), rejected_type, reason) &&
        !usb_bridge_send_report(report, sizeof(report))) {
        diag_out_printf_class(DIAG_CLASS_ALWAYS, "[BRIDGE] error=tx_full msg=error\n");
    }
    diag_out_printf_class(DIAG_CLASS_ALWAYS,
                          "[BRIDGE] protocol_error type=%u reason=%u\n",
                          (unsigned)rejected_type, (unsigned)reason);
}

// Purge des positions virtuelles : les relâchements effectifs (positions non
// tenues physiquement) rejoignent la file du lot, traitée ensuite par
// process_event_queue().
static void purge_virtual_positions(clavier_state_t *state) {
    position_arbiter_event_t events[POSITION_ARBITER_POSITION_COUNT];
    uint8_t count;

    if (state == NULL) {
        return;
    }

    count = position_arbiter_release_all_virt(&state->arbiter, events,
                                              (uint8_t)POSITION_ARBITER_POSITION_COUNT);
    for (uint8_t index = 0u; index < count; ++index) {
        enqueue_matrix_event(state, events[index].position, events[index].pressed);
    }
}

// ADR-0033 : PHYS_KEY_EVENTS ne contient que des transitions du scan matriciel
// réel, jamais des positions virtuelles (boucle d'écho impossible).
static void flush_phys_batch(clavier_state_t *state) {
    uint8_t report[BRIDGE_REPORT_SIZE];

    if (state == NULL || state->phys_batch_count == 0u) {
        return;
    }

    if (usb_bridge_mounted() &&
        bridge_encode_key_events(report, sizeof(report), BRIDGE_MSG_PHYS_KEY_EVENTS,
                                 state->phys_batch, state->phys_batch_count)) {
        if (!usb_bridge_send_report(report, sizeof(report))) {
            diag_out_printf_class(DIAG_CLASS_ALWAYS, "[BRIDGE] error=tx_full msg=phys\n");
        }
    }
    state->phys_batch_count = 0u;
}

// ADR-0032 : les callbacks de l'arbitre émettent les commandes CAN. Ils sont
// appelés uniquement sur transition d'état, donc jamais de doublon ON/OFF.
static void router_solenoid_note_on(uint8_t note, void *context) {
    (void)context;
    (void)can_link_note_on(note, MIDI_NOTE_VELOCITY);
}

static void router_solenoid_note_off(uint8_t note, void *context) {
    (void)context;
    (void)can_link_note_off(note);
}

static const midi_router_callbacks_t k_router_callbacks = {
    router_solenoid_note_on,
    router_solenoid_note_off,
    NULL,
};

// Priorité stricte (ADR-0032 §5) : d'abord l'arbitre solénoïde/CAN, puis les
// sorties MIDI USB et DIN, toutes deux non bloquantes.
static void local_note_on(clavier_state_t *state, uint8_t position, uint8_t note) {
    uint8_t channel;
    bool sent_usb = false;
    bool sent_din = false;

    if (state == NULL) {
        return;
    }

    if (!note_state_local_contributes(&state->notes, position)) {
        const bool contributes = midi_router_local_press(&state->router, note);
        note_state_set_local_contribute(&state->notes, position, contributes);
    }

    channel = state->router.tx_channel;
    if (state->router.usb_out) {
        sent_usb = midi_usb_note_on(channel, note, MIDI_NOTE_VELOCITY);
        if (!sent_usb) {
            diag_out_printf_class(
                DIAG_CLASS_ALWAYS,
                "[KEY] pos=%u note=%u state=pressed usb_midi=unavailable\n",
                position, note);
        }
    }
    if (state->router.din_out) {
        sent_din = midi_din_note_on(channel, note, MIDI_NOTE_VELOCITY);
    }
    note_state_set_tx(&state->notes, position, note, channel, sent_usb, sent_din);
}

// Le Note Off emprunte exactement la route/canal mémorisés au Note On, même si
// usb_out/din_out/tx_channel ont changé depuis. Aucun retry bloquant.
static void local_note_off(clavier_state_t *state, uint8_t position, uint8_t released_note) {
    uint8_t tx_note = 0u;
    uint8_t tx_channel = 0u;
    bool sent_usb = false;
    bool sent_din = false;
    bool contributes;
    bool had_tx;

    if (state == NULL) {
        return;
    }

    contributes = note_state_local_contributes(&state->notes, position);
    had_tx = note_state_get_tx(&state->notes, position, &tx_note, &tx_channel,
                               &sent_usb, &sent_din);

    // Solénoïdes d'abord : le compteur de la source LOCAL ne doit être
    // décrémenté que si cette position y contribuait réellement.
    if (contributes) {
        (void)midi_router_local_release(&state->router, released_note);
    }
    if (had_tx) {
        if (sent_usb) {
            (void)midi_usb_note_off(tx_channel, tx_note);
        }
        if (sent_din) {
            (void)midi_din_note_off(tx_channel, tx_note);
        }
    }

    note_state_clear_tx(&state->notes, position);
    note_state_set_local_contribute(&state->notes, position, false);
}

static void silence_play_notes(clavier_state_t *state) {
    if (state == NULL) {
        return;
    }

    for (uint8_t position = 1u; position <= KEYMAP_POSITION_COUNT; ++position) {
        uint8_t released_note = 0u;

        if (!state->notes.active[position]) {
            continue;
        }
        if (note_state_release(&state->notes, position, &released_note)) {
            local_note_off(state, position, released_note);
        }
    }
    note_state_init(&state->notes);
}

static void stop_maintenance_push(clavier_state_t *state, bool timed_out, bool emit_log) {
    if (state == NULL || !state->maintenance_active) {
        return;
    }

    if (emit_log) {
        (void)can_link_maintenance_push_stop(state->maintenance_midi_note, timed_out);
    } else {
        (void)can_link_note_off(state->maintenance_midi_note);
    }
    state->maintenance_active = false;
    state->maintenance_timed_out = false;
    state->maintenance_position = 0u;
    state->maintenance_midi_note = 0u;
    state->maintenance_started_ms = 0u;
}

static void reset_maintenance_state(clavier_state_t *state) {
    if (state == NULL) {
        return;
    }

    state->maintenance_active = false;
    state->maintenance_timed_out = false;
    state->maintenance_position = 0u;
    state->maintenance_midi_note = 0u;
    state->maintenance_started_ms = 0u;
}

// ADR-0031 : relâche une sortie de combo encore tenue avant de changer de mode
// (note ou keycode momentané), pour ne pas laisser de note bloquée.
static void release_combo_output(clavier_state_t *state) {
    combo_action_t action;

    if (state == NULL) {
        return;
    }
    if (combo_release_output(&state->combo, &action, 1u) > 0u) {
        dispatch_keycode(state, 0u, action.keycode, false);
    }
}

// ADR-0033 : purge anti-notes-collées commune à l'entrée et à la sortie du mode
// Clavier PC. Les positions virtuelles sont relâchées sans événement : les
// notes locales viennent d'être libérées par silence_play_notes().
static void purge_host_kbd_state(clavier_state_t *state) {
    if (state == NULL) {
        return;
    }
    release_combo_output(state);
    combo_reset(&state->combo);
    silence_play_notes(state);
    keycode_modifiers_init(&state->modifiers);
    (void)position_arbiter_release_all_virt(&state->arbiter, NULL, 0u);
}

static void set_host_kbd(clavier_state_t *state, bool enabled, bool emit_status) {
    if (state == NULL || state->host_kbd_mode == enabled) {
        return;
    }

    // À l'entrée, le drapeau reste bas pendant la purge pour que les
    // relâchements de combo/notes soient encore dispatchés normalement ; à la
    // sortie il est déjà bas. Le mode n'est armé qu'après la purge.
    if (!enabled) {
        state->host_kbd_mode = false;
    }
    purge_host_kbd_state(state);
    if (enabled) {
        state->host_kbd_mode = true;
    }
    if (emit_status) {
        bridge_emit_status(state);
    }
    diag_out_printf_class(DIAG_CLASS_ALWAYS, "[BRIDGE] host_kbd=%s\n",
                          enabled ? "ON" : "OFF");
}

// ADR-0033 : entrée en HOST_KBD refusée si USB non monté ou en MAINTENANCE.
static bool request_host_kbd(clavier_state_t *state, bool enabled) {
    if (state == NULL) {
        return false;
    }
    if (enabled && (state->maintenance_mode || !usb_bridge_mounted())) {
        return false;
    }

    set_host_kbd(state, enabled, true);
    return true;
}

static void handle_host_kbd_toggle(clavier_state_t *state) {
    if (state == NULL) {
        return;
    }
    if (state->host_kbd_mode) {
        (void)request_host_kbd(state, false);
        return;
    }
    if (!request_host_kbd(state, true)) {
        diag_out_printf_class(DIAG_CLASS_ALWAYS,
                              "[BRIDGE] host_kbd=refused reason=%s\n",
                              state->maintenance_mode ? "maintenance" : "usb");
    }
}

// ADR-0033 : dispatch d'une trame OUT Raw HID décodée.
static void bridge_process_report(clavier_state_t *state, const uint8_t *report,
                                  size_t length) {
    bridge_message_t message;
    bridge_error_t error;

    if (state == NULL || report == NULL) {
        return;
    }

    if (!bridge_decode_out(report, length, &message, &error)) {
        bridge_send_error(state, error.rejected_type, error.reason);
        return;
    }

    switch (message.type) {
        case BRIDGE_MSG_VIRT_KEY_EVENTS:
            if (state->maintenance_mode || state->host_kbd_mode) {
                bridge_send_error(state, message.type, BRIDGE_REASON_REJECTED_IN_MODE);
                return;
            }
            for (uint8_t index = 0u; index < message.key_count; ++index) {
                position_arbiter_event_t effective;

                if (position_arbiter_apply_virt(&state->arbiter,
                                                message.keys[index].position,
                                                message.keys[index].pressed,
                                                &effective)) {
                    enqueue_matrix_event(state, effective.position, effective.pressed);
                }
            }
            break;
        case BRIDGE_MSG_VIRT_RELEASE_ALL:
            purge_virtual_positions(state);
            break;
        case BRIDGE_MSG_GET_STATUS:
            bridge_emit_status(state);
            break;
        case BRIDGE_MSG_SET_HOST_KBD:
            if (message.host_kbd_enabled) {
                if (!request_host_kbd(state, true)) {
                    bridge_send_error(state, message.type,
                                      BRIDGE_REASON_REJECTED_IN_MODE);
                }
            } else if (state->host_kbd_mode) {
                (void)request_host_kbd(state, false);
            }
            break;
        default:
            break;
    }
}

static void enter_maintenance(clavier_state_t *state) {
    if (state == NULL) {
        return;
    }
    // ADR-0033 : la maintenance coupe HOST_KBD et purge les positions
    // virtuelles avant de couper les sources locales.
    if (state->host_kbd_mode) {
        state->host_kbd_mode = false;
        diag_out_printf_class(DIAG_CLASS_ALWAYS, "[BRIDGE] host_kbd=OFF\n");
    }
    release_combo_output(state);
    combo_reset(&state->combo);
    silence_play_notes(state);
    (void)position_arbiter_release_all_virt(&state->arbiter, NULL, 0u);
    // ADR-0032 : couper proprement les trois sources de l'arbitre solénoïde.
    midi_router_purge_all(&state->router);
    stop_maintenance_push(state, false, false);
    reset_maintenance_state(state);
    state->maintenance_mode = true;
    emit_mode(true);
    bridge_emit_status(state);
}

static void leave_maintenance(clavier_state_t *state) {
    if (state == NULL) {
        return;
    }
    stop_maintenance_push(state, false, false);
    release_combo_output(state);
    combo_reset(&state->combo);
    silence_play_notes(state);
    // ADR-0032 : rien ne doit rester tenu à la sortie du mode maintenance.
    midi_router_purge_all(&state->router);
    reset_maintenance_state(state);
    state->maintenance_mode = false;
    emit_mode(false);
    bridge_emit_status(state);
}

static void handle_maintenance_toggle(clavier_state_t *state) {
    if (state == NULL) {
        return;
    }
    if (!state->maintenance_mode) {
        if (!can_link_has_valid_table()) {
            emit_status(DIAG_STATUS_MAINTENANCE_NO_TABLE);
            return;
        }
        if (can_link_selftest_active()) {
            emit_status(DIAG_STATUS_BUSY);
            return;
        }
        enter_maintenance(state);
        return;
    }
    leave_maintenance(state);
}

static void handle_maintenance_transition(clavier_state_t *state, uint8_t position, bool pressed,
                                          keycode_t keycode) {
    if (state == NULL) {
        return;
    }
    if (keycode.kind == KEYCODE_MAINTENANCE_TOGGLE) {
        if (pressed) {
            handle_maintenance_toggle(state);
        }
        return;
    }
    if (keycode.kind != KEYCODE_NOTE) {
        return;
    }

    if (pressed) {
        uint8_t midi_note;

        if (state->maintenance_active) {
            emit_status(DIAG_STATUS_MAINTENANCE_BUSY);
            return;
        }
        // Maintenance : les keycodes momentanés sont suivis mais sans effet
        // (ADR-0030 §7), d'où momentary_delta = 0.
        if (!note_state_press(&state->notes, &state->keycode, position, keycode.value,
                              -1, 0, &midi_note)) {
            diag_out_printf_class(DIAG_CLASS_ALWAYS,
                                  "[KEY] pos=%u error=maintenance_resolution\n", position);
            return;
        }
        if (!can_link_maintenance_push_start(midi_note)) {
            note_state_release(&state->notes, position, &midi_note);
            return;
        }
        state->maintenance_active = true;
        state->maintenance_timed_out = false;
        state->maintenance_position = position;
        state->maintenance_midi_note = midi_note;
        state->maintenance_started_ms = to_ms_since_boot(get_absolute_time());
        state->last_note_event_ms = state->maintenance_started_ms;
        return;
    }

    if (position != state->maintenance_position) {
        uint8_t ignored_note;
        (void)note_state_release(&state->notes, position, &ignored_note);
        return;
    }

    {
        uint8_t midi_note;

        (void)note_state_release(&state->notes, position, &midi_note);
        if (state->maintenance_active) {
            (void)can_link_maintenance_push_stop(midi_note, false);
        }
        reset_maintenance_state(state);
        state->last_note_event_ms = to_ms_since_boot(get_absolute_time());
    }
}

// ADR-0026 : le handler matriciel ne fait que mettre l'événement en file. Le
// contrat matrix_scan_event_handler_t reste inchangé ; le lot est traité après
// le poll dans un ordre déterministe (voir process_event_queue).
// ADR-0033 : chaque transition brute part aussi en PHYS_KEY_EVENTS ; l'arbitre
// phys/virt ne met en file qu'un changement réel d'état effectif.
static void handle_matrix_transition(uint8_t position, bool pressed, void *context) {
    clavier_state_t *state = context;
    position_arbiter_event_t effective;

    if (state == NULL || position < 1u || position > KEYMAP_POSITION_COUNT) {
        return;
    }

    if (state->phys_batch_count >= BRIDGE_MAX_PAIRS) {
        flush_phys_batch(state);
    }
    state->phys_batch[state->phys_batch_count].position = position;
    state->phys_batch[state->phys_batch_count].pressed = pressed;
    ++state->phys_batch_count;

    if (position_arbiter_apply_phys(&state->arbiter, position, pressed, &effective)) {
        enqueue_matrix_event(state, effective.position, effective.pressed);
    }
}

// Direction active d'une famille à deux directions (ALT/CLE/TEMP).
static bool active_modifier(const clavier_state_t *state, uint8_t family, uint8_t *direction) {
    if (state == NULL) {
        return false;
    }

    return keycode_modifiers_active(&state->modifiers, family, 0u, 2u, direction);
}

// Classe de modificateur maintenu d'un keycode, s'il en est un (ADR-0029,
// ADR-0030).
static bool keycode_modifier_family(keycode_kind_t kind, uint8_t *family) {
    if (family == NULL) {
        return false;
    }

    switch (kind) {
        case KEYCODE_ALTERATION:
            *family = KEYCODE_MOD_FAMILY_ALT;
            return true;
        case KEYCODE_CLE:
            *family = KEYCODE_MOD_FAMILY_CLE;
            return true;
        case KEYCODE_TEMP:
            *family = KEYCODE_MOD_FAMILY_TEMP;
            return true;
        case KEYCODE_TEMP_TRANSPOSE_ST:
            *family = KEYCODE_MOD_FAMILY_TEMP_ST;
            return true;
        case KEYCODE_TEMP_TRANSPOSE_OCT:
            *family = KEYCODE_MOD_FAMILY_TEMP_OCT;
            return true;
        default:
            return false;
    }
}

// ADR-0032 : commandes de routage/canal MIDI. Actives à l'appui seulement,
// ignorées en mode MAINTENANCE (le dispatch les écarte avant cet appel).
static bool is_midi_keycode(keycode_kind_t kind) {
    return kind >= KEYCODE_ONOFF_SOLENOID && kind <= KEYCODE_MIDI_SEND;
}

static void log_midi_route_state(const clavier_state_t *state) {
    if (state == NULL) {
        return;
    }
    diag_out_printf_class(
        DIAG_CLASS_ALWAYS,
        "[MIDI] sol=%d usb_out=%d din_out=%d usb_in=%d din_in=%d listen=%u send=%u\n",
        state->router.local_solenoids ? 1 : 0,
        state->router.usb_out ? 1 : 0,
        state->router.din_out ? 1 : 0,
        state->router.usb_in ? 1 : 0,
        state->router.din_in ? 1 : 0,
        (unsigned)(state->router.rx_channel + 1u),
        (unsigned)(state->router.tx_channel + 1u));
}

static void handle_midi_keycode(clavier_state_t *state, keycode_t keycode) {
    bool changed = false;

    if (state == NULL) {
        return;
    }

    switch (keycode.kind) {
        case KEYCODE_ONOFF_SOLENOID:
            changed = midi_router_set_local_solenoids(&state->router,
                                                      !state->router.local_solenoids);
            if (changed && !state->router.local_solenoids) {
                // Invalide les contributions mémorisées : un relâchement
                // ultérieur ne décrémentera pas le compteur d'une autre touche.
                note_state_clear_local_contribute_all(&state->notes);
            }
            break;
        case KEYCODE_ONOFF_USB_OUT:
            changed = midi_router_set_usb_out(&state->router, !state->router.usb_out);
            break;
        case KEYCODE_ONOFF_DIN_OUT:
            changed = midi_router_set_din_out(&state->router, !state->router.din_out);
            break;
        case KEYCODE_ONOFF_USB_IN_SOLENOID:
            changed = midi_router_set_usb_in(&state->router, !state->router.usb_in);
            break;
        case KEYCODE_ONOFF_DIN_IN_SOLENOID:
            changed = midi_router_set_din_in(&state->router, !state->router.din_in);
            break;
        case KEYCODE_MIDI_LISTEN:
            changed = midi_router_set_rx_channel(&state->router, keycode.value);
            break;
        case KEYCODE_MIDI_SEND:
            changed = midi_router_set_tx_channel(&state->router, keycode.value);
            break;
        default:
            break;
    }

    if (changed) {
        log_midi_route_state(state);
    }
}

// ADR-0031 : point de dispatch unique d'un keycode (événement physique ou
// action de combo). `position == 0` identifie une sortie de combo, sans
// position physique.
static void dispatch_keycode(clavier_state_t *state, uint8_t position,
                             keycode_t keycode, bool pressed) {
    if (state == NULL) {
        return;
    }

    if (keycode.kind == KEYCODE_NONE) {
#if CLAVIER_DIAG_TRACE
        diag_out_printf_class(DIAG_CLASS_TRACE,
                              "[KEY] pos=%u behavior=unused state=%s\n", position,
                              pressed ? "pressed" : "released");
#endif
        return;
    }

    // ADR-0033 : bascule du mode Clavier PC, à l'appui simple, directe ou en
    // sortie de combo. En mode HOST_KBD, seul ce keycode garde un effet côté
    // moteur musical ; tout autre keycode est ignoré.
    if (keycode.kind == KEYCODE_HOST_KBD) {
        if (pressed) {
            handle_host_kbd_toggle(state);
        }
        return;
    }
    if (state->host_kbd_mode) {
        return;
    }

    // ADR-0031 : une sortie de combo note est littérale (aucune armure,
    // aucune transposition). En maintenance, elle suit le chemin de poussée
    // maintenance comme une note physique, mais sans note_state (position 0).
    if (position == 0u && keycode.kind == KEYCODE_NOTE) {
        if (!state->maintenance_mode) {
            state->last_note_event_ms = to_ms_since_boot(get_absolute_time());
            if (pressed) {
                local_note_on(state, 0u, keycode.value);
            } else {
                local_note_off(state, 0u, keycode.value);
            }
            return;
        }

        if (pressed) {
            if (state->maintenance_active) {
                emit_status(DIAG_STATUS_MAINTENANCE_BUSY);
                return;
            }
            if (!can_link_maintenance_push_start(keycode.value)) {
                return;
            }
            state->maintenance_active = true;
            state->maintenance_timed_out = false;
            state->maintenance_position = 0u;
            state->maintenance_midi_note = keycode.value;
            state->maintenance_started_ms = to_ms_since_boot(get_absolute_time());
            state->last_note_event_ms = state->maintenance_started_ms;
        } else if (state->maintenance_active && state->maintenance_position == 0u) {
            (void)can_link_maintenance_push_stop(state->maintenance_midi_note, false);
            reset_maintenance_state(state);
            state->last_note_event_ms = to_ms_since_boot(get_absolute_time());
        }
        return;
    }

    // ADR-0026 / ADR-0029 : les modificateurs ALT/CLE/TEMP sont suivis dans
    // tous les modes, mais aucune action n'a lieu en mode maintenance.
    {
        uint8_t modifier_family = 0u;
        if (keycode_modifier_family(keycode.kind, &modifier_family)) {
            keycode_modifiers_update(&state->modifiers, modifier_family, keycode.value, pressed);
#if CLAVIER_DIAG_TRACE
            diag_out_printf_class(DIAG_CLASS_TRACE,
                                  "[KEY] pos=%u behavior=%s event=%s\n", position,
                                  keycode_name(keycode), pressed ? "pressed" : "released");
#endif
            return;
        }
    }

    if (state->maintenance_mode) {
        handle_maintenance_transition(state, position, pressed, keycode);
        return;
    }

    // ADR-0032 : bascules et canaux MIDI, actifs à l'appui seulement (y
    // compris en sortie de combo, position 0).
    if (is_midi_keycode(keycode.kind)) {
        if (pressed) {
            handle_midi_keycode(state, keycode);
        }
        return;
    }

    if (keycode.kind == KEYCODE_NOTE) {
        uint8_t midi_note;

        if (pressed) {
            uint8_t alt_direction = 0u;
            uint8_t cle_direction = 0u;
            uint8_t temp_direction_raw = 0u;
            const bool alt_active = active_modifier(state, KEYCODE_MOD_FAMILY_ALT, &alt_direction);
            const bool cle_active = active_modifier(state, KEYCODE_MOD_FAMILY_CLE, &cle_direction);
            const bool temp_active = active_modifier(state, KEYCODE_MOD_FAMILY_TEMP, &temp_direction_raw);
            const int8_t temp_direction = temp_active ? (int8_t)temp_direction_raw : -1;
            const int16_t momentary_delta = keycode_momentary_delta(&state->modifiers, position);
            bool skip_alt = false;

            // ADR-0029 §3 : l'armure est posée AVANT la résolution de la note
            // tonique (une tonique n'est jamais altérée par sa propre armure) ;
            // CLE l'emporte sur ALT pour cet appui si la touche est naturelle.
            if (cle_active) {
                bool applied = false;
                const keycode_cle_t mode = (cle_direction == 0u) ? KEYCODE_CLE_MINOR
                                                                 : KEYCODE_CLE_MAJOR;
                if (!keycode_armure_apply(&state->keycode, mode, keycode.value, &applied)) {
                    diag_out_printf_class(DIAG_CLASS_ALWAYS,
                                          "[KEY] pos=%u error=armure_resolution\n", position);
                    return;
                }
#if CLAVIER_DIAG_TRACE
                diag_out_printf_class(DIAG_CLASS_TRACE,
                                      "[KEY] pos=%u cle=%s tonique=%u applied=%d\n",
                                      position,
                                      keycode_name((keycode_t){KEYCODE_CLE, cle_direction}),
                                      keycode.value, applied ? 1 : 0);
#endif
                skip_alt = applied;
            }

            // ADR-0026 §3 : la bascule ALT a lieu AVANT la résolution de la note.
            if (!skip_alt && alt_active) {
                uint8_t root_index = 0u;
                uint8_t new_state = 0u;
                if (!keycode_alteration_toggle(&state->keycode, alt_direction, keycode.value,
                                               &root_index, &new_state)) {
                    diag_out_printf_class(DIAG_CLASS_ALWAYS,
                                          "[KEY] pos=%u error=alteration_resolution\n", position);
                    return;
                }
#if CLAVIER_DIAG_TRACE
                diag_out_printf_class(DIAG_CLASS_TRACE,
                                      "[KEY] pos=%u mod=%s root=%u state=%u\n",
                                      position,
                                      keycode_name(KEYCODE_ALTERATION_VALUE(alt_direction)),
                                      root_index, new_state);
#endif
            }

#if CLAVIER_DIAG_TRACE
            if (temp_active) {
                const int16_t before = (int16_t)keycode.value +
                    keycode_alteration_for_note(&state->keycode, keycode.value);
                const int16_t after = before +
                    keycode_temp_delta((keycode_temp_t)temp_direction, before);
                diag_out_printf_class(DIAG_CLASS_TRACE,
                                      "[KEY] pos=%u temp=%s avant=%d apres=%d\n",
                                      position, (temp_direction_raw == 0u) ? "TEMP_b" : "TEMP_d",
                                      (int)before, (int)after);
            }
            {
                const uint8_t first_direction =
                    keycode_position_is_left(position) ? 0u : 2u;
                uint8_t st_direction = 0u;
                uint8_t oct_direction = 0u;
                const bool st_active = keycode_modifiers_active(
                    &state->modifiers, KEYCODE_MOD_FAMILY_TEMP_ST, first_direction, 2u,
                    &st_direction);
                const bool oct_active = keycode_modifiers_active(
                    &state->modifiers, KEYCODE_MOD_FAMILY_TEMP_OCT, first_direction, 2u,
                    &oct_direction);
                diag_out_printf_class(DIAG_CLASS_TRACE,
                                      "[KEY] pos=%u temp_st=%s temp_oct=%s delta=%d\n",
                                      position,
                                      st_active
                                          ? keycode_name((keycode_t){KEYCODE_TEMP_TRANSPOSE_ST,
                                                                     st_direction})
                                          : "off",
                                      oct_active
                                          ? keycode_name((keycode_t){KEYCODE_TEMP_TRANSPOSE_OCT,
                                                                     oct_direction})
                                          : "off",
                                      (int)momentary_delta);
            }
#endif

            if (!note_state_press(&state->notes, &state->keycode, position,
                                  keycode.value, temp_direction, momentary_delta, &midi_note)) {
                diag_out_printf_class(DIAG_CLASS_ALWAYS,
                                      "[KEY] pos=%u error=note_resolution\n", position);
                return;
            }
            state->last_note_event_ms = to_ms_since_boot(get_absolute_time());
            local_note_on(state, position, midi_note);
        } else if (note_state_release(&state->notes, position, &midi_note)) {
            state->last_note_event_ms = to_ms_since_boot(get_absolute_time());
            local_note_off(state, position, midi_note);
        }
        return;
    }

    if (keycode.kind == KEYCODE_GET_UID) {
        // ADR-0003 : demande d'UID Moteur, à l'appui seulement (pas d'état dans keycode_state_t).
        if (pressed) {
            const can_link_request_result_t result = can_link_request_uid();
            diag_out_printf_class(DIAG_CLASS_BRINGUP,
                                  "[KEY] pos=%u action=get_uid result=%d (0=sent 1=busy 2=tx_fail)\n",
                                  position, (int)result);
        }
        return;
    }

    // ADR-0006 §2 / ADR-0012 : bascule du mode maintenance, à l'appui seulement.
    if (keycode.kind == KEYCODE_MAINTENANCE_TOGGLE) {
        if (pressed) {
            handle_maintenance_toggle(state);
        }
        return;
    }

    if (pressed) {
        keycode_press(&state->keycode, keycode);
    }
#if CLAVIER_DIAG_TRACE
    diag_out_printf_class(DIAG_CLASS_TRACE,
                          "[KEY] pos=%u behavior=%s event=%s\n", position,
                          keycode_name(keycode), pressed ? "pressed" : "released");
#endif
}

// Événement physique hors combo : résolution habituelle par le keymap.
static void process_matrix_event(clavier_state_t *state, uint8_t position, bool pressed) {
    dispatch_keycode(state, position, keymap_keycode_for_position(position), pressed);
}

// Exécute les actions produites par le moteur de combos dans l'ordre reçu.
static void dispatch_combo_actions(clavier_state_t *state, const combo_action_t *actions,
                                   uint8_t count) {
    for (uint8_t index = 0u; index < count; ++index) {
        switch (actions[index].kind) {
            case COMBO_ACTION_PENDING_PRESS:
                dispatch_keycode(state, actions[index].position,
                                 keymap_keycode_for_position(actions[index].position), true);
                break;
            case COMBO_ACTION_OUTPUT_PRESS:
                dispatch_keycode(state, 0u, actions[index].keycode, true);
                break;
            case COMBO_ACTION_OUTPUT_RELEASE:
                dispatch_keycode(state, 0u, actions[index].keycode, false);
                break;
            default:
                break;
        }
    }
}

// Catégorie de tri d'un événement dans un lot (ADR-0026 §5, ADR-0029 §6) :
// 0 = appui de modificateur (ALT/CLE/TEMP), 1 = autre appui, 2 = relâchement.
static bool matrix_event_in_pass(const clavier_state_t *state, uint8_t index, uint8_t pass) {
    const matrix_event_t *event = &state->matrix_events[index];
    uint8_t family;

    if (pass == 0u) {
        return event->pressed &&
               keycode_modifier_family(keymap_keycode_for_position(event->position).kind, &family);
    }
    if (pass == 1u) {
        return event->pressed &&
               !keycode_modifier_family(keymap_keycode_for_position(event->position).kind, &family);
    }
    return !event->pressed;
}

// Vide la file du lot : modificateurs, autres appuis, relâchements, chacun par
// position croissante. Un modificateur relâché dans le lot compte donc encore
// comme maintenu pour les notes appuyées dans ce même lot. Les positions
// membres d'un combo passent par le moteur (ADR-0031) ; les autres suivent le
// chemin immédiat. L'expiration des fenêtres est vérifiée après la passe 2.
static void process_event_queue(clavier_state_t *state, uint32_t now_ms) {
    combo_action_t combo_actions[COMBO_POSITION_SLOTS];
    const uint8_t combo_action_capacity = (uint8_t)COMBO_POSITION_SLOTS;

    if (state == NULL) {
        return;
    }

    for (uint8_t pass = 0u; pass < 3u; ++pass) {
        for (uint8_t position = 1u; position <= KEYMAP_POSITION_COUNT; ++position) {
            for (uint8_t index = 0u; index < state->matrix_event_count; ++index) {
                const matrix_event_t *event = &state->matrix_events[index];

                if (event->position != position || !matrix_event_in_pass(state, index, pass)) {
                    continue;
                }

                if (!keymap_combo_is_member(position)) {
                    process_matrix_event(state, position, event->pressed);
                    continue;
                }

                if (event->pressed) {
                    const uint8_t written = combo_on_press(
                        &state->combo, position, now_ms, combo_actions,
                        combo_action_capacity);
                    dispatch_combo_actions(state, combo_actions, written);
                } else {
                    const bool was_armed =
                        combo_position_is_armed(&state->combo, position);
                    const uint8_t written = combo_on_release(
                        &state->combo, position, combo_actions, combo_action_capacity);

                    dispatch_combo_actions(state, combo_actions, written);
                    // Un relâchement de sortie de combo n'est pas un
                    // relâchement physique ; les autres le sont.
                    if (!was_armed) {
                        process_matrix_event(state, position, false);
                    }
                }
            }
        }
    }

    {
        const uint8_t written = combo_expire(&state->combo, now_ms, combo_actions,
                                             combo_action_capacity);
        dispatch_combo_actions(state, combo_actions, written);
    }

    state->matrix_event_count = 0u;
}

// ADR-0031 §5 : vérification au démarrage de la table livrée. Aucune
// correction, aucune écriture : seulement un message pour chaque entrée
// invalide. Une table vide ne produit aucun message.
static void validate_combo_table(void) {
    const uint8_t combo_count = keymap_combo_count();

    for (uint8_t combo_index = 0u; combo_index < combo_count; ++combo_index) {
        const keymap_combo_t *combo = keymap_combo_at(combo_index);
        const char *reason = NULL;

        if (combo == NULL || combo->positions == NULL) {
            reason = "null_positions";
        } else if (combo->count < 2u) {
            reason = "count_lt_2";
        } else if (combo->count > COMBO_MAX_POSITIONS) {
            reason = "count_gt_max";
        } else if (combo->timeout_ms == 0u) {
            reason = "timeout_zero";
        } else {
            for (uint8_t member = 0u; member < combo->count; ++member) {
                const uint8_t position = combo->positions[member];

                if (position == 0u || position > KEYMAP_POSITION_COUNT) {
                    reason = "position_out_of_range";
                    break;
                }
            }
            if (reason == NULL) {
                for (uint8_t first = 0u; first < combo->count && reason == NULL; ++first) {
                    for (uint8_t second = (uint8_t)(first + 1u); second < combo->count;
                         ++second) {
                        if (combo->positions[first] == combo->positions[second]) {
                            reason = "duplicate_position";
                            break;
                        }
                    }
                }
            }
        }

        if (reason == NULL) {
            const uint16_t binding = combo->binding;
            const keycode_t keycode = {
                .kind = (keycode_kind_t)(binding >> 8u),
                .value = (uint8_t)binding,
            };

            if (keycode.kind == KEYCODE_NOTE && keycode.value > 127u) {
                reason = "note_out_of_range";
            }
        }

        if (reason != NULL) {
            diag_out_printf_class(DIAG_CLASS_ALWAYS,
                                  "[COMBO] table error index=%u reason=%s\n",
                                  combo_index, reason);
        }
    }
}

int main(void) {
    clavier_state_t state = {0};

    usb_log_init();
    diag_out_init();
    usb_bridge_init();
    matrix_scan_init();
    keycode_state_init(&state.keycode);
    note_state_init(&state.notes);
    combo_init(&state.combo, keymap_combo_at(0u), keymap_combo_count());
    midi_router_init(&state.router, &k_router_callbacks);
    position_arbiter_init(&state.arbiter);
    validate_combo_table();
    midi_din_init();
    midi_init();
    can_link_init();
    bringup_console_init();

    while (true) {
        const uint32_t now_ms = to_ms_since_boot(get_absolute_time());

        // 1. Scan matriciel et commandes solénoïdes CAN en premier.
        if (state.maintenance_mode && state.maintenance_active && !state.maintenance_timed_out &&
            (uint32_t)(now_ms - state.maintenance_started_ms) >= MAINTENANCE_TIMEOUT_MS) {
            (void)can_link_maintenance_push_stop(state.maintenance_midi_note, true);
            state.maintenance_timed_out = true;
            state.last_note_event_ms = now_ms;
        }
        matrix_scan_poll(handle_matrix_transition, &state);
        flush_phys_batch(&state);
        process_event_queue(&state, now_ms);

        // 2. Activité CAN (union de toutes les sources) puis service CAN.
        can_link_set_note_activity(
            note_state_any_active(&state.notes) || state.combo.output_note_active ||
                midi_router_any_active(&state.router) || state.maintenance_active,
            state.last_note_event_ms);
        can_link_poll();

        // 3. USB (service + déconnexion), Raw HID puis réception MIDI IN bornée.
        midi_task();
        usb_bridge_task();
        if (midi_usb_take_disconnect()) {
            midi_router_purge_source(&state.router, MIDI_ROUTE_SOURCE_USB_IN);
            // ADR-0033 : aucune trame Raw HID périmée. Quitter HOST_KBD sans
            // purger virt ici : purge_virtual_positions() doit produire les
            // relâchements effectifs et les faire passer par process_event_queue.
            usb_bridge_reset();
            if (state.host_kbd_mode) {
                state.host_kbd_mode = false;
                release_combo_output(&state);
                combo_reset(&state.combo);
                diag_out_printf_class(DIAG_CLASS_ALWAYS, "[BRIDGE] host_kbd=OFF\n");
            }
            purge_virtual_positions(&state);
            if (state.matrix_event_count > 0u) {
                process_event_queue(&state, now_ms);
            }
        }
        {
            uint8_t reports[BRIDGE_RX_REPORTS_PER_LOOP][BRIDGE_REPORT_SIZE];
            const uint8_t report_count = usb_bridge_receive(
                &reports[0][0], (uint8_t)BRIDGE_RX_REPORTS_PER_LOOP);

            // Chaque rapport est un lot de scan distinct : il est traité avant
            // le suivant pour que l'ordre relâchement puis appui reste correct.
            for (uint8_t index = 0u; index < report_count; ++index) {
                bridge_process_report(&state, reports[index], BRIDGE_REPORT_SIZE);
                if (state.matrix_event_count > 0u) {
                    process_event_queue(&state, now_ms);
                }
            }
        }
        if (!state.maintenance_mode) {
            midi_event_t usb_events[MIDI_RX_EVENTS_PER_LOOP];
            midi_event_t din_events[MIDI_RX_EVENTS_PER_LOOP];
            uint8_t count;
            uint8_t index;

            count = midi_usb_receive(usb_events, (uint8_t)MIDI_RX_EVENTS_PER_LOOP);
            for (index = 0u; index < count; ++index) {
                if (midi_router_handle_event(&state.router, MIDI_ROUTE_SOURCE_USB_IN,
                                             &usb_events[index], false)) {
                    state.last_note_event_ms = now_ms;
                }
            }

            count = midi_din_receive(din_events, (uint8_t)MIDI_RX_EVENTS_PER_LOOP);
            for (index = 0u; index < count; ++index) {
                if (midi_router_handle_event(&state.router, MIDI_ROUTE_SOURCE_DIN_IN,
                                             &din_events[index], false)) {
                    state.last_note_event_ms = now_ms;
                }
            }
        } else {
            // En maintenance, drainer sans rien activer.
            midi_event_t discarded[MIDI_RX_EVENTS_PER_LOOP];
            (void)midi_usb_receive(discarded, (uint8_t)MIDI_RX_EVENTS_PER_LOOP);
            (void)midi_din_receive(discarded, (uint8_t)MIDI_RX_EVENTS_PER_LOOP);
        }

        // 4. Tâches secondaires non temps réel.
        bringup_console_poll();
        usb_log_task();
        midi_din_task();
        sleep_us(215);
    }
}