# Keycodes — fonctionnement logiciel

Fonctionnement interne des keycodes de la carte Clavier (RP2350) : codage,
kinds, côtés gauche/droit, ordre de résolution, états et interactions. Pour le
**comportement musical** de chaque keycode (ce que le musicien obtient), voir
[keycodes.md](keycodes.md). Pour les combos de positions, voir
[combos.md](combos.md).

Les keycodes se placent dans la base layer de `firmware/clavier/src/keymap.c`
par leur nom public, écrits directement (`[n] = alt_b`) ; les macros
`KEYCODE_STORAGE_*` du keymap et `KEYCODE_ALTERATION_*` n'existent plus
(ADR-0029, archivée). **Aucune position de keycode n'est normative**
(invariant 6 de AGENTS.md) : cette page n'en documente aucune.

Les keycodes s'écrivent en **minuscules** (`[n] = alt_b`) : la forme majuscule
(`ALT_B`) est une erreur de compilation. Les étiquettes de `keycode_name()`
(ex. « T_GlobUp », « A_b », « MAINT ») restent inchangées : ce sont des libellés
de diagnostic, pas les noms à écrire dans le keymap.

## Codage

`keycode_t` = `{ kind, value }`, empaqueté `(kind << 8) | value`
(`KEYCODE_STORAGE_PACK`, `keycode.h:190-192`). Kinds 0..23
(`keycode_kind_t`, `keycode.h:7-42` ; ADR-0032 a ajouté les kinds 16..22 et
ADR-0033 le kind 23, tous **en fin d'enum**, 0..15 inchangés) ; noms publics
(`keycode.h:117-189`) :

| Keycode | Code | Kind | Value |
|---|---|---|---|
| `none` | `0x0000` | 0 | 0 |
| `n_*` | `(1<<8)\|midi` | 1 | n° MIDI de la note (octave 0 = 12 … octave 8 = 119) ; un bémol est un alias enharmonique du dièse (ex. `n_reb0` = `n_dod0` = 13) (`keycode.h:197-357`) |
| `t_glob_up` / `t_glob_down` | `0x0200` / `0x0300` | 2 / 3 | 0 |
| `t_oct_l_up` / `t_oct_l_down` | `0x0400` / `0x0500` | 4 / 5 | 0 |
| `t_oct_r_up` / `t_oct_r_down` | `0x0600` / `0x0700` | 6 / 7 | 0 |
| `alt_b` / `alt_d` | `0x0800` / `0x0801` | 8 | 0 = bémol, 1 = dièse |
| `get_uid` | `0x0900` | 9 | 0 |
| `maint` | `0x0A00` | 10 | 0 |
| `untranspose` | `0x0B00` | 11 | 0 |
| `cle_b` / `cle_d` | `0x0C00` / `0x0C01` | 12 | 0 = mineur, 1 = majeur |
| `temp_b` / `temp_d` | `0x0D00` / `0x0D01` | 13 | 0 = bémol, 1 = dièse |
| `t_temp_st_l_up`, `t_temp_st_l_down`, `t_temp_st_r_up`, `t_temp_st_r_down` | `0x0E00`..`0x0E03` | 14 | 0..3 = `L_UP`, `L_DOWN`, `R_UP`, `R_DOWN` |
| `t_temp_oct_l_up`, `t_temp_oct_l_down`, `t_temp_oct_r_up`, `t_temp_oct_r_down` | `0x0F00`..`0x0F03` | 15 | idem |
| `onoff_solenoid` | `0x1000` | 16 | 0 — bascule à l'appui (clavier + combos → solénoïdes) |
| `onoff_usb_out` | `0x1100` | 17 | 0 — bascule à l'appui (émission USB MIDI OUT) |
| `onoff_din_out` | `0x1200` | 18 | 0 — bascule à l'appui (émission DIN MIDI OUT) |
| `onoff_usb_in_solenoid` | `0x1300` | 19 | 0 — bascule à l'appui (USB MIDI IN → solénoïdes) |
| `onoff_din_in_solenoid` | `0x1400` | 20 | 0 — bascule à l'appui (DIN MIDI IN → solénoïdes) |
| `midi_listen_1`..`midi_listen_16` | `0x1500`..`0x150F` | 21 | 0..15 = canal MIDI − 1 (canal RX écouté) |
| `midi_send_1`..`midi_send_16` | `0x1600`..`0x160F` | 22 | 0..15 = canal MIDI − 1 (canal TX émis) |
| `host_kbd` | `0x1700` | 23 | 0 — bascule le mode « Clavier PC » à l'appui (ADR-0033) |

## Côtés gauche / droit

Matrice 7×12 = **84 positions** (`matrix_scan.h:7-9`).
`keycode_position_is_left` (`keycode.c:38-44`) : **gauche** = positions 1..60
avec `(pos−1) % 12 < 6`, plus les positions 62..66 ; tout le reste est **droit**.
La transposition persistante d'octave et les `t_temp_*` s'appliquent par côté
selon cette règle ; hors 1..84, `keycode_transposition_for_position` retourne 0
(`keycode.c:183-192`).

## Ordre de résolution d'une note

Appui sur une touche portant une note (`main.c:541-646` →
`note_state_press` `main.c:633`, `note_state.c:21-49`) :

1. `cle_*` maintenu → pose l'armure sur la note pressée
   (`keycode_armure_apply`, `main.c:558-575`) ; si la touche est naturelle et
   l'armure posée, `ALT` est sauté pour cet appui (`skip_alt`) ;
2. `alt_*` maintenu → bascule la surcouche
   (`keycode_alteration_toggle`, `main.c:577-594`) ;
3. `base + keycode_alteration_for_note(...)` : surcouche `ALT` si non nulle,
    sinon armure ; « dernier changement gagne » par horodatage
    (`keycode.c:226-255`) ;
4. `temp_*` maintenu → `keycode_temp_delta` retourne un décalage constant
   (−1 pour `temp_b`, +1 pour `temp_d`) appliqué à la note déjà résolue
   (`keycode.c:218-224`, `note_state.c:35-37`) ;
5. transposition persistante du côté de la position :
   `global_semitones + octaves(côté) × 12` (`keycode.c:183-192`,
   `note_state.c:40`) ;
6. transposition momentanée du côté : `momentary_delta`
   (`keycode_momentary_delta`, `keycode.c:99-121`, `note_state.c:41`) ;
7. bornage 0..127 par **saturation** (pas de rebouclage), `note_state.c:5-13,42`.

La hauteur résolue est **mémorisée à l'appui** (`note_state.c:46`) et le Note
Off réutilise cette valeur (`note_state.c:51-63`) : une note déjà tenue n'est
jamais recalculée, même si un modificateur est pressé ou relâché entre-temps.

## États internes

- **Surcouches `ALT`** — `keycode_alteration_toggle` (`keycode.c:312-352`) :
  7 racines naturelles, pitch classes {0,2,4,5,7,9,11} (`keycode.c:10-12`) ;
  état par racine : 0 = armure, 1 = dièse, 2 = bémol. Note naturelle pressée →
  racine = sa classe ; touche noire + `alt_d` → classe−1 ; noire + `alt_b` →
  classe+1. Cible : D = état 1, B = état 2 ; **second appui sur la même racine
  → état 0** (`keycode.c:345-346`). Delta (`keycode.c:194-216`) : état 1 échange
  racine et racine+1, état 2 échange racine et racine−1 (toutes octaves confondues).
  Aucune vérification d'« existence » de la note voisine sur le clavier : le
  delta s'applique toujours, puis bornage 0..127. Un appui seul du modificateur
  n'émet rien (`keycode.c:166-170`). Une nouvelle armure remet tous les
  `alteration_state` à 0 (`keycode.c:302-306`).
- **Armure** — `keycode_armure_apply` (`keycode.c:280-310`) : table des 14
  armures `armure_table[mode][tonique][classe]` (`keycode.c:17-36`), classes
  {DO,RE,MI,FA,SOL,LA,SI}, valeurs 0/1/2 = naturel/dièse/bémol. Mineur :
  DO {si♭,mi♭,la♭}, RÉ {si♭}, MI {fa#}, FA {si♭,mi♭,la♭,ré♭}, SOL {si♭,mi♭},
  LA {}, SI {fa#,do#}. Majeur : DO {}, RÉ {fa#,do#}, MI {fa#,do#,sol#,ré#},
  FA {si♭}, SOL {fa#}, LA {fa#,do#,sol#}, SI {fa#,do#,sol#,ré#,la#}. Toute note
  naturelle pressée devient la tonique (et sonne nature) ; touche noire →
  `applied=false`, armure inchangée. Persiste jusqu'à la prochaine armure ou
  `untranspose`.
- **`temp_*`** — `keycode_temp_delta` (`keycode.c:218-224`) retourne un décalage
  constant : −1 pour `temp_b`, +1 pour `temp_d`, ajouté à la note déjà résolue
  (après armure/`ALT`) puis borné 0..127 (`note_state.c:33-42`). La table
  `temp_flat_delta` n'existe plus (ADR-0029 §5, archivée ; amendement du
  2026-11-11).
- **Transpositions persistantes** — `global_semitones`, `left_octaves`,
  `right_octaves` : compteurs `int16` non bornés (`keycode.c:141-158`) ; le
  bornage a lieu au moment de la note.
- **Modificateurs maintenus** — `keycode_modifiers_update` /
  `keycode_modifiers_active` (`keycode.c:59-97`) : `held[family][direction]` +
  horodatage `seq` actualisé à l'appui **et** au relâchement ; parmi les
  directions encore tenues d'une famille, la plus récente gagne (montée et
  descente d'un même axe et d'un même côté sont exclusives ; au relâchement de
  la gagnante, l'autre reprend si elle est tenue, sinon retour à 0).
   `TEMP_ST` = ±1, `TEMP_OCT` = ±12, **additifs**, uniquement du côté de la
   position (`keycode_momentary_delta`, `keycode.c:99-121`). En mode
   maintenance : suivis mais `momentary_delta = 0`, donc sans effet
   (`main.c:279-337`).
- **`untranspose`** — remet à zéro `keycode_state_t` (`keycode_state_init`,
  `keycode.c:123`) : `global_semitones`, `left_octaves`, `right_octaves`,
  `alteration_state`/`alteration_change`, `armure_state`/`armure_change`,
   `change_counter`. Ne touche pas aux modificateurs encore tenus (état hors
   `keycode_state_t`, `main.c:38-44`), aux notes actives, au mode maintenance,
   aux combos ni à l'état de routage MIDI (ADR-0032, dans `midi_router_t`) :
   une transposition temporaire `t_temp_*` encore maintenue continue de
   s'appliquer.
 - **`maint`** — appui uniquement (`main.c:659-665`) ; entrée refusée sans table
   de commissioning valide (`MAINTENANCE_NO_TABLE`) ou auto-test en cours
   (`BUSY`), sinon coupe notes et combos puis bascule (`main.c:230-243`).
 - **`get_uid`** — à l'appui : `can_link_request_uid()`, trame CAN
   `CAN_ID_UID_REQUEST`, résultat journalisé sur CDC (`main.c:648-657`,
   `can_link.c:2917-2935`). Pas de SysEx.
 - **`none`** — aucun effet (`keycode.h:117`, `main.c:467-473`).
 - **Combos** — point de dispatch unique pour keycode physique ou de combo ;
   une sortie note de combo est émise **littéralement** (sans armure, altération
   ni transposition) : voir [combos.md](combos.md).
 - **Keycodes MIDI (ADR-0032, kinds 16..22)** — dispatch dans `main.c` :
   `is_midi_keycode` (`main.c:394-396`) repère les kinds 16..22 ;
   `dispatch_keycode` les traite **à l'appui seul**, y compris en sortie de
   combo (position 0), et les écarte **en mode maintenance**
   (`main.c:527-539`) ; `keycode_press` les ignore (`keycode.c:176-179`,
   `default:`), donc `untranspose` ne les annule pas. `handle_midi_keycode`
   (`main.c:414-456`) applique la bascule / le canal via `midi_router_set_*`
   et journalise `[MIDI] sol=… usb_out=… din_out=… usb_in=… din_in=…
   listen=… send=…` (`main.c:398-412`) si la valeur a effectivement changé.
   - **État de routage en RAM** — `midi_router_t` (`midi_router.h:31-47`) :
     `local_solenoids`, `usb_out`, `din_out`, `usb_in`, `din_in`,
     `rx_channel` / `tx_channel` (0..15 = canal−1), plus l'arbitre par note
     `local_count[49]`, `usb_in_active[49]`, `din_in_active[49]` indexés
     `note − 36` (`MIDI_ROUTER_BASE_NOTE=36`, `MIDI_ROUTER_NOTE_COUNT=49`,
     `midi_router.h:16-17`). Défauts au boot (`midi_router_init`,
     `midi_router.c:33-50`) : solénoïdes ON, USB OUT ON, DIN OUT OFF,
     USB IN ON, DIN IN ON, RX = TX = canal 1 ; **jamais persistés**.
   - **Arbitre multi-sources** (`midi_router.c`) : callbacks `note_on` /
     `note_off` vers CAN (`main.c:84-99`), émis uniquement sur les
     transitions 0→≥1 et ≥1→0 sources actives sur la note
     (`midi_router.c:16-31, 52-94, 148-201`) ; `CC 120`/`CC 123` purge la
     source concernée (`midi_router.c:189-196`).
   - **Purges anti-notes-collées** : `midi_router_purge_source` / `_rx` /
     `_all` (`midi_router.c:96-135`) ; coupure d'une source ou changement de
     `rx_channel` purge immédiatement (`midi_router.c:203-260`) ;
     déconnexion USB → purge de USB IN (`midi.c:14-31`, `main.c:876-878`) ;
     entrée / sortie maintenance → `purge_all` (`main.c:238, 254`) ; en
     maintenance, USB/DIN IN sont drainés sans rien activer
     (`main.c:900-905`, refus dans `midi_router.c:155`).
   - **Mémorisation TX au Note On** — `note_state_set_tx` / `get_tx` /
     `clear_tx` (`note_state.c:98-134`, champs `note_state.h:20-25`,
     position 0 = sortie de combo `note_state.h:10-12`) : note, canal TX et
     sorties effectivement utilisées (`tx_sent_usb`, `tx_sent_din`)
     mémorisés au Note On (`main.c:113-131`) ; le Note Off réutilise
     exactement ces valeurs (`main.c:136-164`). `local_contribute`
     (`note_state.h:17-19`, `note_state.c:73-96`) mémorise si la position
     contribue à la source LOCAL ; invalidé en masse à la coupure
     `onoff_solenoid` (`main.c:425-429`).
   - **Boucle principale** (`main.c:854-912`) : 1. scan matrice + commandes
     solénoïdes CAN, 2. `can_link_set_note_activity` (union de toutes les
     sources) + `can_link_poll`, 3. `midi_task()` + purge déconnexion, puis
     réception USB/DIN bornée à `MIDI_RX_EVENTS_PER_LOOP` = 8 événements par
     itération (`main.c:62, 879-905`), 4. tâches secondaires dont
     `midi_din_task()`. `PIO0_IRQ_0` (CAN) reste à la priorité 0. Transports :
     USB Device composite MIDI+CDC, émission best-effort non bloquante
     (`midi.c:33-55`), réception bornée (`midi_usb_receive`,
     `midi.c:65-86`) ; DIN sur UART1, 31 250 bauds 8N1, GPIO4 TX / GPIO5 RX,
     RX ≤ 16 o et ≤ 8 événements par appel, TX anneau 256 o vidé
     ≤ 32 o/appel, message de 3 o admis ou abandonné en entier
     (`midi_din.c:9-12, 37-64, 100-118`). Parseurs purs (Running Status,
     Note On vélocité 0 → Note Off, octets Real-Time tolérés, SysEx consommé
      sans désynchronisation) : `midi_parse.[ch]`.
    - **Keycode `host_kbd` et pont Raw HID (ADR-0033, kind 23)** — dispatch
      dans `main.c` **à l'appui seul**, direct ou en sortie de combo
      (`main.c:726-736`) : bascule le mode « Clavier PC » ; l'entrée est
      refusée si USB non monté ou `MAINTENANCE` actif
      (`[BRIDGE] host_kbd=refused reason=usb|maintenance`), la maintenance
      coupe le mode (`[BRIDGE] host_kbd=OFF`) ; en mode `HOST_KBD`, tout
      autre keycode physique est ignoré côté moteur musical. `keycode_press`
      le traite comme inerte (`keycode.c:176-179`, `default:`), donc
      `untranspose` ne l'annule pas ; état **en RAM**, OFF au boot, jamais
      persisté. Transitions journalisées `[BRIDGE] host_kbd=ON|OFF`
      (`DIAG_CLASS_ALWAYS`). En mode `HOST_KBD`, les événements **physiques**
      partent en `PHYS_KEY_EVENTS` dès le scan matriciel (sans latence de
      combo).
    - **Arbitre de positions `phys || virt`** — `position_arbiter.[ch]`
      (module C pur, testé hôte) tient `phys_held[85]` et `virt_held[85]`
      sur les positions `1..84` ; l'état effectif injecté dans la file
      d'événements de `main.c` est `effective[pos] = phys_held[pos] ||
      virt_held[pos]`, avec émission uniquement sur changement réel d'état
      effectif (protection de `note_state` et `combo` contre double appui /
      relâchement prématuré). Purges anti-notes-collées de `virt_held` :
      déconnexion USB (`tud_mounted()` true→false), `VIRT_RELEASE_ALL`, entrée
      `MAINTENANCE` / `HOST_KBD` (`release_all_virt`).
    - **Pont Raw HID** — `usb_bridge.[ch]` (transport TinyUSB non bloquant :
      anneau RX 16 rapports, file TX 8 rapports vidée dans la boucle
      principale) + `bridge_proto.[ch]` (protocole binaire v1, paquets 64 o
      zéro-paddés : `byte[0]=0x01` version, `byte[1]=msg_type`, `byte[2]=len`)
      sur la 3e interface du composite USB (`usb_descriptors.c` : Usage Page
      `0xFF60` / Usage `0x61`, EP `0x04` OUT / `0x84` IN, polling 1 ms, chaîne
      « Clavicore Bridge », `idProduct` `0x4011`→`0x4012` ; `CFG_TUD_HID=1`).
      Messages OUT (PC→Clavicore) : `0x01` `VIRT_KEY_EVENTS` (paires
      `[pos,pressed]`, 1..30), `0x02` `VIRT_RELEASE_ALL`, `0x03`
      `GET_STATUS`, `0x04` `SET_HOST_KBD` ; IN (Clavicore→PC) : `0x81`
      `PHYS_KEY_EVENTS` (scan physique uniquement → pas de boucle d'écho),
      `0x82` `STATUS` (flags bit0=`host_kbd`, bit1=maintenance,
      bit2=solénoïdes locaux, bit3=USB MIDI OUT ; émis sur `GET_STATUS` et à
      chaque transition), `0x83` `PROTOCOL_ERROR` (`[type, reason]`,
      raisons 1..5 : `bad_version`, `unknown_type`, `bad_length`,
      `bad_position`, `rejected_in_mode`). Drainage RX borné à
      `BRIDGE_RX_REPORTS_PER_LOOP` = 4 rapports/tour. `VIRT_KEY_EVENTS` et
      `SET_HOST_KBD(1)` sont refusés en `MAINTENANCE`/`HOST_KBD`
      (`rejected_in_mode`). `firmware/moteur/`, `shared/protocol/` et
      `keymap.c` inchangés.

## ADR de référence

ADR d'origine, archivées le 2026-11-11 (section **Historique** de
`docs/adr/INDEX.md`) : ADR-0011 (`untranspose`), ADR-0026 (`alt_b`/`alt_d`),
ADR-0029 (armure `cle_*`, `temp_*`, noms courts), ADR-0030 (`t_temp_*` par
côté), ADR-0031 (combos). Références vivantes : ce fichier et `keycodes.md` (et
`combos.md`). ADR-0032 (MIDI bidirectionnel USB/DIN, arbitre multi-sources,
routage et canaux — Accepted 2026-11-30) porte les keycodes MIDI kinds 16..22.
ADR-0033 (pont USB Raw HID d'événements de position 1..84, arbitre phys/virt
et mode Clavier PC `host_kbd` — Accepted 2026-12-12) porte le kind 23.
ADR encore actives liées : ADR-0008 (nommage des octaves),
ADR-0006/0012 (mode MAINTENANCE), ADR-0003 (lecture des UID, historique).

## Voir aussi

- [keycodes.md](keycodes.md) — comportement musical de chaque keycode.
- [combos.md](combos.md) — combos de positions.
- [Detail_architecture.md](../specs/Detail_architecture.md) — architecture, § keycodes et altérations.
- Tests hôte : `tests/host/run_host_tests.ps1` — **2 256 vérifications, 0 échec
  (2026-12-12)**, dont `test_bridge_proto` 138, `test_position_arbiter` 62,
  `test_midi_keycodes` 149 (ADR-0033), `test_midi_parse` 432,
  `test_midi_router` 137 (ADR-0032) ; build Clavier (`clavier.uf2` 204 800 o) et
  Moteur selon `tests/build_clavier_windows.md` et
  `tests/build_moteur_windows.md` : 0 erreur / 0 warning (2026-12-12).
