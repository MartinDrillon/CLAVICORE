# Tests hÃ´te (PC) des helpers purs de l'ADR-0003. NÃ©cessite gcc (MinGW-w64/WinLibs) dans le PATH.
# Usage (depuis n'importe oÃ¹) : powershell -File tests\host\run_host_tests.ps1
$ErrorActionPreference = "Stop"
$root = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$out = Join-Path $root "build\host_tests"
New-Item -ItemType Directory -Force -Path $out | Out-Null

$exe = Join-Path $out "test_phase3_helpers.exe"
& gcc -std=c11 -Wall -Wextra -Werror -pedantic `
    -I (Join-Path $root "shared\protocol") -I (Join-Path $root "firmware\clavier\src") `
    -I (Join-Path $root "firmware\moteur\src") `
    (Join-Path $PSScriptRoot "test_phase3_helpers.c") `
    (Join-Path $root "shared\protocol\can_protocol.c") `
    (Join-Path $root "shared\protocol\commissioning_table.c") `
    (Join-Path $root "shared\protocol\solenoid_profile.c") `
    (Join-Path $root "firmware\clavier\src\diag_log.c") `
    (Join-Path $root "firmware\clavier\src\profile_tuning.c") `
    (Join-Path $root "firmware\moteur\src\ipropi_ohm.c") `
    -o $exe
if ($LASTEXITCODE -ne 0) { throw "Compilation hote en echec" }

& $exe
if ($LASTEXITCODE -ne 0) { throw "Tests hote en echec" }

# Console de réglage à chaud (ADR-0015) : bringup_console.c compilé tel quel avec
# des doublures de can_link et usb_log.
$exe2 = Join-Path $out "test_console_tuning.exe"
& gcc -std=c11 -Wall -Wextra -Werror -pedantic `
    -I (Join-Path $root "shared\protocol") -I (Join-Path $root "firmware\clavier\src") `
    (Join-Path $PSScriptRoot "test_console_tuning.c") `
    (Join-Path $root "firmware\clavier\src\bringup_console.c") `
    (Join-Path $root "firmware\clavier\src\profile_tuning.c") `
    (Join-Path $root "shared\protocol\solenoid_profile.c") `
    -o $exe2
if ($LASTEXITCODE -ne 0) { throw "Compilation hote (console) en echec" }

& $exe2
if ($LASTEXITCODE -ne 0) { throw "Tests hote (console) en echec" }

# Règles pures de synchronisation du profil (ADR-0023).
$exe3 = Join-Path $out "test_profile_sync.exe"
& gcc -std=c11 -Wall -Wextra -Werror -pedantic `
    -I (Join-Path $root "shared\protocol") -I (Join-Path $root "firmware\clavier\src") `
    (Join-Path $PSScriptRoot "test_profile_sync.c") `
    -o $exe3
if ($LASTEXITCODE -ne 0) { throw "Compilation hote (profile sync) en echec" }

& $exe3
if ($LASTEXITCODE -ne 0) { throw "Tests hote (profile sync) en echec" }

# Pilote réel de réveil (ADR-0024), avec GPIO/PWM simulés.
$exe4 = Join-Path $out "test_solenoid_wake.exe"
& gcc -std=c11 -Wall -Wextra -Werror -pedantic `
    -I (Join-Path $PSScriptRoot "stubs") `
    -I (Join-Path $root "shared\protocol") -I (Join-Path $root "firmware\moteur\src") `
    (Join-Path $PSScriptRoot "test_solenoid_wake.c") `
    -o $exe4
if ($LASTEXITCODE -ne 0) { throw "Compilation hote (wake) en echec" }

& $exe4
if ($LASTEXITCODE -ne 0) { throw "Tests hote (wake) en echec" }

# Point d'émission journal ADR-0025 avec horloge Pico simulée.
$exe5 = Join-Path $out "test_diag_out.exe"
& gcc -std=c11 -Wall -Wextra -Werror -pedantic `
    -I (Join-Path $PSScriptRoot "stubs") `
    -I (Join-Path $root "firmware\clavier\src") `
    (Join-Path $PSScriptRoot "test_diag_out.c") `
    (Join-Path $root "firmware\clavier\src\diag_out.c") `
    -o $exe5
if ($LASTEXITCODE -ne 0) { throw "Compilation hote (diag_out) en echec" }

& $exe5
if ($LASTEXITCODE -ne 0) { throw "Tests hote (diag_out) en echec" }

# Resolution d'alteration a deux modificateurs maintenus (ADR-0026).
$exe6 = Join-Path $out "test_keycode_alteration.exe"
& gcc -std=c11 -Wall -Wextra -Werror -pedantic `
    -I (Join-Path $root "firmware\clavier\src") `
    (Join-Path $PSScriptRoot "test_keycode_alteration.c") `
    (Join-Path $root "firmware\clavier\src\keycode.c") `
    (Join-Path $root "firmware\clavier\src\keymap.c") `
    (Join-Path $root "firmware\clavier\src\note_state.c") `
    -o $exe6
if ($LASTEXITCODE -ne 0) { throw "Compilation hote (alteration) en echec" }

& $exe6
if ($LASTEXITCODE -ne 0) { throw "Tests hote (alteration) en echec" }

# Moteur pur des combos de positions (ADR-0031), horloge factice.
$exe7 = Join-Path $out "test_combo.exe"
& gcc -std=c11 -Wall -Wextra -Werror -pedantic `
    -I (Join-Path $root "firmware\clavier\src") `
    (Join-Path $PSScriptRoot "test_combo.c") `
    (Join-Path $root "firmware\clavier\src\combo.c") `
    (Join-Path $root "firmware\clavier\src\keymap.c") `
    -o $exe7
if ($LASTEXITCODE -ne 0) { throw "Compilation hote (combo) en echec" }

& $exe7
if ($LASTEXITCODE -ne 0) { throw "Tests hote (combo) en echec" }

# Decodeurs MIDI purs (ADR-0032) : flux DIN et paquets USB-MIDI.
$exe8 = Join-Path $out "test_midi_parse.exe"
& gcc -std=c11 -Wall -Wextra -Werror -pedantic `
    -I (Join-Path $root "firmware\clavier\src") `
    (Join-Path $PSScriptRoot "test_midi_parse.c") `
    (Join-Path $root "firmware\clavier\src\midi_parse.c") `
    -o $exe8
if ($LASTEXITCODE -ne 0) { throw "Compilation hote (midi_parse) en echec" }

& $exe8
if ($LASTEXITCODE -ne 0) { throw "Tests hote (midi_parse) en echec" }

# Arbitre multi-sources solenoides et routage MIDI (ADR-0032).
$exe9 = Join-Path $out "test_midi_router.exe"
& gcc -std=c11 -Wall -Wextra -Werror -pedantic `
    -I (Join-Path $root "firmware\clavier\src") `
    (Join-Path $PSScriptRoot "test_midi_router.c") `
    (Join-Path $root "firmware\clavier\src\midi_router.c") `
    -o $exe9
if ($LASTEXITCODE -ne 0) { throw "Compilation hote (midi_router) en echec" }

& $exe9
if ($LASTEXITCODE -ne 0) { throw "Tests hote (midi_router) en echec" }

# Keycodes de commande MIDI (ADR-0032).
$exe10 = Join-Path $out "test_midi_keycodes.exe"
& gcc -std=c11 -Wall -Wextra -Werror -pedantic `
    -I (Join-Path $root "firmware\clavier\src") `
    (Join-Path $PSScriptRoot "test_midi_keycodes.c") `
    (Join-Path $root "firmware\clavier\src\keycode.c") `
    -o $exe10
if ($LASTEXITCODE -ne 0) { throw "Compilation hote (midi_keycodes) en echec" }

& $exe10
if ($LASTEXITCODE -ne 0) { throw "Tests hote (midi_keycodes) en echec" }

# Protocole Raw HID v1 (ADR-0033) : encodage/decodage des trames de 64 octets.
$exe11 = Join-Path $out "test_bridge_proto.exe"
& gcc -std=c11 -Wall -Wextra -Werror -pedantic `
    -I (Join-Path $root "firmware\clavier\src") `
    (Join-Path $PSScriptRoot "test_bridge_proto.c") `
    (Join-Path $root "firmware\clavier\src\bridge_proto.c") `
    -o $exe11
if ($LASTEXITCODE -ne 0) { throw "Compilation hote (bridge_proto) en echec" }

& $exe11
if ($LASTEXITCODE -ne 0) { throw "Tests hote (bridge_proto) en echec" }

# Arbitre phys/virt des positions 1..84 (ADR-0033).
$exe12 = Join-Path $out "test_position_arbiter.exe"
& gcc -std=c11 -Wall -Wextra -Werror -pedantic `
    -I (Join-Path $root "firmware\clavier\src") `
    (Join-Path $PSScriptRoot "test_position_arbiter.c") `
    (Join-Path $root "firmware\clavier\src\position_arbiter.c") `
    -o $exe12
if ($LASTEXITCODE -ne 0) { throw "Compilation hote (position_arbiter) en echec" }

& $exe12
if ($LASTEXITCODE -ne 0) { throw "Tests hote (position_arbiter) en echec" }
