# Profil d'activation des solénoïdes — module

Document de référence pour le **Codeur** et le **Validateur**, issu des
[ADR-0013](../adr/adr-0013-profil-activation-solenoides-centralise-clavier.md)
et [ADR-0014](../adr/adr-0014-limites-activation-pilotees-profil-clavier-derogation-invariant-4.md)
(statut `Accepted`, 2026-10-21), de
[ADR-0019](../adr/adr-0019-phase-impact-impulsion-courte-avant-pull.md)
(`Accepted`, 2026-10-22), qui ajoute la phase **IMPACT**, d'[ADR-0023](../adr/adr-0023-synchronisation-profil-reprise-verification-etat.md)
(`Accepted`, 2026-10-24), qui rend la synchronisation robuste aux pertes
transitoires, et d'[ADR-0024](../adr/adr-0024-reveil-solenoides-permanent-diagnostic-refus.md)
(`Accepted`, 2026-10-24), qui rend le réveil initial définitif. L'amendement
ADR-0014 du 2026-10-25 supprime les maxima de durée `*_max_us` : format **v3**.

> **Statut de ce document (2026-10-25).** Format **v3** (54 octets) : la durée
> de chaque phase est seule autorité, sans plafond de durée. Les synchronisations
> d'ADR-0023 et le verrou de réveil d'ADR-0024 sont **implémentés** et
> **validés par compilation et tests hôte** ; les **validations matérielles**
> restent à faire. Voir
> [`historique/validation-adr-0023-25-2026-10-24.md`](./historique/validation-adr-0023-25-2026-10-24.md).

Il décrit : le fichier unique de réglage, le format du profil, son cycle de vie,
son transfert, sa persistance et les règles de contrôle. Les trames CAN
correspondantes sont dans [`CAN.md`](./CAN.md) ; les listes de fichiers à revoir
sont dans [`historique/impact-adr-0013.md`](./historique/impact-adr-0013.md),
[`historique/impact-adr-0019.md`](./historique/impact-adr-0019.md),
[`historique/impact-adr-0023.md`](./historique/impact-adr-0023.md) et
[`historique/impact-adr-0024.md`](./historique/impact-adr-0024.md).

## 1. Propriété et fichier unique

| Élément | Emplacement | Nature |
|---|---|---|
| **Réglage** | `firmware/clavier/src/solenoid_profile_config.h` | `static const solenoid_profile_t k_solenoid_profile` — **seul fichier à modifier** |
| Format partagé | `shared/protocol/solenoid_profile.[ch]` | structure, sérialisation, CRC32, contrôles structurels |
| Trames | `shared/protocol/can_protocol.[ch]` | `0x420`–`0x423` |
| Repli Moteur | `firmware/moteur/src/solenoid_profile_defaults.h` | valeurs compilées, jamais un point de réglage |
| Persistance Moteur | `firmware/moteur/src/solenoid_profile_store.[ch]` | deux secteurs flash A/B |
| Constantes de mesure | `firmware/moteur/src/solenoid_ohm_constants.h` | `A_IPROPI`, `R_IPROPI`, `VM`, `VREF`, `R_DS(on)` — hors profil |

Le profil est **global** : une valeur pour les 49 solénoïdes des 5 cartes. Les
profils par canal ne sont pas retenus (extension possible par une
`format_version` ultérieure).

**Aucune valeur limite n'est figée dans le firmware Moteur** (ADR-0014,
dérogation à l'invariant 4). Les valeurs initiales sont celles validées au banc,
mais ce ne sont plus des bornes.

### 1.b Segmentation du jeu normal (ADR-0019)

Un Note On accepté enchaîne, dans le driver Moteur :

```
IDLE --(note on)--> IMPACT (impact_duration_us, impact_duty_pct)
                      --(fin du timer)--> PULL (pull_duration_us, pull_duty_pct)
                      --> HOLD (jusqu'au note off, coupure hold_max_ms)
                      --> RELEASE (polarité inversée, release_duration_us)
```

- IMPACT est une impulsion très courte à pleine puissance, destinée à amorcer la
  montée de courant ; elle est suivie du PULL à duty réduit.
- `pull_duration_us` conserve sa sémantique : durée du **seul** segment PULL, dont
  le timer redémarre à la fin d'IMPACT. La durée totale à courant élevé est
  `impact_duration_us + pull_duration_us`, sans plafond.
- `impact_duration_us == 0` désactive la phase (Note On → PULL directement).
- Un Note Off pendant IMPACT va directement en RELEASE (pas de passage par PULL).
- MAINTENANCE (ADR-0012) et PROBE (ADR-0009) ne passent **pas** par IMPACT.

### 1.c Réveil initial `wake_delay_us` (ADR-0024)

> **ADR-0024 implémentée et validée hôte 2026-10-24 ; validation matérielle en attente.**

`wake_delay_us` est un délai **one-shot** après la levée de nSLEEP, pas une
fenêtre de validité périodique. Une fois l'échéance franchie, le pilote mémorise
le réveil (`g_wake_latched`) et reste prêt tant que nSLEEP est haut. Le verrou est
effacé uniquement par `solenoid_global_wake()`, `solenoid_global_sleep()` ou
l'initialisation. `solenoid_driver_tick()` évalue ce verrou avant tout retour
anticipé, y compris l'état FAULT.

Aucun réveil périodique, reset automatique ou rejeu de note n'est associé à ce
délai. Les valeurs de phases/duty/maxima ne changent pas ; détail :
[`historique/impact-adr-0024.md`](./historique/impact-adr-0024.md).

## 2. Payload canonique v3 (54 octets, little-endian)

Sérialisation champ par champ, sans `memcpy` de structure. Offsets du payload
tel qu'il circule dans les `PROFILE_CHUNK` et tel qu'il est stocké en flash.
24 champs ; `format_version` est en tête.

| Off. | Champ | Type | Unité | Valeur initiale |
|---|---|---|---|---|
| 0 | `format_version` | u8 | — | 3 |
| 1 | `pwm_freq_hz` | u32 | Hz | 20 000 |
| 5 | `impact_duration_us` | u32 | µs | 800 |
| 9 | `impact_duty_pct` | u8 | % | 100 |
| 10 | `pull_duration_us` | u32 | µs | 15 000 |
| 14 | `pull_duty_pct` | u8 | % | 50 |
| 15 | `hold_duty_pct` | u8 | % | 25 |
| 16 | `hold_duty_max_pct` | u8 | % | 25 |
| 17 | `hold_max_ms` | u32 | ms | 20 000 |
| 21 | `release_duration_us` | u32 | µs | 5 000 |
| 25 | `release_duty_pct` | u8 | % | 50 |
| 26 | `probe_duration_us` | u32 | µs | 5 000 |
| 30 | `probe_duty_pct` | u8 | % | 20 |
| 31 | `probe_duty_max_pct` | u8 | % | 20 |
| 32 | `maint_duty_pct` | u8 | % | 50 |
| 33 | `maint_duty_max_pct` | u8 | % | 100 |
| 34 | `maint_max_ms` | u32 | ms | 20 000 |
| 38 | `maint_min_rest_ms` | u32 | ms | 2 000 |
| 42 | `min_rest_ms` | u32 | ms | 10 |
| 46 | `dir_safety_delay_us` | u16 | µs | 200 |
| 48 | `wake_delay_us` | u16 | µs | 2 000 |
| 50 | `dir_level_pull` | u8 | 0/1 | 0 |
| 51 | `dir_level_release` | u8 | 0/1 | 1 |
| 52 | `dir_level_maint` | u8 | 0/1 | 1 (`= dir_level_release`) |
| 53 | `duty_max_pct` | u8 | % | 100 |

Les durées de phase (`impact_`, `pull_`, `release_`, `probe_duration_us`) n'ont
pas de maximum associé : la valeur du profil est appliquée telle quelle.

Identité du profil : `profile_tag32` = CRC32 du payload (54 octets), polynôme
`0xEDB88320`, init `0xFFFFFFFF`, xorout `0xFFFFFFFF`.

> **Valeurs initiales** : ce tableau donne les valeurs du **fichier Clavier**
> (opérationnel). Les valeurs de **repli Moteur**
> (`solenoid_profile_defaults.h`) leur sont alignées à une exception près,
> `impact_duration_us` (repli = **0**, phase désactivée jusqu'à la première
> synchronisation) ; la divergence préexistante `pull_duty_pct`
> (fichier = 50, ADR-0013/ADR-0014 et repli = 100) est signalée au §10.

## 3. Contrôles structurels (jamais de sécurité)

`solenoid_profile_validate()` applique **uniquement** ces règles. Un échec
rejette le profil **en bloc** ; l'ancien profil reste actif ; jamais d'écrêtage.

| Règle | Code d'erreur |
|---|---|
| duties `0..100 %` ; `hold_duty_pct <= hold_duty_max_pct` ; `maint_duty_pct <= maint_duty_max_pct` ; `probe_duty_pct <= probe_duty_max_pct` ; `duty_max_pct >=` chaque duty de phase (y compris `impact_duty_pct`) | `SOLENOID_PROFILE_ERR_DUTY` |
| `dir_level_pull != dir_level_release` ; niveaux ∈ {0,1} | `SOLENOID_PROFILE_ERR_DIR` |
| `pwm_freq_hz ∈ [1, 100 000]` | `SOLENOID_PROFILE_ERR_PWM` |
| durées en ms `<= 4 000 000` (conversion µs `u32`) | `SOLENOID_PROFILE_ERR_DURATION` |
| version connue et longueur exacte (54) | `SOLENOID_PROFILE_ERR_VERSION` / `ERR_LENGTH` |

`SOLENOID_PROFILE_ERR_CONSISTENCY` (code 5) n'est plus émis : il ne subsiste
dans l'énumération que pour compatibilité de numérotation. Aucune durée de phase
n'est comparée à un maximum.

**Invariant d'amorçage.** Un profil doit satisfaire `solenoid_profile_validate()`
**avant tout envoi**. Un profil invalide fait refuser `begin_profile_sync()` côté
Clavier : `PROFILE_SYNC_FAILED`, aucun `0x401`, donc pas d'auto-test, donc table
de commissioning jamais écrite (`table=invalid reason=BAD_MAGIC` à chaque boot).

**Garde-fou de compilation (Clavier).** `firmware/clavier/src/solenoid_profile_config.h`
contient des `_Static_assert` (C11) : `hold_duty_pct <= hold_duty_max_pct`,
`probe_duty_pct <= probe_duty_max_pct`, `maint_duty_pct <= maint_duty_max_pct`.
Une valeur incohérente fait échouer la compilation ; ce garde-fou ne remplace
pas `solenoid_profile_validate()`, qui reste le contrôle exécuté à l'envoi.

`impact_duration_us == 0` est **valide** : il désactive la phase. Il n'y a pas de
plafond de duty de phase propre à IMPACT (le plafond global `duty_max_pct`
s'applique, comme pour PULL et RELEASE).

Deux contrôles **fonctionnels de mesure** restent côté Moteur, car ils dépendent
de la fenêtre d'échantillonnage ADC (`firmware/moteur/src/ipropi_selftest.h`) :

1. la fenêtre d'échantillonnage couvre au moins une période PWM
   (l'espacement des échantillons est recalculé à partir de `pwm_freq_hz`) ;
2. `probe_duration_us > fenêtre ADC + marge` (558 µs avec les constantes
   actuelles : 8 échantillons espacés de 8 µs + 2 µs, marge 500 µs).

Un profil qui échoue l'un de ces deux contrôles est refusé avec
`CAN_PROFILE_RESULT_INVALID_FIELD`, comme les contrôles structurels.

## 4. Cycle de vie

```
[1] Clavier : compilation du firmware
    firmware/clavier/src/solenoid_profile_config.h -> k_solenoid_profile
        |
        | flash Clavier (BOOTSEL, clavier.uf2)
        v
[2] Clavier au boot
    - envoie UID_REQUEST (0x400)
    - chaque Moteur répond A (0x410) + B (0x411) + PROFILE_STATUS (0x423, transfer_id=0)
    - le Clavier compare profile_tag32 et source de chaque carte au CRC32 local :
        * identique + source NVM        -> rien
        * différent                     -> [STATUS] PROFILE_DIVERGENT
        * source DEFAULTS               -> [STATUS] PROFILE_FALLBACK_IN_USE
      AUCUNE poussée automatique : le profil ne part qu'à un auto-test demandé.
        |
        | (jeu normal : les cartes utilisent leur profil NVM, ou les défauts)
        v
[3] Auto-test IPROPI demandé (bouton Moteur 3 s -> 0x402, ou commande locale)
    start_selftest_request() :
      a. ré-établit la présence par UID_REQUEST (0x400, mode présence, timeout
         du scan de boot ~500 ms) ; l'ensemble attendu = cartes qui répondent
         MAINTENANT. Cartes de uid_position.h absentes -> [STATUS] BOARD_MISSING,
         sans bloquer les présentes. Aucune réponse (bus muet) -> aucun
         transfert, [PROFILE] bus muet…, PROFILE_SYNC_FAILED, jamais sync ok.
         Le transfert ne démarre qu'après la fin de ce scan.
      b. encode(k_solenoid_profile) -> 54 octets + CRC32 ; tag attendu figé
      c. jusqu'à 3 tentatives COMPLETES (ADR-0023), timeout 1000 ms avant
         auto-test / 2000 ms en réglage :
           - nouveau transfer_id (1..255), même payload et même CRC32
           - diffuse PROFILE_BEGIN (0x420), 9 x PROFILE_CHUNK (0x421),
             PROFILE_COMMIT (0x422)
           - attend PROFILE_STATUS des cartes attendues
           - toutes confirmées          -> succès, tente 0x401
           - refus réessayable / timeout -> tentative suivante si reste < 3
           - refus terminal / divergence -> échec immédiat
      d. après 3 tentatives non concluantes, UNE requête UID existante vérifie
         l'état réel (fenêtre 500 ms). Une réponse transfer_id=0, result=OK,
         source=NVM au tag attendu réconcilie la carte (PROFILE_VERIFIED_NVM)
      e. verdict final :
         - toutes confirmées (direct ou NVM) -> émet 0x401
         - manquante / erreur / divergence   -> [STATUS] PROFILE_SYNC_FAILED,
                                                 aucun 0x401
        |
        v
[4] Moteur, réception du profil
    BEGIN  -> staging réinitialisé (RAM)
    CHUNK  -> remplissage, seq strictement croissant
    COMMIT -> longueur + CRC + version + contrôles structurels + contrôles de mesure
              - refus  -> PROFILE_STATUS(result=erreur), ancien profil conservé
              - accepté:
                  * tag identique au profil durable (source NVM) -> pas d'écriture flash
                  * sinon (y compris source DEFAULTS à tag égal) -> écriture flash
                    (slot au seq le plus faible, seq+1), relecture + vérification,
                    PUIS application en RAM
                  * PROFILE_STATUS(result=OK, source=NVM, profile_tag32)
        |
        v
[5] Moteur : 0x401 -> sonde PROBE par canal, trames 0x412/0x600/0x601 (inchangé)
```

### 4.b Reprises et réconciliation d'état (ADR-0023)

Une commande explicite (`p send`, `p reset`, auto-test) forme une **opération**
pouvant comporter trois tentatives complètes. Depuis la correction du
2026-10-31 (ADR-0016), **avant toute tentative** :

* le Clavier ré-établit la présence par la requête UID existante
  (`UID_REQUEST_MODE_PRESENCE`, timeout du scan de boot, ~500 ms) ; l'ensemble
  attendu est exactement les cartes qui répondent à cet instant, jamais un cumul
  depuis le scan de boot ;
* les cartes de `uid_position.h` absentes sont signalées `BOARD_MISSING` et ne
  bloquent pas le test des cartes présentes ; un bus muet (`expected == 0`)
  n'émet aucun transfert, affiche `[PROFILE] bus muet…` et échoue avec
  `PROFILE_SYNC_FAILED`, jamais `sync ok` ;
* le verdict est **par UID** (`profile_sync_all_confirmed(expected[],
  confirmed[])`) : chaque attendu doit être confirmé par son propre UID, direct
  ou réconcilié ; un acquittement d'une autre carte ne compense pas un attendu
  manquant ;
* un ACK dont le `uid_tag` nomme une carte absente du scan la réintègre à
  l'ensemble attendu et la confirme ; un tag hors table reste
  `PROFILE_ACK_UNATTRIBUTED` ;
* `[CARD] … MISSING` restitue l'UID de la position stockée (`.position`), jamais
  un index de tableau ; la réécriture de table suit la même règle ;
* la latence ajoutée est d'environ **500 ms par synchronisation**.

Les règles qui doivent rester vraies à chaque tentative :

* le payload et le CRC32 sont identiques ; seul `transfer_id` change ;
* les cartes déjà confirmées ne sont ni oubliées ni réinitialisées, et une carte
  ayant déjà le tag en NVM ne réécrit pas la flash ;
* un acquittement direct exige une carte attendue, `result = OK`, le tag attendu
  et un `transfer_id` appartenant à l'opération ; un acquittement d'une tentative
  antérieure est accepté s'il arrive avant la confirmation de cette carte ;
* un refus ne porte pas le tag de la tentative et n'est **jamais** comparé au tag
  attendu. `NO_TRANSFER`, `BAD_SEQUENCE` et `BAD_CRC` sont réessayables ;
  `BUSY`, `INVALID_FIELD`, `FLASH_ERROR` et `UNSUPPORTED_VERSION` sont terminaux ;
* une carte confirmée n'est jamais rétrogradée par un refus ultérieur ; une
  réponse OK portant un autre tag est une divergence terminale ;
* après les trois tentatives, une sonde UID unique peut confirmer une carte si
  elle annonce `result = OK`, `source = NVM` et le tag attendu. Cette
  réconciliation (`PROFILE_VERIFIED_NVM`) est distincte d'un acquittement ;
* le profil actif du Clavier n'est promu qu'après confirmation ou réconciliation
  de toutes les cartes attendues ; sinon `PROFILE_SYNC_FAILED` et aucun `0x401`.

Le détail de la machine d'état, des compteurs et des logs est dans
[`historique/impact-adr-0023.md`](./historique/impact-adr-0023.md). Les délais existants (1 000 ms
avant auto-test, 2 000 ms en réglage) et la fenêtre de sonde de 500 ms sont
conservés ; le scan de présence ajouté au début de chaque synchronisation coûte
lui aussi ~500 ms.

**Transition vers v3 (amendement ADR-0014, 2026-10-25).** Un Moteur reflashé en
v3 ne relit pas les enregistrements flash v1 ni v2 (version, longueur) : au premier
boot, il joue avec les **valeurs de repli** (`source = DEFAULTS`) et le Clavier
le signale `PROFILE_FALLBACK_IN_USE`. Le premier transfert explicite (auto-test
ou `p send`) écrit un enregistrement v3. Un Moteur resté en v2 répond
`UNSUPPORTED_VERSION` (7) au COMMIT, et le Clavier journalise « version de profil
non supportee … (profil v3 requis) ».
Le Clavier décode uniquement le v3 : un payload v2 (66 octets, `data[0] = 2`)
est refusé au décodage. Le journal CDC affiche `fmt=` sur la ligne de profil
actif (Moteur `[moteur] profil actif fmt=…`, Clavier `[PROFILE] actif fmt=…`) et
sur `[PROFILE] sync ok … fmt=…` : `fmt=3` attendu partout.

## 5. Persistance flash (Moteur)

* **Deux secteurs de 4 Kio** en fin de flash :
  `slot A = PICO_FLASH_SIZE_BYTES - 2 * 4096`,
  `slot B = PICO_FLASH_SIZE_BYTES - 4096`.
* En-tête de 32 octets :

  | Off. | Champ | Type | Remarque |
  |---|---|---|---|
  | 0..3 | `magic` | u32 | `'CVPF'` (`0x46505643`) |
   | 4..5 | `format_version` | u16 | 3 (ADR-0014 amendée ; 2 avant, 1 avant) |
   | 6..7 | `header_size` | u16 | 32 |
   | 8..9 | `payload_len` | u16 | 54 |
  | 10..11 | `reserved` | u16 | 0 |
  | 12..15 | `seq` | u32 | monotone croissant |
  | 16..19 | `crc32` | u32 | CRC32 du payload seul |
  | 20..31 | `reserved` | — | 0 |

* Le payload (54 octets) suit l'en-tête. Au boot, le Moteur lit les deux slots,
  ignore ceux dont le magic, la version (`SOLENOID_PROFILE_FLASH_VERSION` = 3), la
  longueur ou le CRC sont invalides, et applique le `seq` le plus élevé. Aucun
  slot valide -> valeurs de repli (`source = DEFAULTS`).
* Écriture : toujours **hors IRQ**, depuis la boucle principale, tous canaux
  IDLE. Effacer le slot au `seq` le plus faible, programmer `seq + 1`, relire et
  vérifier, puis appliquer en RAM. Le slot au `seq` le plus élevé reste intact
  pendant l'opération (coupure d'alimentation sans perte).
* Contrôle de link `__flash_binary_end <= slot A` : **exigé par ADR-0013
  (IMP-006), non implémenté** à ce jour. Sans risque mesuré (fin de binaire
  ≈ 33,6 Ko vs slot A ≈ 1,99 Mo) mais à ajouter.
* `hardware_flash` et `pico_flash` sont liés au CMake Moteur.
* Un UF2/flash SWD normal ne touche pas les secteurs réservés ; seul un
  effacement complet (`flash erase_sector ... last`) les efface, ce qui ramène
  aux valeurs de repli.

## 6. Divergence et invariant 1

Le Clavier est la référence : son `profile_tag32` est calculé au boot depuis
`k_solenoid_profile`. Une carte qui annonce un autre tag, ou `source = DEFAULTS`,
est signalée en CDC (`[STATUS] PROFILE_DIVERGENT` / `PROFILE_FALLBACK_IN_USE`),
avec l'UID et les deux tags. **Jamais de correction silencieuse** : le profil
n'est jamais poussé hors auto-test explicite. Conséquence assumée : après un
changement du fichier Clavier, il faut flasher le Clavier **puis** lancer un
auto-test (ou un `p send`, ADR-0015).

## 7. Sécurité (ADR-0014)

Le firmware Moteur n'impose plus aucune fenêtre thermique : les coupures HOLD et
MAINTENANCE, les plafonds de duty et les repos utilisent les valeurs du profil.
Un profil cohérent mais dangereux est obéi. Les durées de phase (IMPACT, PULL,
RELEASE, PROBE) ne sont plafonnées par aucun champ : la durée du profil fait foi
et est appliquée telle quelle. La sécurité repose sur la relecture humaine du
fichier de réglage, les essais au banc et la trace du profil actif
(`profile_tag32`, journal CDC). Une protection matérielle de dernier recours
(fusible, limitation de courant du DRV8874) est recommandée mais hors périmètre
d'ADR-0014.

## 8. Points non démontrés

Sans matériel :

* Survie réelle du profil à une coupure d'alimentation pendant l'écriture flash.
* Persistance à travers un flash SWD de la carte Moteur (secteurs réservés).
* Valeur exacte de `PICO_FLASH_SIZE_BYTES` sur le RP2354B (2 Mio déclaré, non
  vérifié) et donc la position des slots.
* Latence de l'écriture flash (stall XIP) et son effet sur la réception CAN ;
  mesurer la marge entre COMMIT → fin d'écriture → STATUS et la fenêtre de 1 s.
* Point de perte d'un `PROFILE_STATUS` ou d'une trame de transfert sur le bus,
  trames d'erreur autour des réponses `0x423` et éventuelle collision entre
  réponses de même identifiant. ADR-0023 récupère ces pertes mais n'en démontre
  pas la cause.
* Valeurs de profil optimales au banc (PULL, HOLD, PROBE, polarités).
* **Phase IMPACT (ADR-0019)** : effet mécanique et acoustique réel, montée de
  courant mesurée (IPROPI/oscilloscope), valeur utile de `impact_duration_us`,
  et la valeur utile de `impact_duration_us`. Aucune validation matérielle.

Dette et compléments identifiés par la validation (2026-10-21) :

* **Store flash non couvert par les tests hôte** (dépend du SDK) : sélection
  A/B, magic/`seq`/CRC, repli, chemin d'erreur d'écriture.
* **Garde de link absente** (`__flash_binary_end <= slot A`, §5).
* Le CMake Moteur n'active pas `-Wall`/`-Wextra` : dette préexistante ; seules
  les unités touchées ont été contrôlées en strict.

## 9. État validé

* **v3 (amendement ADR-0014, 2026-10-25) — validée par compilation et tests hôte**
  (575 vérifications, 0 échec ; aucune validation matérielle) :

  - Moteur : text 39 396 o / bss 6 680 o ; Clavier : text 89 992 o / bss 11 940 o.
  - Contrôle d'entrée : les champs `impact_max_us`, `pull_max_us` et
    `probe_max_us` n'existent plus dans le profil, le format partagé ni la
    console (`p set impact_max_us|pull_max_us|probe_max_us` : champ inconnu).
    La table de réglage compte **24** champs ; `p set pull_duration_us 60000`
    est accepté.
  - Valeurs `hold_max_ms`, `maint_max_ms`, `min_rest_ms`, `maint_min_rest_ms`,
    `*_duty_max_pct` et `duty_max_pct` inchangées.

* **v2 (ADR-0019) — implémentée et validée le 2026-10-22** (compilation + tests
  hôte, aucune validation matérielle) : remplacée par la v3. Historique : 356 + 19
  vérifications hôte.

  **Non couvert** (validation matérielle à faire) : machine à états
  `solenoid_driver.c` (IMPACT→PULL, Note Off pendant IMPACT, durée 0 → PULL),
  store flash Moteur (rejet d'un slot v2 ou v1), transfert `0x420`–`0x423` sur
  9 chunks, et effet physique d'IMPACT.

**ADR-0023 (synchronisation robuste, implémentée, validée hôte 2026-10-24).**
La synchronisation à trois tentatives et la réconciliation NVM sont en place et
couvertes par `tests/host/test_profile_sync.c`. La **validation matérielle** de
la campagne
[`../../tests/historique/procedure_adr0023_sync_profil.md`](../../tests/historique/procedure_adr0023_sync_profil.md)
reste à exécuter.

Pour forcer la recompilation des unités touchées (Ninja affiche sinon
`no work to do`), supprimer leurs `.obj` sous `build/<cible>/CMakeFiles/` avant
le build. Passe d'avertissements stricts sur les unités modifiées : rejouer la
commande de `build/moteur/build.ninja` avec `-Wall -Wextra -Wpedantic -fsyntax-only`
(retirer `-o`, `-MF`, `-MT`). Un défaut réel y a été trouvé et corrigé
(`can_protocol.c` : comparaison toujours vraie sur une énumération non signée,
masquée par le gcc hôte).

## 10. Questions ouvertes pour l'Architecte

1. **Attente d'acquittement du profil** : ADR-0013 §4 dit « chaque carte
   présente ». L'implémentation n'attend que les cartes **en ligne au dernier
   scan UID** ; sans table valide, elle n'attend aucun acquittement. Faut-il
   confirmer cette lecture (préserver le traitement des cartes manquantes,
   ADR-0009 §2) ou exiger un acquittement de toutes les positions amorcées, au
   risque de bloquer l'auto-test quand une carte est absente ?
2. **Valeurs de repli** : elles sont aujourd'hui une copie manuelle du fichier
   Clavier (`solenoid_profile_defaults.h`). La génération automatique au build a
   été demandée par l'utilisateur mais n'est couverte par aucune ADR : à
   formaliser (portée, couplage CMake, artefact).
3. **`pull_duty_pct` : 50 ou 100 ?** Le fichier Clavier vaut 50, tandis
   qu'ADR-0013/ADR-0014 et les valeurs de repli Moteur documentent 100. Cette
   divergence préexistante (non introduite par ADR-0019) n'est pas tranchée :
   aligner le repli sur 50, ou corriger la documentation sur 100 ?
4. **Protection matérielle de dernier recours** (fusible, limitation de courant
   DRV8874) recommandée par ADR-0014 IMP-010 : aucune décision prise.
5. **Plage d'IMPACT au banc** : la durée `impact_duration_us` n'a plus de
   plafond (amendement ADR-0014 du 2026-10-25). Faut-il néanmoins documenter une
   plage de réglage recommandée une fois `τ` mesuré ?
