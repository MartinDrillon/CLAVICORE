#!/usr/bin/env bash
# Tests hôte (PC/Linux) des helpers purs de l'ADR-0003. Nécessite gcc dans le PATH.
# Équivalent Linux de run_host_tests.ps1.
# Usage (depuis n'importe où) : tests/host/run_host_tests.sh
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
HERE="$ROOT/tests/host"
OUT="$ROOT/build/host_tests"
mkdir -p "$OUT"

CFLAGS=(-std=c11 -Wall -Wextra -Werror -pedantic)

run_test() {
    local name="$1"
    shift
    local -a includes=()
    while [[ $# -gt 0 && "$1" != "--" ]]; do
        includes+=(-I "$1")
        shift
    done
    if [[ $# -eq 0 ]]; then
        echo "Erreur : séparateur -- manquant pour $name" >&2
        exit 1
    fi
    shift
    local -a sources=("$@")
    local exe="$OUT/$name"

    echo "== Compilation hôte ($name) =="
    if ! gcc "${CFLAGS[@]}" "${includes[@]}" "${sources[@]}" -o "$exe"; then
        echo "Compilation hôte ($name) en échec" >&2
        exit 1
    fi

    echo "== Exécution hôte ($name) =="
    if ! "$exe"; then
        echo "Tests hôte ($name) en échec" >&2
        exit 1
    fi
}

# Helpers purs de l'ADR-0003.
run_test test_phase3_helpers \
    "$ROOT/shared/protocol" "$ROOT/firmware/clavier/src" "$ROOT/firmware/moteur/src" -- \
    "$HERE/test_phase3_helpers.c" \
    "$ROOT/shared/protocol/can_protocol.c" \
    "$ROOT/shared/protocol/commissioning_table.c" \
    "$ROOT/shared/protocol/solenoid_profile.c" \
    "$ROOT/firmware/clavier/src/diag_log.c" \
    "$ROOT/firmware/clavier/src/profile_tuning.c" \
    "$ROOT/firmware/moteur/src/ipropi_ohm.c"

# Console de réglage à chaud (ADR-0015) : bringup_console.c compilé tel quel avec
# des doublures de can_link et usb_log.
run_test test_console_tuning \
    "$ROOT/shared/protocol" "$ROOT/firmware/clavier/src" -- \
    "$HERE/test_console_tuning.c" \
    "$ROOT/firmware/clavier/src/bringup_console.c" \
    "$ROOT/firmware/clavier/src/profile_tuning.c" \
    "$ROOT/shared/protocol/solenoid_profile.c"

# Règles pures de synchronisation du profil (ADR-0023).
run_test test_profile_sync \
    "$ROOT/shared/protocol" "$ROOT/firmware/clavier/src" -- \
    "$HERE/test_profile_sync.c"

# Pilote réel de réveil (ADR-0024), avec GPIO/PWM simulés.
run_test test_solenoid_wake \
    "$HERE/stubs" "$ROOT/shared/protocol" "$ROOT/firmware/moteur/src" -- \
    "$HERE/test_solenoid_wake.c"

# Point d'émission journal ADR-0025 avec horloge Pico simulée.
run_test test_diag_out \
    "$HERE/stubs" "$ROOT/firmware/clavier/src" -- \
    "$HERE/test_diag_out.c" \
    "$ROOT/firmware/clavier/src/diag_out.c"

# Résolution d'altération à deux modificateurs maintenus (ADR-0026).
run_test test_keycode_alteration \
    "$ROOT/firmware/clavier/src" -- \
    "$HERE/test_keycode_alteration.c" \
    "$ROOT/firmware/clavier/src/keycode.c" \
    "$ROOT/firmware/clavier/src/keymap.c" \
    "$ROOT/firmware/clavier/src/note_state.c"

# Moteur pur des combos de positions (ADR-0031), horloge factice.
run_test test_combo \
    "$ROOT/firmware/clavier/src" -- \
    "$HERE/test_combo.c" \
    "$ROOT/firmware/clavier/src/combo.c" \
    "$ROOT/firmware/clavier/src/keymap.c"

# Décodeurs MIDI purs (ADR-0032) : flux DIN et paquets USB-MIDI.
run_test test_midi_parse \
    "$ROOT/firmware/clavier/src" -- \
    "$HERE/test_midi_parse.c" \
    "$ROOT/firmware/clavier/src/midi_parse.c"

# Arbitre multi-sources solénoïdes et routage MIDI (ADR-0032).
run_test test_midi_router \
    "$ROOT/firmware/clavier/src" -- \
    "$HERE/test_midi_router.c" \
    "$ROOT/firmware/clavier/src/midi_router.c"

# Keycodes de commande MIDI (ADR-0032).
run_test test_midi_keycodes \
    "$ROOT/firmware/clavier/src" -- \
    "$HERE/test_midi_keycodes.c" \
    "$ROOT/firmware/clavier/src/keycode.c"

# Protocole Raw HID v1 (ADR-0033) : encodage/décodage des trames de 64 octets.
run_test test_bridge_proto \
    "$ROOT/firmware/clavier/src" -- \
    "$HERE/test_bridge_proto.c" \
    "$ROOT/firmware/clavier/src/bridge_proto.c"

# Arbitre phys/virt des positions 1..84 (ADR-0033).
run_test test_position_arbiter \
    "$ROOT/firmware/clavier/src" -- \
    "$HERE/test_position_arbiter.c" \
    "$ROOT/firmware/clavier/src/position_arbiter.c"
