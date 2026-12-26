// Profil d'activation des solénoïdes — SOURCE UNIQUE du format (ADR-0013, ADR-0014, ADR-0019).
//
// Rôle : décrire le profil réglé dans `firmware/clavier/src/solenoid_profile_config.h`,
// transmis aux cartes Moteur par les trames `PROFILE_*` (`0x420`–`0x423`,
// `can_protocol.h`) au lancement de l'auto-test IPROPI, puis persisté en flash
// côté Moteur (deux secteurs A/B).
//
// Principes (ADR-0014 : dérogation à l'invariant 4) :
//  - TOUTES les limites d'activation sont des données du profil ; ce fichier ne
//    définit AUCUN seuil thermique ni fenêtre de courant. Une valeur cohérente
//    mais dangereuse est obéie : la sécurité est procédurale (relecture humaine,
//    essais au banc), pas garantie par le firmware ;
//  - seuls des contrôles STRUCTURELS (représentabilité et cohérence) sont
//    appliqués ; un profil qui les échoue est rejeté en bloc, jamais écrêté ;
//  - sérialisation explicite little-endian, champ par champ, sans `memcpy` de
//    structure : le format est stable et testable sur PC (`tests/host/`).
//
// ADR-0019 (v2) : ajoute la phase IMPACT (impulsion courte à duty élevé avant
// PULL) avec trois champs `impact_*` insérés après `pwm_freq_hz`.
//
// Amendement ADR-0014 du 2026-10-25 (v3) : retire les trois plafonds de durée
// redondants (`*_max_us`) ; la durée de chaque phase est seule autorité (plus
// d'écrêtage ni de rejet « durée > max »). Le payload passe de 66 à 54 octets.
//
// ADR-0034 (v4) : ajoute `pull_duty_decrease` (décroissance linéaire du duty
// PULL par corde, en ‰) juste après `pull_duty_pct`. Le payload passe de 54 à
// 55 octets.
//
// Le Clavier et le Moteur partagent ce fichier. Toute évolution du format passe
// par une nouvelle `SOLENOID_PROFILE_FORMAT_VERSION` et une ADR (invariant 5).
#ifndef CLAVICORE_SOLENOID_PROFILE_H
#define CLAVICORE_SOLENOID_PROFILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// --- Format du payload ------------------------------------------------------

// Version du format canonique. `v4` = 55 octets, décrit ci-dessous (v3 = 54,
// v2 = 66, v1 = 57 octets).
#define SOLENOID_PROFILE_FORMAT_VERSION 4u

// Taille canonique du payload v4, en octets.
#define SOLENOID_PROFILE_WIRE_SIZE 55u

// Nombre de cordes du clavecin (touches 1..49). Vérifié à la compilation contre
// `COMMISSIONING_KEY_COUNT` (solenoid_profile.c) : la décroissance du duty PULL
// s'applique sur la 49e corde (`k = 48`).
#define SOLENOID_PROFILE_KEY_COUNT 49u

// Taille maximale admise par le récepteur (marge pour les versions futures).
#define SOLENOID_PROFILE_WIRE_MAX 128u

// --- Bornes STRUCTURELLES (représentabilité / cohérence, pas de sécurité) ----

#define SOLENOID_PROFILE_PWM_FREQ_MIN_HZ 1u
#define SOLENOID_PROFILE_PWM_FREQ_MAX_HZ 100000u
// Durées en ms convertibles en µs sur 32 bits (le driver compare des µs u32).
#define SOLENOID_PROFILE_DURATION_MS_MAX 4000000u

// --- Enregistrement de persistance flash (Moteur) ---------------------------

// `magic` little-endian des octets 'C','V','P','F'.
#define SOLENOID_PROFILE_FLASH_MAGIC 0x46505643u
// Version de l'enregistrement flash : 4 depuis ADR-0034 (payload v4). Un
// enregistrement v1, v2 ou v3 n'est jamais relu par un firmware v4 : le Moteur
// repart sur ses valeurs de repli jusqu'à synchronisation du profil.
#define SOLENOID_PROFILE_FLASH_VERSION 4u
// En-tête du slot : magic u32, version u16, header_size u16, payload_len u16,
// reserved u16, seq u32, crc32 u32, reserved[12].
#define SOLENOID_PROFILE_FLASH_HEADER_SIZE 32u
#define SOLENOID_PROFILE_FLASH_SLOT_SIZE 4096u
#define SOLENOID_PROFILE_FLASH_SLOT_COUNT 2u

// --- Structure en RAM -------------------------------------------------------

// L'ordre des champs suit l'ordre du payload canonique (hors l'octet
// `format_version` en tête). Unités : µs pour IMPACT/PULL/RELEASE/PROBE et les
// délais, ms pour HOLD/MAINTENANCE et les repos, % pour les duties (sauf
// `pull_duty_decrease` en ‰), Hz pour la PWM.
//
// Layout du payload v4 (55 octets, little-endian) :
//   [0]     format_version       u8
//   [1..4]  pwm_freq_hz          u32
//   [5..8]  impact_duration_us   u32
//   [9]     impact_duty_pct      u8
//   [10..13] pull_duration_us    u32
//   [14]    pull_duty_pct        u8
//   [15]    pull_duty_decrease   u8   (‰ par corde vers l'aigu)
//   [16]    hold_duty_pct        u8
//   [17]    hold_duty_max_pct    u8
//   [18..21] hold_max_ms         u32
//   [22..25] release_duration_us u32
//   [26]    release_duty_pct     u8
//   [27..30] probe_duration_us   u32
//   [31]    probe_duty_pct       u8
//   [32]    probe_duty_max_pct   u8
//   [33]    maint_duty_pct       u8
//   [34]    maint_duty_max_pct   u8
//   [35..38] maint_max_ms        u32
//   [39..42] maint_min_rest_ms   u32
//   [43..46] min_rest_ms         u32
//   [47..48] dir_safety_delay_us u16
//   [49..50] wake_delay_us       u16
//   [51]    dir_level_pull       u8
//   [52]    dir_level_release    u8
//   [53]    dir_level_maint      u8
//   [54]    duty_max_pct         u8
typedef struct {
    uint32_t pwm_freq_hz;
    uint32_t impact_duration_us;
    uint8_t impact_duty_pct;
    uint32_t pull_duration_us;
    uint8_t pull_duty_pct;
    // Décroissance du duty PULL par corde vers l'aigu, en pour mille (‰ = 0,1 %).
    // Le duty effectif de la touche `k` (0..48) vaut
    // `pull_duty_pct * 10 - k * pull_duty_decrease` (voir le helper ci-dessous).
    uint8_t pull_duty_decrease;
    uint8_t hold_duty_pct;
    uint8_t hold_duty_max_pct;
    uint32_t hold_max_ms;
    uint32_t release_duration_us;
    uint8_t release_duty_pct;
    uint32_t probe_duration_us;
    uint8_t probe_duty_pct;
    uint8_t probe_duty_max_pct;
    uint8_t maint_duty_pct;
    uint8_t maint_duty_max_pct;
    uint32_t maint_max_ms;
    uint32_t maint_min_rest_ms;
    uint32_t min_rest_ms;
    uint16_t dir_safety_delay_us;
    uint16_t wake_delay_us;
    uint8_t dir_level_pull;
    uint8_t dir_level_release;
    uint8_t dir_level_maint;
    uint8_t duty_max_pct;
} solenoid_profile_t;

// --- Résultat des contrôles structurels -------------------------------------

typedef enum {
    SOLENOID_PROFILE_OK = 0,
    SOLENOID_PROFILE_ERR_NULL,
    SOLENOID_PROFILE_ERR_VERSION,
    SOLENOID_PROFILE_ERR_LENGTH,
    SOLENOID_PROFILE_ERR_DUTY,        // duty > 100 %, plafond < valeur opératoire
                                      // ou duty PULL de la 49e corde < hold_duty_pct
    SOLENOID_PROFILE_ERR_CONSISTENCY, // réservé : plus émis (plus de plafond de durée)
    SOLENOID_PROFILE_ERR_DIR,         // niveaux de polarité invalides
    SOLENOID_PROFILE_ERR_PWM,         // fréquence hors plage réalisable
    SOLENOID_PROFILE_ERR_DURATION,    // valeur en ms non convertible en µs u32
} solenoid_profile_result_t;

// --- Helpers purs -----------------------------------------------------------

// CRC32 reflété, polynôme 0xEDB88320, init 0xFFFFFFFF, xorout 0xFFFFFFFF
// (même famille que `commissioning_table.c`).
uint32_t solenoid_profile_crc32(const uint8_t *data, size_t length);

// Sérialise le profil dans `out` (au moins SOLENOID_PROFILE_WIRE_SIZE octets).
// Retourne le nombre d'octets écrits, ou 0 si `capacity` est insuffisante.
size_t solenoid_profile_encode(const solenoid_profile_t *profile, uint8_t *out,
                               size_t capacity);

// Désérialise un payload canonique. Vérifie la longueur exacte de la version
// annoncée. Retourne false sur version inconnue ou longueur incorrecte.
bool solenoid_profile_decode(const uint8_t *data, size_t length,
                             solenoid_profile_t *out);

// Contrôles STRUCTURELS (voir SOLENOID_PROFILE_ERR_*). Ne borne aucun seuil
// thermique. À appeler par le Clavier avant l'envoi et par le Moteur à la
// réception.
solenoid_profile_result_t solenoid_profile_validate(const solenoid_profile_t *profile);

// Duty PULL effectif d'une touche, en pour mille (ADR-0034) :
//   key 1..49  -> base - (key - 1) * pull_duty_decrease, borné en dessous par 0
//   key 0      -> base (`pull_duty_pct * 10`), valeur de repli documentée
//   key > 49   -> même formule avec `key - 1` ; la garde `drop >= base` rend 0
//                 dès que la décroissance a épuisé la base (aucune extension
//                 silencieuse au-delà des 49 cordes).
// Retourne 0 si `profile == NULL`.
uint16_t solenoid_profile_pull_duty_permil_for_key(const solenoid_profile_t *profile, uint8_t key);

// CRC32 du payload canonique d'un profil : identité comparée au boot entre le
// Clavier et chaque carte Moteur (champ `profile_tag32` de PROFILE_STATUS).
uint32_t solenoid_profile_tag(const solenoid_profile_t *profile);

#endif  // CLAVICORE_SOLENOID_PROFILE_H
