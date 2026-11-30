# docs/usage — jouer et modifier le clavier au quotidien

Ce dossier est le point d'entrée **usage** : tout ce dont tu as besoin quand tu
modifies le keymap, les constantes du profil ou la console. Le développement
firmware, lui, vit dans `docs/specs/` (voir la carte dans
[`docs/harness/README.md`](../harness/README.md)).

> Aucune position de keycode n'est normative : tu les déplaces à la volée dans
> `firmware/clavier/src/keymap.c`.

## Le keymap et les comportements de touches

- [keycodes.md](keycodes.md) — **banque de comportements musicaux** : ce que
  chaque keycode fait à l'oreille (`ALT_B`, `CLE_D`, `TEMP_B`, transpositions…).
  C'est ici que tu pioches.
- [keycodes-software.md](keycodes-software.md) — fonctionnement logiciel
  (codage, kinds, ordre de résolution), si tu veux comprendre le mécanisme.
- [combos.md](combos.md) — combos : plusieurs touches ensemble → un seul
  keycode.
- [clavier_keymap.json](clavier_keymap.json) — keymap actuel (instantané
  annoté ; les positions y sont indicatives).
- [LAYOUT DE LA MATRICE.txt](LAYOUT%20DE%20LA%20MATRICE.txt) — plan physique
  de la matrice.

## Console et profil au banc

- [commandes-putty.md](commandes-putty.md) — commandes PuTTY du Clavier
  (profil, auto-test, niveaux de log, diagnostic).
- [procedure-profil-solenoides.md](procedure-profil-solenoides.md) — réglage
  du profil d'activation des solénoïdes au banc.

## Tester un changement de keymap

- [`docs/specs/setup-build-flash.md`](../specs/setup-build-flash.md) — build et
  flash des deux cartes (UF2 pour le Clavier, ELF/SWD pour le Moteur) sous
  Windows.

## Pour aller plus loin

- Architecture et protocoles (développement) : [`docs/specs/`](../specs/)
  (`Detail_architecture.md`, `CAN.md`, `profil-solenoides.md`,
  `features.md`).
- Décisions d'architecture (ADR) et leur historique : [`docs/adr/`](../adr/)
  (`INDEX.md`, `ARCHITECTURE_CURRENT.md`).
- Historique des campagnes de test : `tests/historique/` et
  `tests/historique-bringup.md`.
