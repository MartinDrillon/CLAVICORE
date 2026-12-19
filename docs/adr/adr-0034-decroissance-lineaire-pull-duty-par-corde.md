---
title: "ADR-0034: Décroissance linéaire du duty PULL par corde (pull_duty_decrease en ‰)"
status: "Accepted"
date: "2026-12-13"
authors: "Agent Maître"
tags: ["architecture", "firmware", "protocol", "hardware"]
supersedes: ""
superseded_by: ""
---

### Status
Proposed | **Accepted** | Rejected | Superseded | Deprecated

*(Amende ADR-0004 sur `SOLENOID_COMMAND`, ADR-0013 sur le format de profil v4 et la flash Moteur v4, ADR-0014 sur les contrôles structurels du profil ; étend ADR-0015 sur le réglage à chaud en console CDC.)*

### Context
Sur le clavecin, la longueur, le diamètre et la masse des cordes décroissent progressivement du grave (touche 1, `DO2`, MIDI 36) à l'aigu (touche 49, `DO6`, MIDI 84). La force d'attraction (`PULL`) nécessaire pour pincer une corde grave avec son sautereau est nettement supérieure à celle requise dans l'aigu. Avec un `pull_duty_pct` uniforme sur les 49 touches, les graves sont joués correctement mais les aigus sont activés trop violemment.

Deux contraintes d'architecture encadrent la solution :
1. **Anonymat des cartes Moteur (invariant 2)** : une carte Moteur ne connaît que son `uid_tag` et ses canaux locaux `0..11`, jamais quelle touche (`1..49`) ils jouent. Seule la carte Clavier détient la table de commissioning (`commissioning_note_target_t.key`, `1..49`, ancrée sur `DO2` par ADR-0010).
2. **Résolution PWM et absence de flottants dans le protocole** : le protocole binaire et les calculs CRC32 sont entièrement en entiers non signés, mais le PWM matériel du RP2354B à 20 kHz offre ~7 500 pas par période (~`0,013 %` par pas), largement suffisant pour une granularité au **pour mille (`‰`, soit `0,1 %`)**.

### Decision

#### 1. Nouveau champ de profil `pull_duty_decrease` (format profil v4)
On ajoute un champ `uint8_t pull_duty_decrease` dans `solenoid_profile_t` (`clavicore/shared/protocol/solenoid_profile.h`), placé immédiatement après `pull_duty_pct` :
- **Unité** : pour mille (`‰`, soit `0,1 %`) par corde vers l'aigu (indiquée en commentaire uniquement, sans suffixe d'unité dans le nom du champ).
- **Valeur initiale dans `solenoid_profile_config.h`** : `5u` (soit `0,5 %` par corde). Avec `pull_duty_pct = 70u`, la touche 1 (`DO2`, `k = 0`) reçoit `70,0 %`, la touche 2 (`k = 1`) reçoit `69,5 %`, …, et la touche 49 (`DO6`, `k = 48`) reçoit `46,0 %`.
- **Format filaire et flash Moteur** :
  - `SOLENOID_PROFILE_FORMAT_VERSION` passe de `3u` à **`4u`**.
  - `SOLENOID_PROFILE_WIRE_SIZE` passe de `54u` à **`55u`** (`pull_duty_decrease` à l'octet `[15]`, champs suivants décalés de `+1`).
  - `SOLENOID_PROFILE_FLASH_VERSION` passe de `3u` à **`4u`**. Un enregistrement flash v3 n'est plus relu par un firmware v4 (le Moteur repart sur ses valeurs de repli jusqu'à synchronisation du profil, comme lors d'ADR-0019).
  - Les trames `PROFILE_BEGIN/CHUNK/COMMIT/STATUS` (`0x420`–`0x423`) ne changent pas de structure (10 chunks de 6 octets au lieu de 9).

#### 2. Contrôle structurel — rejet en bloc, jamais d'écrêtage
En cohérence avec ADR-0013 et ADR-0014, `solenoid_profile_validate()` applique un contrôle structurel entre les champs du profil définis par l'humain (sans ajouter de limite électrique fixe) :
- Pour la touche la plus aiguë (`k = 48`, soit `COMMISSIONING_KEY_COUNT - 1`), le duty `PULL` calculé en pour mille doit rester **positif et supérieur ou égal à `hold_duty_pct`** :
  $$\text{pull\_duty\_pct} \times 10 \ge \text{hold\_duty\_pct} \times 10 + 48 \times \text{pull\_duty\_decrease}$$
- En cas de violation (duty négatif ou inférieur à `hold_duty_pct` sur la 49e corde), le profil est **rejeté en bloc** avec `SOLENOID_PROFILE_ERR_DUTY`.
- Un `_Static_assert` équivalent protège `solenoid_profile_config.h` à la compilation.

#### 3. Calcul côté Clavier et évolution de `SOLENOID_COMMAND` (`0x100`, DLC 5 → 7)
Pour préserver l'anonymat total des cartes Moteur (invariant 2), le calcul du duty `PULL` effectif est exécuté côté **Clavier** à partir de `target.key` (`1..49`, donc `k = target.key - 1` dans `0..48`) :
$$\text{pull\_duty\_permil}(k) = \text{pull\_duty\_pct} \times 10 - k \times \text{pull\_duty\_decrease}$$

La trame `SOLENOID_COMMAND` (`0x100`, `clavicore/shared/protocol/can_protocol.h`) passe de **DLC 5 à DLC 7** (sur 8 octets disponibles en CAN) :
- `[0..1]` : `uid_tag` (`uint16_t` LE) — inchangé
- `[2]` : `channel` (`uint8_t`, `0..11`) — inchangé
- `[3]` : `command` (`uint8_t`, `OFF=0`, `ON=1`, `PUSH_ON=2`) — inchangé
- `[4]` : `velocity` (`uint8_t`, `0..127`) — inchangé
- `[5..6]` : `pull_duty_permil` (`uint16_t` LE) :
  - pour `ON` : valeur dans `0..1000` (pour mille), ou sentinelle `CAN_SOLENOID_PULL_DUTY_PROFILE` (`0xFFFFu`) signifiant « utiliser `profile->pull_duty_pct * 10` » ;
  - pour `OFF` et `PUSH_ON` : `0u` (ignoré côté Moteur) ;
  - toute valeur `> 1000` et `!= 0xFFFFu` est rejetée par `can_encode_solenoid_command` / `can_decode_solenoid_command` (`CAN_PROTO_BAD_VALUE`).

Ce calcul s'applique à toutes les notes jouées en jeu normal (clavier physique, MIDI USB/DIN IN, pont Raw HID), qui convergent toutes sur `can_link_note_on`. Les phases `IMPACT`, `HOLD`, `RELEASE`, `PROBE` (auto-test IPROPI) et `MAINTENANCE` (`PUSH_ON`) restent inchangées.

#### 4. Application côté Moteur et résolution PWM en ‰
- `pwm_hal` ajoute `pwm_hal_set_duty_permil(pwm_hal_t *hal, uint32_t permil)` (`0..1000`, `level = ((wrap + 1) * permil) / 1000`).
- `solenoid_driver_t` mémorise le duty `PULL` effectif de l'activation en cours (`active_pull_duty_permil`, plafonné par `profile()->duty_max_pct * 10`), afin qu'il soit appliqué aussi bien lors d'un démarrage direct en `PULL` (`impact_duration_us == 0`) que lors de la transition `IMPACT -> PULL` dans `solenoid_driver_tick`.
- Le test manuel local sur carte Moteur passe `CAN_SOLENOID_PULL_DUTY_PROFILE` et continue d'utiliser `profile()->pull_duty_pct * 10`.

#### 5. Réglage à chaud par console CDC (PuTTY, ADR-0015)
`pull_duty_decrease` est déclaré réglable à chaud dans `profile_tuning.c` (verrou `NULL`), immédiatement accessible par `p set pull_duty_decrease <val>`, `.pull_duty_decrease = <val>u,`, `p get`, `p show`, `p diff`, `p fields`, `p send` et `p reset`. Le message d'erreur `SOLENOID_PROFILE_ERR_DUTY` explicite la contrainte de plancher `hold_duty_pct`.

### Consequences

#### Positive
* **POS-001**: Les 49 cordes reçoivent une force `PULL` dégressive adaptée à leur masse/longueur avec une finesse de `0,1 %`, sans virgule flottante.
* **POS-002**: Les cartes Moteur restent 100 % anonymes (invariant 2) : elles n'ont aucune connaissance du rang de corde ni du nombre de touches.
* **POS-003**: Évolutivité future sans reflash Moteur : toute future loi non linéaire ou table corde par corde pourra être calculée côté Clavier et transmise via le même champ `pull_duty_permil` de `SOLENOID_COMMAND`.
* **POS-004**: Réglage à chaud en PuTTY identique aux autres champs du profil, protégé par validation atomique en bloc et cohérence de `profile_tag32`.

#### Negative
* **NEG-001**: Rupture de protocole CAN (`SOLENOID_COMMAND` DLC 5 → 7, profil v3 → v4) : impose un **reflash simultané du Clavier et des 5 cartes Moteur**, suivi d'un auto-test IPROPI (ou `p send`) pour persister le profil v4 en flash Moteur. Un Moteur resté en v3 rejettera le profil (`UNSUPPORTED_VERSION`) et les commandes `SOLENOID_COMMAND` (DLC ≠ 5).
* **NEG-002**: Un profil avec `pull_duty_pct < hold_duty_pct` (même à `pull_duty_decrease = 0`) est désormais refusé par la validation structurelle.

### Alternatives Considered

#### Envoyer `key_index` (`0..48`) dans `SOLENOID_COMMAND` et calculer côté Moteur
* **ALT-001**: **Description**: Ajouter 1 octet `key_index` (DLC 6) et laisser le Moteur calculer `pull_duty_pct * 10 - key_index * pull_duty_decrease`.
* **ALT-002**: **Rejection Reason**: Couple le firmware Moteur à une formule linéaire fixe et au nombre de touches ; transmettre directement `pull_duty_permil` (DLC 7, toujours ≤ 8 octets CAN) garde le Moteur agnostique et évite de futurs reflashes si la courbe évolue.

#### Travailler en centièmes de % (`0,01 %`) ou en `float`
* **ALT-003**: **Description**: Stocker `pull_duty_decrease` en `uint16_t` (centièmes de %) ou en `float` IEEE-754.
* **ALT-004**: **Rejection Reason**: Le pour mille (`0,1 %`) suffit largement au réglage mécanique des sautereaux, tient sur un seul octet (`uint8_t`) dans le profil et évite les flottants dans le protocole et le CRC32.

#### Garder le profil en v3 (constante uniquement côté Clavier)
* **ALT-005**: **Description**: Ne pas inclure `pull_duty_decrease` dans `solenoid_profile_t` et ne modifier que `SOLENOID_COMMAND`.
* **ALT-006**: **Rejection Reason**: Le reflash des 5 cartes Moteur étant de toute façon nécessaire pour `SOLENOID_COMMAND` et le PWM en ‰, intégrer le champ dans `solenoid_profile_t` v4 conserve une source unique (`solenoid_profile_config.h`), une console PuTTY uniforme et un CRC `profile_tag32` unique.

### Implementation Notes
* **IMP-001**: Ajouter un helper pur `solenoid_profile_pull_duty_permil_for_key(const solenoid_profile_t *profile, uint8_t key)` dans `clavicore/shared/protocol/solenoid_profile.[ch]`, avec `_Static_assert` garantissant la cohérence avec `COMMISSIONING_KEY_COUNT` (`49u`).
* **IMP-002**: Dans `solenoid_driver.c`, mémoriser `active_pull_duty_permil` dans `solenoid_driver_t` lors de `solenoid_driver_note_on` afin que la transition `SOLENOID_STATE_IMPACT -> SOLENOID_STATE_PULL` dans `solenoid_driver_tick` applique bien le duty spécifique à cette note (et non `profile()->pull_duty_pct`).
* **IMP-003**: Dans `clavicore/firmware/moteur/src/solenoid_profile_defaults.h`, initialiser `.pull_duty_decrease = 0u`.
* **IMP-004**: Mettre à jour tous les tests hôtes (`test_phase3_helpers.c`, `test_console_tuning.c`, `test_solenoid_wake.c`, etc.) et ajouter des tests dédiés : encodage/décodage v4 (55 octets), rejet `SOLENOID_PROFILE_ERR_DUTY` sur négatif et sur passage sous `hold_duty_pct` à la borne exacte (`k = 48`), calcul `key = 1..49`, encodage/décodage `SOLENOID_COMMAND` DLC 7 (valeurs `0..1000`, `0xFFFF`, rejet `1001`), réglage à chaud PuTTY de `pull_duty_decrease`, et transition `IMPACT -> PULL` avec duty surchargé côté driver.

### References
* **REF-001**: `./adr-0004-auto-test-ipropi-table-assignation-solenoide-command.md`
* **REF-002**: `./adr-0010-ancrage-grave-mapping-commissioning.md`
* **REF-003**: `./adr-0013-profil-activation-solenoides-centralise-clavier.md`
* **REF-004**: `./adr-0014-limites-activation-pilotees-profil-clavier-derogation-invariant-4.md`
* **REF-005**: `./adr-0015-reglage-chaud-profil-console-cdc.md`
* **REF-006**: `./adr-0019-phase-impact-impulsion-courte-avant-pull.md`
