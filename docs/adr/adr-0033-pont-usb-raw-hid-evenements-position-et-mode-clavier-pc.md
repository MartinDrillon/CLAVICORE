---
title: "ADR-0033: Interface USB Raw HID bidirectionnelle d'événements de position (1..84) et mode clavier PC"
status: "Accepted"
date: "2026-12-12"
authors: "Agent Maître"
tags: ["architecture", "firmware", "usb", "protocol"]
supersedes: ""
superseded_by: ""
---

### Status
**Accepted**

Cette décision étend le firmware Clavier (`firmware/clavier/`) en cohérence avec
ADR-0005/0025 (journal CDC), ADR-0012 (mode MAINTENANCE), ADR-0014 (profil
d'activation côté Moteur) et ADR-0032 (USB MIDI bidirectionnel + CDC + arbitre
multi-sources). Elle ne remplace ni n'amende aucune ADR existante.

Aucune dérogation aux invariants d'`AGENTS.md` :
* **invariants 1, 2 & 3** : `firmware/moteur/` et `shared/protocol/` restent
  inchangés ; toute note déclenchée via position virtuelle passe par le moteur
  musical et la table de commissioning existants ;
* **invariant 4** : aucune limite électrique ni coupure temporelle n'est
  ajoutée ; les purges sur déconnexion USB / changement de mode sont des
  protections anti-notes-collées identiques à ADR-0032 ;
* **invariant 5** : cette ADR formalise la nouvelle interface USB avant toute
  implémentation ;
* **invariant 6** : le nouveau keycode `host_kbd` n'est assigné à aucune
  position dans `keymap.c`.

### Context

Le Clavicore expose aujourd'hui un périphérique USB Device composite **MIDI +
CDC** (`usb_descriptors.c`, 3 paires d'endpoints utilisées sur 15 disponibles).
L'entrée `USB MIDI IN` (ADR-0032) ne reçoit que des notes brutes (MIDI 36–84) :
elle ne traverse ni `keymap.c`, ni les armures (`cle_*`), ni les altérations
(`alt_*`, `temp_*`), ni les transpositions (`t_*`), ni les combos.

Le besoin est d'établir une **communication bidirectionnelle par position
canonique de matrice (`1..84`)** entre le Clavicore et un compagnon logiciel
sur PC (dépôt séparé), afin de couvrir deux usages symétriques sans dupliquer
`keymap.c` ni le keymap ZMK du clavier bureautique (`iteMX2`) :

1. **Pilotage du Clavicore depuis un clavier externe (`iteMX2` → PC →
   Clavicore)** : injecter des appuis/relâchements de positions `1..84` qui
   bénéficient automatiquement de tout le moteur musical du Clavicore et
   suivent toute modification de `keymap.c`.
2. **Clavicore vers PC (retour visuel d'apprentissage et mode « Clavier PC »
   BÉPO)** : émettre vers le PC les événements physiques réels `1..84` du
   Clavicore, soit en lecture seule pendant le jeu, soit en mode « Clavier PC »
   qui suspend la sortie musicale locale pour utiliser le Clavicore comme
   clavier bureautique via le compagnon PC.

Sous Windows, les ports COM (CDC PuTTY) et de nombreux clients MIDI (WinMM)
imposent un accès exclusif : réutiliser CDC ou USB MIDI empêcherait de garder
PuTTY, un logiciel MIDI et le compagnon ouverts simultanément.

### Decision

#### 1. Transport USB : troisième interface Raw HID dédiée

* Le descripteur USB composite de `firmware/clavier/` passe de `MIDI + CDC` à
  **`MIDI + CDC + Raw HID`** (`CFG_TUD_HID = 1`, `usb_descriptors.c`) :
  * Interface `ITF_NUM_HID` : Usage Page vendeur `0xFF60`, Usage `0x0061`,
    rapports fixes de **64 octets** (`IN` et `OUT`), endpoints `0x04` (OUT) et
    `0x84` (IN), polling `1 ms`.
  * `idProduct` incrémenté de `0x4011` à **`0x4012`** pour forcer Windows à
    énumérer proprement le nouveau descripteur composite sans conflit de cache
    registre.
* PuTTY (CDC) et les logiciels MIDI (USB MIDI) restent simultanément
  utilisables sans conflit. `PIO0_IRQ_0` (CAN) conserve la priorité 0.

#### 2. Protocole binaire Raw HID v1 (paquets de 64 octets, zéro-paddés)

En-tête commun : `byte[0] = 0x01` (version), `byte[1] = msg_type`,
`byte[2] = payload_len` (`0..61`), `byte[3..63]` = payload.

* **Hôte PC → Clavicore (OUT)** :
  * `0x01` **`VIRT_KEY_EVENTS`** : `payload_len = 2 * N` (`1 ≤ N ≤ 30`), suites
    de paires `[pos, pressed]` (`pos ∈ 1..84`, `pressed ∈ {0, 1}`). Un accord
    arrivant dans un même rapport est injecté dans le même lot de scan.
  * `0x02` **`VIRT_RELEASE_ALL`** (`payload_len = 0`) : relâche immédiatement
    toutes les positions tenues virtuellement (sans affecter les touches
    physiques tenues).
  * `0x03` **`GET_STATUS`** (`payload_len = 0`) : demande l'émission immédiate
    d'un paquet `STATUS`.
  * `0x04` **`SET_HOST_KBD`** (`payload_len = 1`, `byte[3] ∈ {0, 1}`) :
    active ou désactive le mode « Clavier PC » (refusé en maintenance).
* **Clavicore → Hôte PC (IN)** :
  * `0x81` **`PHYS_KEY_EVENTS`** : `payload_len = 2 * N` (`1 ≤ N ≤ 30`), suites
    de paires `[pos, pressed]` issues **exclusivement du scan matriciel
    physique** (jamais des touches virtuelles → boucle d'écho impossible).
  * `0x82` **`STATUS`** (`payload_len = 4`) :
    `[flags, keymap_pos_count (= 84), virt_held_count, phys_held_count]` où
    `flags` porte `bit 0 = host_kbd`, `bit 1 = maintenance`,
    `bit 2 = local_solenoids`, `bit 3 = usb_midi_out`. Émis sur `GET_STATUS` et
    à chaque transition de `host_kbd` ou `maintenance`.
  * `0x83` **`PROTOCOL_ERROR`** (`payload_len = 2`) :
    `[rejected_msg_type, reason]` (`1 = bad_version`, `2 = unknown_type`,
    `3 = bad_length`, `4 = bad_position`, `5 = rejected_in_mode`).

#### 3. Arbitre de positions (`phys_held || virt_held`) et anti-notes-collées

* Un module C pur (testable sur hôte) tient séparément `phys_held[85]` et
  `virt_held[85]` pour les positions `1..84` :
  * En jeu normal, l'état effectif injecté dans la file 3 passes de `main.c`
    (modificateurs → autres appuis → relâchements, puis `combo` et
    `dispatch_keycode`) est `effective[pos] = phys_held[pos] || virt_held[pos]`.
  * Une transition n'est émise vers le moteur musical que sur changement réel
    d'état effectif (`0→1` ou `1→0`), protégeant `note_state` et `combo`
    (mono-source par position) contre tout double appui ou relâchement
    prématuré.
  * Sur **déconnexion USB** (`tud_mounted()` `true → false`), sur
    `VIRT_RELEASE_ALL`, ou à l'entrée en mode `MAINTENANCE` / `HOST_KBD`,
    `virt_held` est remis à zéro et seules les positions virtuelles non tenues
    physiquement émettent un relâchement effectif.

#### 4. Mode « Clavier PC » et nouveau keycode `host_kbd`

* Nouveau keycode `host_kbd` dans `keycode.h` (`KEYCODE_HOST_KBD`, kind `23`,
  code `0x1700`, libellé diagnostic `HOST_KBD`), agissant à l'appui simple
  (direct ou en sortie de combo), non assigné dans `keymap.c` (invariant 6),
  non persisté (OFF au boot), non affecté par `untranspose`.
* **Entrée en `HOST_KBD`** (par keycode `host_kbd` ou commande PC
  `SET_HOST_KBD(1)` ; refusée si USB non monté ou si `MAINTENANCE` actif) :
  * Purge immédiatement les notes locales, les combos actifs et `virt_held`
    (anti-notes-collées), émet `STATUS` et journalise `[BRIDGE] host_kbd=ON`.
* **Pendant `HOST_KBD`** :
  * Les événements **physiques** sont émis en `PHYS_KEY_EVENTS` dès le scan
    matriciel (aucune latence de combo ajoutée pour la frappe PC).
  * Côté moteur musical, seul le keycode `host_kbd` (touche directe ou combo)
    reste actif pour quitter le mode ; tout autre keycode physique est ignoré.
  * `VIRT_KEY_EVENTS` est refusé (`PROTOCOL_ERROR`, `rejected_in_mode`).
* **Sortie de `HOST_KBD`** (par `host_kbd`, `SET_HOST_KBD(0)`, déconnexion USB,
  ou entrée en `MAINTENANCE`) : réinitialise l'état combo, émet `STATUS` et
  journalise `[BRIDGE] host_kbd=OFF`.
* **Priorité `MAINTENANCE`** : en mode maintenance, `HOST_KBD` est coupé,
  `virt_held` est purgé, et `VIRT_KEY_EVENTS` / `SET_HOST_KBD(1)` sont refusés.

### Consequences

#### Positive
* **POS-001**: L'iteMX2 pilote 100 % du moteur musical Clavicore (notes,
  armures, altérations, transpositions, combos, solénoïdes, MIDI OUT) et suit
  automatiquement toute évolution de `keymap.c`.
* **POS-002**: Le Clavicore peut fonctionner à la fois en retour visuel
  d'apprentissage (mode jeu) et en clavier bureautique BÉPO (mode `HOST_KBD`)
  sans dupliquer de layout BÉPO dans le firmware C.
* **POS-003**: PuTTY (CDC), Ableton/MIDI (USB MIDI) et le compagnon PC (Raw
  HID) cohabitent simultanément sous Windows sans pilote externe.
* **POS-004**: Protocole binaire et arbitre `phys || virt` sont en C pur,
  intégralement testables sur hôte (`tests/host/`).

#### Negative
* **NEG-001**: L'incrément de `idProduct` (`0x4011 → 0x4012`) peut attribuer un
  nouveau numéro de port COM PuTTY lors du premier branchement après flash.
* **NEG-002**: Le mode « Clavier PC » repose sur le compagnon PC pour injecter
  les frappes BÉPO dans l'OS (il n'expose pas de clavier USB HID standard
  autonome sans logiciel PC).

### Alternatives Considered

#### Réutiliser USB MIDI (SysEx ou canal dédié) ou le CDC existant
* **ALT-001**: **Description**: Transporter les événements `1..84` par SysEx
  sur USB MIDI ou par commandes texte sur le port CDC PuTTY.
* **ALT-002**: **Rejection Reason**: Verrouillage mono-client sous Windows
  (bloquerait PuTTY ou Ableton), et contredit ADR-0005 / ADR-0032 qui écartent
  tout SysEx sur USB MIDI.

#### Second port USB CDC (`CDC #1`) au lieu de Raw HID
* **ALT-001**: **Description**: Ajouter une seconde interface CDC dédiée au
  compagnon PC.
* **ALT-002**: **Rejection Reason**: Crée deux ports COM indistincts dans
  Windows (risque de confusion avec PuTTY) et impose un cadrage flux/octets
  manuel, là où Raw HID offre des paquets atomiques de 64 o à 1 ms et une
  auto-détection par VID/PID/Usage Page.

#### Embarquer un clavier USB HID BÉPO complet dans le firmware Clavicore
* **ALT-001**: **Description**: Ajouter un clavier USB HID standard dans le
  RP2350 et recoder les couches/combos BÉPO de `diteMX.keymap` en C.
* **ALT-002**: **Rejection Reason**: Duplique le keymap ZMK et ses 21 combos
  bureautiques dans deux firmwares différents ; reste toutefois compatible en
  évolution ultérieure si un usage sans compagnon PC devenait nécessaire.

### Implementation Notes
* **IMP-001**: Modules C purs à créer et tester sur hôte : encodeur/décodeur
  Raw HID (`bridge_proto.[ch]`) et arbitre de positions `phys/virt`
  (`position_arbiter.[ch]`) avec tests couvrant double appui, `RELEASE_ALL`,
  déconnexion USB, `HOST_KBD`, `MAINTENANCE`, trames malformées et absence
  d'écho.
* **IMP-002**: Transport TinyUSB (`usb_bridge.[ch]`, `tusb_config.h`,
  `usb_descriptors.c`) : callbacks `tud_hid_get_report_cb` /
  `tud_hid_set_report_cb` non bloquants vers anneau RX, file TX circulaire
  non bloquante vidée dans la boucle principale, drainage RX borné par tour.
* **IMP-003**: Dans `main.c`, intégrer la détection de déconnexion USB pour
  purger `virt_held` et quitter `HOST_KBD` en plus de la purge `USB_IN`
  existante ; journaliser `[BRIDGE]` dans le respect des niveaux ADR-0025.
* **IMP-004**: Mettre à jour `docs/usage/keycodes.md` et
  `docs/usage/keycodes-software.md` pour `host_kbd` (sans assigner de position,
  invariant 6) via `doc-aval` après validation.

### References
* **REF-001**: `./adr-0032-midi-bidirectionnel-usb-din-et-routage.md`
* **REF-002**: `./adr-0012-mode-maintenance-force-inverse-duree-20s.md`
* **REF-003**: `./adr-0025-journal-diagnostic-niveaux-runtime-agregation.md`
* **REF-004**: `docs/usage/keycodes.md`, `docs/usage/keycodes-software.md`, `docs/usage/combos.md`
