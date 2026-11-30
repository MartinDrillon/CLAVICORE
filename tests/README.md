# tests — harnais de test et campagnes

## Tests automatiques (hôte)

`host/` — compilés et exécutés par `run_host_tests.ps1` (gcc, `-Wall -Wextra
-Werror -pedantic`), 7 binaires : `test_keycode_alteration`, `test_combo`,
`test_profile_sync`, `test_solenoid_wake`, `test_diag_out`,
`test_console_tuning`, `test_phase3_helpers`.

```powershell
powershell -File tests\host\run_host_tests.ps1
```

Référence : 1312 vérifications, 0 échec au 2026-11-04 (`test_combo` 183) ;
`test_keycode_alteration` 546 vérifications, 0 échec au 2026-11-11.

## Outils de banc

`tools/` — `gen_profile_inject.c`, `moteur_swd_profile.ps1`.

## Procédures manuelles

- **À la racine de `tests/`** : procédures actuelles (détail build pour les
  agents et protocole keymap manuel) : `build_clavier_windows.md`,
  `build_moteur_windows.md`, `clavier_keycode_keymap_manual.md`.
- **`historique/`** : campagnes de bring-up datées (`moteur_phase2a.md`,
  `bringup_commissioning_provisoire.md`, `ipropi_selftest_phase3b.md`,
  `phase3b_bout_en_bout.md`, `phase3b_maintenance.md`,
  `phase3b_profil_tuning.md`, `procedure_adr0023_sync_profil.md`,
  `procedure_adr0024_reveil_uptime.md`, `procedure_adr0025_journal_niveaux.md`,
  `can_phase3_uid.md`, `clavier_alteration_manual.md`,
  `clavier_matrix_scan_manual.md`, `clavier_usb_midi_manual.md`) ; résumé des
  campagnes : [`historique-bringup.md`](historique-bringup.md).

## Build et flash des deux cartes

Une seule procédure canonique (UF2 pour le Clavier, ELF + SWD/OpenOCD pour le
Moteur) : [`docs/specs/setup-build-flash.md`](../docs/specs/setup-build-flash.md).

## Quelles features, testées où

[`docs/specs/features.md`](../docs/specs/features.md).
