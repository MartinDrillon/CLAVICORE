# Historique des campagnes de bring-up et de test (matériel + hôte)

Une ligne par campagne, de la plus ancienne à la plus récente. « Banc en
attente » = validé en tests hôte uniquement, pas encore exécuté sur matériel.
Les procédures détaillées sont dans `tests/` (racine) et `tests/historique/`.

| Date | Campagne | Résultat | Procédure |
|---|---|---|---|
| ≤ 2026-10-17 | Phase 1 : matrice clavier + MIDI | fait | `historique/clavier_matrix_scan_manual.md`, `historique/clavier_usb_midi_manual.md` |
| 2026-10-17/18 | Phase 3a : CAN, relevé UID (`A3FA4C99CA526F4B`) | **validée sur bus réel** | `historique/can_phase3_uid.md`, addenda ADR-0003 |
| 2026-10-18 | Seuil IPROPI validé empiriquement | fait | `historique/ipropi_selftest_phase3b.md`, addendum ADR-0004 |
| 2026-10-18 | MAINTENANCE push-only (ADR-0006) | implémenté | `historique/phase3b_maintenance.md` |
| 2026-10-19 | HOLD limité à 20 s (ADR-0007) | implémenté | `historique/phase3b_maintenance.md`, `historique/phase3b_profil_tuning.md` |
| 2026-10-21 | Builds Windows Clavier + Moteur | validés, 0 warning | `build_clavier_windows.md`, `build_moteur_windows.md` |
| 2026-10-21 | Commissioning provisoire v2 + mesure ohm | hôte OK, **banc à faire** | `historique/bringup_commissioning_provisoire.md` |
| 2026-10-21→25 | Profil v3 + phase IMPACT | hôte OK, **matériel à faire** | `historique/phase3b_profil_tuning.md` §2.4 |
| 2026-10-24 | ADR-0023/0024/0025 (sync profil, réveil, journal) | hôte **581 vérif., 0 échec**, **banc en attente** | `docs/specs/historique/validation-adr-0023-25-2026-10-24.md`, `historique/procedure_adr0023/0024/0025*.md` |
| 2026-10-25 | ADR-0026 : altérations à deux touches | hôte `test_keycode_alteration` ; manuel non exécuté | `historique/clavier_alteration_manual.md`, `clavier_keycode_keymap_manual.md` |
| 2026-10-28 | ADR-0028 : inversion canal→touche intra-carte | hôte uniquement | — |
| 2026-10-31 | Correction sync profil (ADR-0016) | hôte **1044 vérif., 0 échec** (`test_profile_sync` 46/46), banc non acquis | `historique/procedure_adr0023_sync_profil.md` |
| 2026-11-04 | ADR-0030 (`T_TEMP_*` par côté) et ADR-0031 (combos) | hôte **1312 vérif., 0 échec** (`test_combo` 183), builds 0/0, **matériel non acquis** | `docs/usage/combos.md`, `docs/specs/historique/historique-implementation.md` |
| 2026-11-11 | Amendement TEMP ±1 (ADR-0029 §5) + archivage ADR-0011/0026/0029/0030/0031 | hôte 546 vérif. keycode 0 échec, builds 0/0 ; documentaire | `docs/adr/INDEX.md`, `docs/usage/keycodes-software.md` |

État des validations matérielles en attente (2026-11-12) : campagnes
`historique/procedure_adr0023/0024/0025*`, bus muet / carte branchée après boot
(`historique/procedure_adr0023_sync_profil.md` §2.1), commissioning complet 5
cartes, combos sur matériel.
