#ifndef KEYCODE_H
#define KEYCODE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    KEYCODE_NONE = 0,
    KEYCODE_NOTE,
    KEYCODE_TRANSPOSE_GLOBAL_UP,
    KEYCODE_TRANSPOSE_GLOBAL_DOWN,
    KEYCODE_TRANSPOSE_LEFT_UP,
    KEYCODE_TRANSPOSE_LEFT_DOWN,
    KEYCODE_TRANSPOSE_RIGHT_UP,
    KEYCODE_TRANSPOSE_RIGHT_DOWN,
    KEYCODE_ALTERATION,
    // ADR-0003 : ajouté EN FIN pour ne pas décaler les valeurs empaquetées existantes.
    KEYCODE_GET_UID,
    KEYCODE_MAINTENANCE_TOGGLE,
    // Annule transpositions et altérations : retour au keymap d'origine.
    KEYCODE_UNTRANSPOSE,
    // ADR-0029 : armure (CLE) et altération temporaire (TEMP), ajoutés EN FIN
    // pour ne décaler aucune valeur empaquetée existante.
    KEYCODE_CLE = 12,
    KEYCODE_TEMP = 13,
    // ADR-0030 : transpositions temporaires par côté, ajoutées EN FIN pour ne
    // décaler aucune valeur empaquetée existante.
    KEYCODE_TEMP_TRANSPOSE_ST = 14,
    KEYCODE_TEMP_TRANSPOSE_OCT = 15,
    // ADR-0032 : commandes MIDI (routage et canaux), ajoutées EN FIN pour ne
    // décaler aucune valeur empaquetée existante (0..15 restent inchangés).
    KEYCODE_ONOFF_SOLENOID = 16,
    KEYCODE_ONOFF_USB_OUT = 17,
    KEYCODE_ONOFF_DIN_OUT = 18,
    KEYCODE_ONOFF_USB_IN_SOLENOID = 19,
    KEYCODE_ONOFF_DIN_IN_SOLENOID = 20,
    KEYCODE_MIDI_LISTEN = 21,
    KEYCODE_MIDI_SEND = 22,
    // ADR-0033 : mode « Clavier PC », ajouté EN FIN pour ne décaler aucune
    // valeur empaquetée existante. Jamais assigné dans keymap.c (invariant 6).
    KEYCODE_HOST_KBD = 23,
} keycode_kind_t;

// ADR-0026 : deux directions d'altération, portées par des modificateurs
// maintenus (bémol / dièse). Les cinq anciens codes par racine disparaissent.
typedef enum {
    KEYCODE_ALTERATION_B = 0,
    KEYCODE_ALTERATION_D = 1,
} keycode_alteration_t;

// Nombre de racines naturelles : l'état d'altération est indexé par racine.
#define KEYCODE_ALTERATION_ROOT_COUNT 7u

// ADR-0029 : mode d'armure (cle_b = mineur, cle_d = majeur) et direction
// d'altération temporaire (temp_b = bémol, temp_d = dièse).
typedef enum {
    KEYCODE_CLE_MINOR = 0,
    KEYCODE_CLE_MAJOR = 1,
} keycode_cle_t;

typedef enum {
    KEYCODE_TEMP_FLAT = 0,
    KEYCODE_TEMP_SHARP = 1,
} keycode_temp_t;

// ADR-0030 : direction d'une transposition temporaire par côté. L'axe (demi-ton
// ou octave) est porté par le kind ; la valeur commune est 0..3.
typedef enum {
    KEYCODE_TEMP_TRANSPOSE_L_UP = 0,
    KEYCODE_TEMP_TRANSPOSE_L_DOWN = 1,
    KEYCODE_TEMP_TRANSPOSE_R_UP = 2,
    KEYCODE_TEMP_TRANSPOSE_R_DOWN = 3,
} keycode_temp_transpose_t;

// ADR-0030 : familles de modificateurs maintenus et nombre de directions.
// ALT/CLE/TEMP n'utilisent que les directions 0 et 1 ; TEMP_ST/TEMP_OCT les
// quatre (L_UP, L_DOWN, R_UP, R_DOWN).
typedef enum {
    KEYCODE_MOD_FAMILY_ALT = 0,
    KEYCODE_MOD_FAMILY_CLE = 1,
    KEYCODE_MOD_FAMILY_TEMP = 2,
    KEYCODE_MOD_FAMILY_TEMP_ST = 3,
    KEYCODE_MOD_FAMILY_TEMP_OCT = 4,
    KEYCODE_MOD_FAMILY_COUNT = 5,
} keycode_modifier_family_t;

#define KEYCODE_MODIFIER_DIRECTIONS 4u

typedef struct {
    keycode_kind_t kind;
    uint8_t value;
} keycode_t;

typedef struct {
    int16_t global_semitones;
    int16_t left_octaves;
    int16_t right_octaves;
    uint8_t alteration_state[KEYCODE_ALTERATION_ROOT_COUNT];
    uint32_t alteration_change[KEYCODE_ALTERATION_ROOT_COUNT];
    // ADR-0029 : armure courante par classe (0 naturel, 1 dièse, 2 bémol) et
    // son horodatage (un seul par armure posée).
    uint8_t armure_state[KEYCODE_ALTERATION_ROOT_COUNT];
    uint32_t armure_change;
    uint32_t change_counter;
} keycode_state_t;

// ADR-0026 / ADR-0029 / ADR-0030 : état des modificateurs maintenus. Il vit
// hors de keycode_state_t car untranspose ne doit pas annuler un keycode
// momentané encore enfoncé. seq horodate le dernier appui/relâchement : la
// direction active est la dernière pressée encore tenue.
typedef struct {
    bool held[KEYCODE_MOD_FAMILY_COUNT][KEYCODE_MODIFIER_DIRECTIONS];
    uint32_t seq[KEYCODE_MOD_FAMILY_COUNT][KEYCODE_MODIFIER_DIRECTIONS];
    uint32_t counter;
} keycode_modifiers_t;

// ADR-0029 : noms publics des keycodes non-note, écrits directement dans le
// keymap (valeur = (kind << 8) | value). Les constructeurs KEYCODE_STORAGE_*
// du keymap disparaissent ; KEYCODE_STORAGE_PACK/_NOTE restent internes.
#define none 0x0000u
#define alt_b 0x0800u
#define alt_d 0x0801u
#define untranspose 0x0B00u
#define maint 0x0A00u
#define get_uid 0x0900u
#define t_glob_up 0x0200u
#define t_glob_down 0x0300u
#define t_oct_l_up 0x0400u
#define t_oct_l_down 0x0500u
#define t_oct_r_up 0x0600u
#define t_oct_r_down 0x0700u
#define cle_b 0x0C00u
#define cle_d 0x0C01u
#define temp_b 0x0D00u
#define temp_d 0x0D01u
// ADR-0030 : transpositions temporaires par côté (demi-ton / octave).
#define t_temp_st_l_up 0x0E00u
#define t_temp_st_l_down 0x0E01u
#define t_temp_st_r_up 0x0E02u
#define t_temp_st_r_down 0x0E03u
#define t_temp_oct_l_up 0x0F00u
#define t_temp_oct_l_down 0x0F01u
#define t_temp_oct_r_up 0x0F02u
#define t_temp_oct_r_down 0x0F03u

// ADR-0032 : commandes MIDI. Un appui bascule l'état pour les ONOFF, ou
// sélectionne le canal 1..16 (valeur 0..15) pour LISTEN/SEND.
#define onoff_solenoid 0x1000u
#define onoff_usb_out 0x1100u
#define onoff_din_out 0x1200u
#define onoff_usb_in_solenoid 0x1300u
#define onoff_din_in_solenoid 0x1400u

#define midi_listen_1 0x1500u
#define midi_listen_2 0x1501u
#define midi_listen_3 0x1502u
#define midi_listen_4 0x1503u
#define midi_listen_5 0x1504u
#define midi_listen_6 0x1505u
#define midi_listen_7 0x1506u
#define midi_listen_8 0x1507u
#define midi_listen_9 0x1508u
#define midi_listen_10 0x1509u
#define midi_listen_11 0x150Au
#define midi_listen_12 0x150Bu
#define midi_listen_13 0x150Cu
#define midi_listen_14 0x150Du
#define midi_listen_15 0x150Eu
#define midi_listen_16 0x150Fu

#define midi_send_1 0x1600u
#define midi_send_2 0x1601u
#define midi_send_3 0x1602u
#define midi_send_4 0x1603u
#define midi_send_5 0x1604u
#define midi_send_6 0x1605u
#define midi_send_7 0x1606u
#define midi_send_8 0x1607u
#define midi_send_9 0x1608u
#define midi_send_10 0x1609u
#define midi_send_11 0x160Au
#define midi_send_12 0x160Bu
#define midi_send_13 0x160Cu
#define midi_send_14 0x160Du
#define midi_send_15 0x160Eu
#define midi_send_16 0x160Fu

// ADR-0033 : bascule du mode « Clavier PC » à l'appui simple.
#define host_kbd 0x1700u

#define KEYCODE_NOTE_VALUE(midi_note) ((keycode_t){KEYCODE_NOTE, (midi_note)})
#define KEYCODE_BEHAVIOR(kind_value) ((keycode_t){(kind_value), 0u})
#define KEYCODE_ALTERATION_VALUE(alteration) ((keycode_t){KEYCODE_ALTERATION, (alteration)})
#define KEYCODE_NONE_VALUE ((keycode_t){KEYCODE_NONE, 0u})

#define KEYCODE_STORAGE_PACK(kind_value, value) \
    (((kind_value) << 8u) | (value))
#define KEYCODE_STORAGE_NOTE(midi_note) KEYCODE_STORAGE_PACK(KEYCODE_NOTE, (midi_note))

// Layout note names map directly to their MIDI note numbers.
// A flat is an alias for its enharmonic sharp (same MIDI value).
// Octave 0
#define n_do0 KEYCODE_STORAGE_NOTE(12u)
#define n_dod0 KEYCODE_STORAGE_NOTE(13u)
#define n_reb0 KEYCODE_STORAGE_NOTE(13u)
#define n_re0 KEYCODE_STORAGE_NOTE(14u)
#define n_red0 KEYCODE_STORAGE_NOTE(15u)
#define n_mib0 KEYCODE_STORAGE_NOTE(15u)
#define n_mi0 KEYCODE_STORAGE_NOTE(16u)
#define n_fa0 KEYCODE_STORAGE_NOTE(17u)
#define n_fad0 KEYCODE_STORAGE_NOTE(18u)
#define n_solb0 KEYCODE_STORAGE_NOTE(18u)
#define n_sol0 KEYCODE_STORAGE_NOTE(19u)
#define n_sold0 KEYCODE_STORAGE_NOTE(20u)
#define n_lab0 KEYCODE_STORAGE_NOTE(20u)
#define n_la0 KEYCODE_STORAGE_NOTE(21u)
#define n_lad0 KEYCODE_STORAGE_NOTE(22u)
#define n_sib0 KEYCODE_STORAGE_NOTE(22u)
#define n_si0 KEYCODE_STORAGE_NOTE(23u)
// Octave 1
#define n_do1 KEYCODE_STORAGE_NOTE(24u)
#define n_dod1 KEYCODE_STORAGE_NOTE(25u)
#define n_reb1 KEYCODE_STORAGE_NOTE(25u)
#define n_re1 KEYCODE_STORAGE_NOTE(26u)
#define n_red1 KEYCODE_STORAGE_NOTE(27u)
#define n_mib1 KEYCODE_STORAGE_NOTE(27u)
#define n_mi1 KEYCODE_STORAGE_NOTE(28u)
#define n_fa1 KEYCODE_STORAGE_NOTE(29u)
#define n_fad1 KEYCODE_STORAGE_NOTE(30u)
#define n_solb1 KEYCODE_STORAGE_NOTE(30u)
#define n_sol1 KEYCODE_STORAGE_NOTE(31u)
#define n_sold1 KEYCODE_STORAGE_NOTE(32u)
#define n_lab1 KEYCODE_STORAGE_NOTE(32u)
#define n_la1 KEYCODE_STORAGE_NOTE(33u)
#define n_lad1 KEYCODE_STORAGE_NOTE(34u)
#define n_sib1 KEYCODE_STORAGE_NOTE(34u)
#define n_si1 KEYCODE_STORAGE_NOTE(35u)
// Octave 2
#define n_do2 KEYCODE_STORAGE_NOTE(36u)
#define n_dod2 KEYCODE_STORAGE_NOTE(37u)
#define n_reb2 KEYCODE_STORAGE_NOTE(37u)
#define n_re2 KEYCODE_STORAGE_NOTE(38u)
#define n_red2 KEYCODE_STORAGE_NOTE(39u)
#define n_mib2 KEYCODE_STORAGE_NOTE(39u)
#define n_mi2 KEYCODE_STORAGE_NOTE(40u)
#define n_fa2 KEYCODE_STORAGE_NOTE(41u)
#define n_fad2 KEYCODE_STORAGE_NOTE(42u)
#define n_solb2 KEYCODE_STORAGE_NOTE(42u)
#define n_sol2 KEYCODE_STORAGE_NOTE(43u)
#define n_sold2 KEYCODE_STORAGE_NOTE(44u)
#define n_lab2 KEYCODE_STORAGE_NOTE(44u)
#define n_la2 KEYCODE_STORAGE_NOTE(45u)
#define n_lad2 KEYCODE_STORAGE_NOTE(46u)
#define n_sib2 KEYCODE_STORAGE_NOTE(46u)
#define n_si2 KEYCODE_STORAGE_NOTE(47u)
// Octave 3
#define n_do3 KEYCODE_STORAGE_NOTE(48u)
#define n_dod3 KEYCODE_STORAGE_NOTE(49u)
#define n_reb3 KEYCODE_STORAGE_NOTE(49u)
#define n_re3 KEYCODE_STORAGE_NOTE(50u)
#define n_red3 KEYCODE_STORAGE_NOTE(51u)
#define n_mib3 KEYCODE_STORAGE_NOTE(51u)
#define n_mi3 KEYCODE_STORAGE_NOTE(52u)
#define n_fa3 KEYCODE_STORAGE_NOTE(53u)
#define n_fad3 KEYCODE_STORAGE_NOTE(54u)
#define n_solb3 KEYCODE_STORAGE_NOTE(54u)
#define n_sol3 KEYCODE_STORAGE_NOTE(55u)
#define n_sold3 KEYCODE_STORAGE_NOTE(56u)
#define n_lab3 KEYCODE_STORAGE_NOTE(56u)
#define n_la3 KEYCODE_STORAGE_NOTE(57u)
#define n_lad3 KEYCODE_STORAGE_NOTE(58u)
#define n_sib3 KEYCODE_STORAGE_NOTE(58u)
#define n_si3 KEYCODE_STORAGE_NOTE(59u)
// Octave 4 (DO4 = MIDI 60)
#define n_do4 KEYCODE_STORAGE_NOTE(60u)
#define n_dod4 KEYCODE_STORAGE_NOTE(61u)
#define n_reb4 KEYCODE_STORAGE_NOTE(61u)
#define n_re4 KEYCODE_STORAGE_NOTE(62u)
#define n_red4 KEYCODE_STORAGE_NOTE(63u)
#define n_mib4 KEYCODE_STORAGE_NOTE(63u)
#define n_mi4 KEYCODE_STORAGE_NOTE(64u)
#define n_fa4 KEYCODE_STORAGE_NOTE(65u)
#define n_fad4 KEYCODE_STORAGE_NOTE(66u)
#define n_solb4 KEYCODE_STORAGE_NOTE(66u)
#define n_sol4 KEYCODE_STORAGE_NOTE(67u)
#define n_sold4 KEYCODE_STORAGE_NOTE(68u)
#define n_lab4 KEYCODE_STORAGE_NOTE(68u)
#define n_la4 KEYCODE_STORAGE_NOTE(69u)
#define n_lad4 KEYCODE_STORAGE_NOTE(70u)
#define n_sib4 KEYCODE_STORAGE_NOTE(70u)
#define n_si4 KEYCODE_STORAGE_NOTE(71u)
// Octave 5
#define n_do5 KEYCODE_STORAGE_NOTE(72u)
#define n_dod5 KEYCODE_STORAGE_NOTE(73u)
#define n_reb5 KEYCODE_STORAGE_NOTE(73u)
#define n_re5 KEYCODE_STORAGE_NOTE(74u)
#define n_red5 KEYCODE_STORAGE_NOTE(75u)
#define n_mib5 KEYCODE_STORAGE_NOTE(75u)
#define n_mi5 KEYCODE_STORAGE_NOTE(76u)
#define n_fa5 KEYCODE_STORAGE_NOTE(77u)
#define n_fad5 KEYCODE_STORAGE_NOTE(78u)
#define n_solb5 KEYCODE_STORAGE_NOTE(78u)
#define n_sol5 KEYCODE_STORAGE_NOTE(79u)
#define n_sold5 KEYCODE_STORAGE_NOTE(80u)
#define n_lab5 KEYCODE_STORAGE_NOTE(80u)
#define n_la5 KEYCODE_STORAGE_NOTE(81u)
#define n_lad5 KEYCODE_STORAGE_NOTE(82u)
#define n_sib5 KEYCODE_STORAGE_NOTE(82u)
#define n_si5 KEYCODE_STORAGE_NOTE(83u)
// Octave 6
#define n_do6 KEYCODE_STORAGE_NOTE(84u)
#define n_dod6 KEYCODE_STORAGE_NOTE(85u)
#define n_reb6 KEYCODE_STORAGE_NOTE(85u)
#define n_re6 KEYCODE_STORAGE_NOTE(86u)
#define n_red6 KEYCODE_STORAGE_NOTE(87u)
#define n_mib6 KEYCODE_STORAGE_NOTE(87u)
#define n_mi6 KEYCODE_STORAGE_NOTE(88u)
#define n_fa6 KEYCODE_STORAGE_NOTE(89u)
#define n_fad6 KEYCODE_STORAGE_NOTE(90u)
#define n_solb6 KEYCODE_STORAGE_NOTE(90u)
#define n_sol6 KEYCODE_STORAGE_NOTE(91u)
#define n_sold6 KEYCODE_STORAGE_NOTE(92u)
#define n_lab6 KEYCODE_STORAGE_NOTE(92u)
#define n_la6 KEYCODE_STORAGE_NOTE(93u)
#define n_lad6 KEYCODE_STORAGE_NOTE(94u)
#define n_sib6 KEYCODE_STORAGE_NOTE(94u)
#define n_si6 KEYCODE_STORAGE_NOTE(95u)
// Octave 7
#define n_do7 KEYCODE_STORAGE_NOTE(96u)
#define n_dod7 KEYCODE_STORAGE_NOTE(97u)
#define n_reb7 KEYCODE_STORAGE_NOTE(97u)
#define n_re7 KEYCODE_STORAGE_NOTE(98u)
#define n_red7 KEYCODE_STORAGE_NOTE(99u)
#define n_mib7 KEYCODE_STORAGE_NOTE(99u)
#define n_mi7 KEYCODE_STORAGE_NOTE(100u)
#define n_fa7 KEYCODE_STORAGE_NOTE(101u)
#define n_fad7 KEYCODE_STORAGE_NOTE(102u)
#define n_solb7 KEYCODE_STORAGE_NOTE(102u)
#define n_sol7 KEYCODE_STORAGE_NOTE(103u)
#define n_sold7 KEYCODE_STORAGE_NOTE(104u)
#define n_lab7 KEYCODE_STORAGE_NOTE(104u)
#define n_la7 KEYCODE_STORAGE_NOTE(105u)
#define n_lad7 KEYCODE_STORAGE_NOTE(106u)
#define n_sib7 KEYCODE_STORAGE_NOTE(106u)
#define n_si7 KEYCODE_STORAGE_NOTE(107u)
// Octave 8
#define n_do8 KEYCODE_STORAGE_NOTE(108u)
#define n_dod8 KEYCODE_STORAGE_NOTE(109u)
#define n_reb8 KEYCODE_STORAGE_NOTE(109u)
#define n_re8 KEYCODE_STORAGE_NOTE(110u)
#define n_red8 KEYCODE_STORAGE_NOTE(111u)
#define n_mib8 KEYCODE_STORAGE_NOTE(111u)
#define n_mi8 KEYCODE_STORAGE_NOTE(112u)
#define n_fa8 KEYCODE_STORAGE_NOTE(113u)
#define n_fad8 KEYCODE_STORAGE_NOTE(114u)
#define n_solb8 KEYCODE_STORAGE_NOTE(114u)
#define n_sol8 KEYCODE_STORAGE_NOTE(115u)
#define n_sold8 KEYCODE_STORAGE_NOTE(116u)
#define n_lab8 KEYCODE_STORAGE_NOTE(116u)
#define n_la8 KEYCODE_STORAGE_NOTE(117u)
#define n_lad8 KEYCODE_STORAGE_NOTE(118u)
#define n_sib8 KEYCODE_STORAGE_NOTE(118u)
#define n_si8 KEYCODE_STORAGE_NOTE(119u)

void keycode_state_init(keycode_state_t *state);
bool keycode_is_behavior(keycode_t keycode);
void keycode_press(keycode_state_t *state, keycode_t keycode);
int16_t keycode_transposition_for_position(const keycode_state_t *state, uint8_t position);
int8_t keycode_alteration_for_note(const keycode_state_t *state, uint8_t base_midi_note);
// ADR-0026 : bascule l'état d'altération de la racine dérivée de la note.
// direction = KEYCODE_ALTERATION_B ou _D ; root_index = index de la racine
// naturelle dans la table ; new_state = nouvel état (0, 1 ou 2).
bool keycode_alteration_toggle(keycode_state_t *state, uint8_t direction,
                               uint8_t base_midi_note, uint8_t *root_index,
                               uint8_t *new_state);
// ADR-0029 : applique l'armure de la tonalité (mode mineur/majeur) sur la
// tonique = classe naturelle de la note physique de base. Touche noire :
// *applied = false, état intact (ce n'est pas une erreur). Une nouvelle armure
// efface les surcouches ALT.
bool keycode_armure_apply(keycode_state_t *state, keycode_cle_t mode,
                          uint16_t base_midi_note, bool *applied);
// ADR-0029 §5 (amendement) : delta d'altération temporaire de ±1 demi-ton sur
// la note résolue, quelle que soit la touche (temp_d : +1, temp_b : -1),
// appliqué en dernier avant la transposition.
int8_t keycode_temp_delta(keycode_temp_t direction, int16_t resolved_note);

// ADR-0030 : côté d'une position physique (même définition que T_OCT_L/R).
bool keycode_position_is_left(uint8_t position);

// État des modificateurs maintenus.
void keycode_modifiers_init(keycode_modifiers_t *modifiers);
// Horodate l'appui/relâchement d'une direction. Les familles ALT/CLE/TEMP
// n'acceptent que les directions 0 et 1 ; TEMP_ST/TEMP_OCT les quatre.
void keycode_modifiers_update(keycode_modifiers_t *modifiers, uint8_t family,
                              uint8_t direction, bool pressed);
// Direction active : dernière pressée encore enfoncée parmi
// [first_direction, first_direction + direction_count). false si aucune.
bool keycode_modifiers_active(const keycode_modifiers_t *modifiers, uint8_t family,
                              uint8_t first_direction, uint8_t direction_count,
                              uint8_t *direction);
// ADR-0030 : delta momentané total pour une position (demi-ton ±1 + octave ±12
// du côté) ; 0 si aucun modificateur momentané n'est actif pour ce côté.
int16_t keycode_momentary_delta(const keycode_modifiers_t *modifiers, uint8_t position);

const char *keycode_name(keycode_t keycode);

#endif