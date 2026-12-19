# Features actuelles — résumé et où les tester

Firmware fonctionnel au 2026-11-12. « Hôte » = binaire compilé par
`tests/host/run_host_tests.ps1` ; « banc » = procédure manuelle dans
`tests/` ; beaucoup de campagnes banc restent **en attente** (voir
[`tests/historique-bringup.md`](../tests/historique-bringup.md)).

| Feature | Ce que ça fait | Test hôte | Test banc / console |
|---|---|---|---|
| Matrice 80 touches |Lecture des touches, anti-rebond | — | `tests/historique/clavier_matrix_scan_manual.md` |
| Keycodes de jeu (`n_*`, `none`, `get_uid`, `t_glob_*`, `t_oct_*`) | Notes fixes et fonctions de contrôle | `test_keycode_alteration` | `tests/clavier_keycode_keymap_manual.md` ; UID : `tests/historique/can_phase3_uid.md` |
| Altérations maintenues `alt_b`/`alt_d`, armures `cle_b`/`cle_d`, temporaires `temp_b`/`temp_d` | Bémol/dièse, armure, ±1 demi-ton au jeu | `test_keycode_alteration` (546 vérif.) | `tests/historique/clavier_alteration_manual.md` ; doc : [keycodes.md](keycodes.md) |
| Transpositions temporaires par côté `t_temp_*` + `untranspose` | Transposer sans réécrire le keymap | `test_keycode_alteration` | `tests/clavier_keycode_keymap_manual.md` §4 |
| MIDI USB composite + DIN | Notes vers un hôte MIDI | — | `tests/historique/clavier_usb_midi_manual.md` |
| Combos de positions (2..8 → 1 keycode) | Raccourcis par accords | `test_combo` (183 vérif.) | table livrée vide, **matériel non validé** ; doc : [combos.md](combos.md) |
| Auto-test IPROPI + commissioning (UID→canal→touche) | Découvrir et occuper les solénoïdes (bouton 3 s), table persistante | `test_phase3_helpers` | `tests/historique/ipropi_selftest_phase3b.md`, `tests/historique/bringup_commissioning_provisoire.md`, `tests/historique/phase3b_bout_en_bout.md` ; PuTTY `t`, `d`, `m` |
| Commande solénoïde `0x100` (DLC 7 depuis ADR-0034) | Une touche actionne le bon solénoïde, avec duty PULL par corde | — | `tests/historique/phase3b_bout_en_bout.md` (validité matérielle à établir) |
| Profil solénoïdes v4 (IMPACT/PULL/HOLD/RELEASE + décroissance PULL par corde `pull_duty_decrease`, ADR-0034 ; CRC32, flash A/B) | Régler le toucher, survivre coupure/reflash | `test_profile_sync` | `tests/historique/phase3b_profil_tuning.md` ; PuTTY `p show\|send\|reset` |
| Réglage à chaud du profil (console) | Modifier durées/duties au banc sans recompiler | `test_console_tuning` | PuTTY `p set` / `p diff` (voir [commandes-putty.md](commandes-putty.md)) |
| Réveil driver one-shot (`wake_delay_us`) | Premier appui après réveil joué sans rejeu | `test_solenoid_wake` | `tests/historique/procedure_adr0024_reveil_uptime.md` (en attente) |
| Journal CDC à niveaux + `m stats` + `CARD_EVENT` | Diagnostiquer sans SysEx | `test_diag_out` | PuTTY `l 0\|1\|2`, `l t`, `m stats` ; `tests/historique/procedure_adr0025_journal_niveaux.md` |
| Mode MAINTENANCE (poussée inverse, bornée 20 s) | Entretenir une touche hors MIDI | — | `tests/historique/phase3b_maintenance.md` |
| Synchronisation profil à 3 tentatives | Démarrer malgré une carte absente | `test_profile_sync` (46/46) | `tests/historique/procedure_adr0023_sync_profil.md` (non acquis) |

Build + flash des deux cartes : [setup-build-flash.md](setup-build-flash.md).
Usage keymap / keycodes : [`../usage/README.md`](../usage/README.md).
