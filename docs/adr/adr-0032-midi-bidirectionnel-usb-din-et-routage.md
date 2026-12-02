---
title: "ADR-0032: MIDI bidirectionnel USB et DIN (UART1), arbitre multi-sources solénoïdes et routage configurable"
status: "Accepted"
date: "2026-11-30"
authors: "Agent Maître"
tags: ["architecture", "firmware", "hardware", "usb", "midi"]
supersedes: ""
superseded_by: ""
---

### Status
**Accepted**

Aucune autre ADR n'est remplacée ni amendée ; cette décision étend le firmware
Clavier (`firmware/clavier/`) en cohérence avec ADR-0004 (commandes solénoïdes
via table de commissioning), ADR-0005/0025 (journal CDC), ADR-0008 (plage
MIDI 36–84 = DO2–DO6), ADR-0012 (mode MAINTENANCE) et ADR-0014 (profil
d'activation côté Moteur).

Aucune dérogation à un invariant d'`AGENTS.md` :

* **invariant 1 & 3** : toute note MIDI entrante passe par la table de
  commissioning côté Clavier (`can_link_note_on` / `can_link_note_off`) ; aucun
  remapping automatique.
* **invariant 2** : `firmware/moteur/` reste inchangé et anonyme ; le champ
  `velocity` des trames `SOLENOID_COMMAND` reste ignoré côté Moteur au profit
  du profil actif en mémoire.
* **invariant 4** : aucune limite électrique ni aucun bridage de polyphonie
  n'est ajouté (confirmé par l'humain le 2026-11-30).
* **invariant 5** : aucune modification de `shared/protocol/` ni d'une trame
  CAN existante.
* **invariant 6** : aucune position de keycode n'est assignée dans `keymap.c` ;
  le catalogue des keycodes de commande MIDI vit dans `docs/usage/keycodes.md`
  et `docs/usage/keycodes-software.md`.

### Context

Jusqu'ici, la carte Clavier (Pico 2 / RP2350) n'implémente que l'émission
**USB MIDI OUT** (`firmware/clavier/src/midi.c`) sur un périphérique USB
Device composite (`MIDI` + console `CDC` PuTTY). Le descripteur USB expose déjà
les endpoints MIDI IN et OUT (`usb_descriptors.c`, `CFG_TUD_MIDI_RX_BUFSIZE=64`),
mais aucun paquet entrant n'est lu. Les broches **MIDI DIN** câblées sur le
schéma (`PIN_TX_PICO_MIDI = GPIO4`, `PIN_RX_PICO_MIDI = GPIO5`, correspondant à
`UART1` matériel du RP2350) ne sont pas initialisées.

L'objectif est de pouvoir jouer en direct sur les solénoïdes du clavecin depuis
un ordinateur (Ableton, lecteur de fichiers `.mid`) **par le câble USB actuel**
sans carte audio externe et **sans perdre PuTTY**, tout en activant les prises
**MIDI DIN IN et OUT** (la prise `DIN THRU` étant câblée matériellement au
`DIN IN`), avec jeu simultané clavier physique + MIDI entrant et contrôle par
keycodes des sorties/entrées et des canaux MIDI.

Contraintes matérielles et architecturelles vérifiées :

* Le Pico 2 ne possède qu'un seul contrôleur USB matériel : pour dialoguer avec
  un PC/Ableton, le clavier reste **USB Device** (un USB Device MIDI est
  natif et bidirectionnel). Un mode USB Host sans PC n'est pas requis à ce
  stade.
* Sur le schéma `Clavier_drive_1.kicad_sch`, le récepteur `MIDI IN` utilise un
  optocoupleur `H11L1SR2VM` (sortie collecteur ouvert + pull-up 3,3 V) et
  l'émetteur `MIDI OUT` un translateur non inverseur `SN74LVC1T45DBVR` : la
  liaison sur `GPIO4`/`GPIO5` est une liaison UART MIDI standard non inversée à
  **31 250 bauds, 8N1**.
* `Core 0` seul dispose d'une marge très large (boucle ~215 µs, CAN sur `PIO0`,
  `UART1` matériel dédié) : ni `Core 1` ni les cœurs RISC-V Hazard3 ne sont
  nécessaires.

### Decision

#### 1. Architecture de transport (USB Device bidirectionnel + UART1 DIN)

* **USB MIDI** : le descripteur composite `MIDI + CDC` existant est conservé
  tel quel sur `Core 0`. `midi_task()` continue d'appeler `tud_task()` et draine
  un nombre borné de paquets USB-MIDI entrants par itération
  (`tud_midi_available()` / `tud_midi_packet_read()`).
* **MIDI DIN (`UART1`)** : initialisation de `uart1` à `31 250 bauds`, format
  `8N1`, sans contrôle de flux matériel, sur `GPIO4` (`TX`) et `GPIO5` (`RX`)
  via `hardware_uart` (`pico_enable_stdio_uart(clavier 0)` conservé).
  * **Réception DIN** : lecture non bloquante (IRQ RX `UART1` vers anneau en
    RAM ou drainage systématique du FIFO RX matériel dans la boucle principale)
    alimentant un **parseur d'octets MIDI pur C** (sans dépendance SDK,
    testable sur hôte).
  * **Émission DIN** : écriture **non bloquante** via une file circulaire TX
    en RAM vidée dans le FIFO matériel `UART1` (32 octets) sans jamais attendre
    la fin d'une transmission série (~0,96 ms par message de 3 octets) afin de
    préserver la latence du scan matriciel et du bus CAN.
* **Aucun pont logiciel entre USB et DIN** :
  * `USB IN` → solénoïdes uniquement (pas de renvoi vers `DIN OUT`) ;
  * `DIN IN` → solénoïdes uniquement (pas de renvoi vers `USB OUT` ni vers
    `DIN OUT`, la carte disposant déjà d'une prise `DIN THRU` matérielle).

#### 2. Sous-ensemble MIDI pris en charge, canaux et règles musicales

* **Messages gérés en réception (USB IN et DIN IN)** :
  * `Note On` (`0x9n`) avec vélocité `1..127` ;
  * `Note Off` (`0x8n`) ainsi que `Note On` avec vélocité `0` (équivalent
    standard de `Note Off`) ;
  * `Control Change` (`0xBn`) `120` (*All Sound Off*) et `123` (*All Notes Off*)
    sur le canal écouté : relâchent immédiatement toutes les notes tenues par la
    source concernée ;
  * en DIN IN : prise en charge du **Running Status**, tolérance aux octets
    *System Real-Time* (`0xF8..0xFF`) sans perturber un message en cours ni le
    Running Status, et rejet propre des *SysEx* (`0xF0..0xF7`) et autres
    messages non gérés sans désynchronisation.
* **Canaux MIDI (pas de mode Omni)** :
  * un canal de réception **RX** commun à `USB IN` et `DIN IN`, défaut **canal
    1** (`0` en encodage MIDI `0..15`), sélectionnable de **1 à 16** ;
  * un canal d'émission **TX** commun à `USB OUT` et `DIN OUT`, défaut **canal
    1**, sélectionnable de **1 à 16**.
* **Notes brutes, tessiture et vélocité** :
  * les notes reçues en `USB IN` et `DIN IN` ne passent **ni** par les
    transpositions, **ni** par l'armure, **ni** par les altérations du clavier ;
  * toute note hors tessiture du clavecin (hors **MIDI 36..84**, DO2–DO6) est
    ignorée ;
  * la commande CAN `SOLENOID_COMMAND` conserve la vélocité fixe actuelle
    (`MIDI_NOTE_VELOCITY = 100`), les cartes Moteur appliquant leur profil
    d'activation actif en mémoire.

#### 3. Arbitre multi-sources des solénoïdes (jeu simultané)

Un module pur C (testable sur hôte) arbitre les 49 notes du clavecin
(`MIDI 36..84`) entre les trois sources :

* **Source locale** (`LOCAL` : clavier physique + sorties note de combos) :
  compteur de touches/combos tenant cette note ;
* **Source `USB IN`** : état tenu (booléen) ;
* **Source `DIN IN`** : état tenu (booléen).

Règles d'émission CAN :

* transition `0 → ≥ 1` source active sur une note : envoi de
  `can_link_note_on(note, MIDI_NOTE_VELOCITY)` ;
* ajout d'une seconde source sur une note déjà active : maintien silencieux
  (pas de second `ON`) ;
* relâchement d'une source alors qu'au moins une autre source tient encore la
  note : maintien (pas de `OFF`) ;
* transition `≥ 1 → 0` (dernière source relâchée) : envoi de
  `can_link_note_off(note)`.

`can_link_set_note_activity()` prend désormais en compte toute note tenue par
`LOCAL`, `USB IN` ou `DIN IN`, et `last_note_event_ms` est mis à jour sur tout
événement `Note On`/`Note Off` effectif issu du MIDI entrant.

#### 4. Routage configurable (en RAM) et protection anti-notes-collées

L'état de routage vit en RAM et repart aux valeurs par défaut à chaque boot :

| Chemin / paramètre | Portée | Défaut au boot |
|---|---|---|
| `local_solenoids` | Clavier physique + combos → Solénoïdes CAN | **ON** |
| `usb_out` | Clavier physique + combos → USB MIDI OUT | **ON** |
| `din_out` | Clavier physique + combos → DIN MIDI OUT | **OFF** |
| `usb_in` | USB MIDI IN → Solénoïdes CAN | **ON** |
| `din_in` | DIN MIDI IN → Solénoïdes CAN | **ON** |
| `rx_channel` | Canal filtré en réception (`1..16`) | **1** |
| `tx_channel` | Canal utilisé en émission (`1..16`) | **1** |

Les bascules ON/OFF et sélections de canal `1..16` sont exposées via des
keycodes (un keycode toggle par chemin, un keycode par canal RX `1..16` et par
canal TX `1..16`), spécifiés dans `docs/usage/keycodes.md` et
`docs/usage/keycodes-software.md` sans assigner de position dans `keymap.c`.

Transitions garantissant l'absence de note collée :

* **Passage `local_solenoids` ON → OFF** : relâchement immédiat de toutes les
  notes tenues par la source `LOCAL` dans l'arbitre solénoïde (les sources
  `USB IN`/`DIN IN` continuent à piloter les solénoïdes).
* **Passage `usb_in` ou `din_in` ON → OFF** : relâchement immédiat de toutes
  les notes tenues par la source coupée dans l'arbitre solénoïde.
* **Changement de `rx_channel`** : relâchement immédiat de toutes les notes
  tenues par `USB IN` et `DIN IN` avant application du nouveau canal.
* **Déconnexion USB (`tud_mounted()` passant à `false`)** : relâchement
  immédiat de toutes les notes tenues par `USB IN`.
* **Mode MAINTENANCE** : à l'entrée en maintenance, relâchement de toutes les
  sources (`LOCAL`, `USB IN`, `DIN IN`). Tant que `maintenance_mode` est actif,
  les messages `USB IN` et `DIN IN` (ainsi que les keycodes de routage/canal
  MIDI) sont ignorés.
* **Notes émises en TX pendant un changement de `tx_channel`, `usb_out` ou
  `din_out`** : chaque note locale active mémorise le canal et les sorties
  (`usb_out`, `din_out`) sur lesquels son `Note On` a été émis ; au relâchement
  de la touche (ou silence maintenance), son `Note Off` est envoyé exactement sur
  ce canal et ces sorties.

#### 5. Priorité stricte au pilotage des solénoïdes

Le pilotage des solénoïdes (bus CAN + scan clavier) conserve la priorité
absolue devant les sorties MIDI et le diagnostic :

* **Priorités matérielles d'interruption** : `PIO0_IRQ_0` (CAN2040) reste à la
  priorité maximale (`0`). `USBCTRL_IRQ` (TinyUSB) et l'éventuelle `UART1_IRQ`
  (MIDI DIN) restent à une priorité strictement inférieure (défaut Pico SDK) ;
  aucune interruption MIDI/USB ne peut préempter le bus CAN. Si `UART1_IRQ`
  est utilisée en réception, elle se limite à recopier le FIFO matériel vers un
  anneau en RAM.
* **Priorité par événement de note** : sur appui ou relâchement d'une touche
  (ou combo), la commande solénoïde CAN est émise **en premier** ; les sorties
  `USB MIDI OUT` et `DIN MIDI OUT` ne sont servies qu'**ensuite**, en mode
  **strictement non bloquant** (un tampon TX USB ou DIN plein abandonne le
  paquet MIDI sortant sans jamais bloquer ni retarder le CAN ou la matrice).
* **Ordonnancement de la boucle principale** :
  1. scan matriciel et événements clavier → commandes solénoïdes CAN ;
  2. service CAN (`can_link_poll()`) ;
  3. réception MIDI IN (USB + DIN) → commandes solénoïdes CAN, **bornée par
     itération** (pour qu'un flot MIDI massif ou un SysEx ne puisse jamais
     retarder le scan clavier ni le CAN) ;
  4. tâches secondaires non temps réel : console CDC, journal CDC
     (`usb_log_task()`), vidage non bloquant du tampon TX DIN.
* **Isolation des défauts** : un câble USB débranché, un hôte PC muet ou une
  sortie DIN saturée n'affecte jamais la latence ni la fiabilité du pilotage
  des solénoïdes.

#### 6. Journalisation CDC (PuTTY)

* Chaque bascule de routage ou changement de canal émet une ligne d'état
  explicite sur le journal CDC (`DIAG_CLASS_ALWAYS` ou niveau normal selon
  ADR-0025) pour rendre l'état courant vérifiable dans PuTTY.
* Lorsque `usb_out` est désactivé volontairement, l'absence de montage USB
  n'émet pas d'avertissement `usb_midi=unavailable`.

### Consequences

#### Positive
* **POS-001**: Jeu direct depuis Ableton ou un lecteur `.mid` sur PC par le
  câble USB existant, simultanément avec le clavier physique et la console
  PuTTY, sans carte audio ni modification matérielle.
* **POS-002**: Activation complète de la connectique MIDI DIN IN/OUT sur
  `UART1` (`GPIO4`/`GPIO5`), utilisable en autonomie sans PC.
* **POS-003**: Arbitre multi-sources et parseur MIDI DIN isolés en modules C
  purs, entièrement testables sur hôte (niveau N1) avant banc matériel.
* **POS-004**: Aucune modification de `shared/protocol/` ni reflash requis sur
  les cartes Moteur.

#### Negative
* **NEG-001**: Pas de mode USB Host (impossible de brancher un contrôleur USB
  ou une clé USB directement sur le Pico 2 sans PC) sur le port USB unique.
* **NEG-002**: L'état de routage et les canaux RX/TX ne sont pas persistés en
  flash : ils reviennent aux défauts à chaque redémarrage (cohérent avec le
  reste de l'état musical du clavier).
* **NEG-003**: La polarité effective du circuit DIN IN/OUT sur le PCB doit être
  confirmée sur carte réelle (test banc N2) lors du premier essai DIN.

### Alternatives Considered

#### Mode USB Host ou double rôle Device + Host (PIO-USB / Core 1 / RISC-V)
* **ALT-001**: **Description**: Utiliser le contrôleur USB en mode Host, ou
  ajouter un second port USB Host logiciel (`Pico-PIO-USB`) sur `Core 1` (ARM
  ou RISC-V).
* **ALT-002**: **Rejection Reason**: Inutile pour dialoguer avec Ableton/PC
  (qui est déjà USB Host). Le mode Host sur le port unique ferait perdre la
  connexion PC et PuTTY ; `PIO-USB` exigerait du câblage matériel additionnel
  et deux GPIO contigus non disponibles sur le pinmap actuel (`GPIO10` et
  `GPIO26` ne sont pas adjacents).

#### Mode Omni en réception et routage fixe
* **ALT-003**: **Description**: Écouter les 16 canaux en permanence et figer
  les sorties USB/DIN/Solénoïdes.
* **ALT-004**: **Rejection Reason**: Rejeté par l'humain : le filtrage par
  canal unique (1 par défaut, 1–16 par keycode) et la commande individuelle des
  chemins par keycodes toggle évitent les déclenchements parasites en setup
  multipiste et autorisent le jeu silencieux en contrôleur maître.

### Implementation Notes
* **IMP-001**: Séparer nettement la logique pure (sans Pico SDK ni TinyUSB)
  des pilotes matériels :
  * parseur MIDI flux d'octets (DIN) + décodeur paquets USB-MIDI 4 octets ;
  * routeur / arbitre multi-sources des solénoïdes + état canaux/toggles.
  Ces modules purs doivent être couverts par des tests unitaires hôte dans
  `tests/host/`.
* **IMP-002**: Côté `UART1`, utiliser les constantes générées
  `PIN_TX_PICO_MIDI` (GPIO4) et `PIN_RX_PICO_MIDI` (GPIO5) de
  `hal/pinmap.generated.h` et ajouter `hardware_uart` à
  `firmware/clavier/CMakeLists.txt`. Attention aux interruptions : ne pas
  perturber `PIO0_IRQ_0` (CAN2040, priorité 0) ; garder l'IRQ `UART1` (si
  utilisée) à priorité inférieure (défaut Pico SDK) et rapide (copie FIFO →
  anneau uniquement).
* **IMP-003**: Vérifier les cas limites dans les tests hôte : Running Status
  interrompu par Real-Time (`0xF8`), SysEx long, `Note On` vel 0, superposition
  clavier + USB IN + DIN IN sur la même note (et deux touches locales mappées
  sur la même note via transposition), `CC 120`/`123`, déconnexion USB,
  changement de canal RX/TX en cours de note, bascule `local_solenoids` en
  cours de note, entrée/sortie de mode MAINTENANCE.
* **IMP-004**: Pour les keycodes (hors portée normative de l'ADR), ajouter les
  nouveaux `keycode_kind_t` **en fin d'enum** dans `keycode.h` afin de ne
  décaler aucune valeur empaquetée existante, et documenter tous les nouveaux
  noms dans `docs/usage/keycodes.md` et `docs/usage/keycodes-software.md` sans
  modifier les affectations utilisateur dans `keymap.c`.

### References
* **REF-001**: `./adr-0004-auto-test-ipropi-table-assignation-solenoide-command.md`
* **REF-002**: `./adr-0008-convention-nommage-octaves-notation-scientifique.md`
* **REF-003**: `./adr-0012-mode-maintenance-force-inverse-duree-20s.md`
* **REF-004**: `./adr-0014-limites-activation-pilotees-profil-clavier-derogation-invariant-4.md`
* **REF-005**: `./adr-0025-journal-diagnostic-niveaux-runtime-agregation.md`
* **REF-006**: `../../docs/usage/keycodes.md`, `../../docs/usage/keycodes-software.md`
* **REF-007**: `../../firmware/clavier/src/hal/pinmap.generated.h`
