#include "keymap.h"

#include <stddef.h>

/*
 * Canonical physical positions (XX: unused):
 * | 1| 2| 3| 4| 5| 6|                     | 7| 8| 9|10|11|12|
 * |13|14|15|16|17|18|78|               |79|19|20|21|22|23|24|
 * |25|26|27|28|29|30|      |76|81|        |31|32|33|34|35|36|
 * |37|38|39|40|41|42|77    |75|82|     |80|43|44|45|46|47|48|
 * |49|50|51|52|53|54|      |74|83|        |55|56|57|58|59|60|
 *    |XX|62|63|64|65|66|   |73|84|     |67|68|69|70|71|XX|
 */
static const uint16_t base_layer[KEYMAP_POSITION_COUNT + 1u] = {
    [0] = none,

    // Manual keys, ordered by canonical position. NE PAS MODIFIER LA MISE EN FORME ! (indentation) 

//  v3
//  [13] = n_sold3,  [14] = n_fad3,   [15] = n_mi4,   [16] = n_re4,   [17] = n_do4,   [18] = n_lad3,               [19] = n_lad5,      [20] = n_do6,   [21] = n_re6,   [22] = n_mi6,   [23] = n_fad5,   [24] = n_sold5,
//  [25] = n_dod3,   [26] = n_si3,    [27] = n_la3,   [28] = n_sol3,  [29] = n_fa3,   [30] = n_red3,               [31] = n_red5,     [32] = n_fa5,   [33] = n_sol5,  [34] = n_la5,   [35] = n_si5,    [36] = n_dod5,
//  [37] = n_sold2,  [38] = n_fad2,   [39] = n_mi3,   [40] = n_re3,   [41] = n_do3,   [42] = n_lad2,               [43] = n_lad4,     [44] = n_do5,   [45] = n_re5,   [46] = n_mi5,   [47] = n_fad4,   [48] = n_sold4,
//  [49] = n_dod2,   [50] = n_si2,    [51] = n_la2,   [52] = n_sol2,  [53] = n_fa2,   [54] = n_red2,               [55] = n_red4,     [56] = n_fa4,   [57] = n_sol4,  [58] = n_la4,   [59] = n_si4,    [60] = n_dod4,
//                   [62] = n_sold2,  [63] = n_fad2,  [64] = n_mi2,   [65] = n_re2,   [66] = n_do2,                [67] = n_do4,      [68] = n_re4,   [69] = n_mi4,   [70] = n_fad4,  [71] = n_sold4,    



//v4
//  [1] = t_oct_l_down, [2] = n_re4,    [3] = n_do4,    [4] = n_si3,   [5] = n_mi3,    [6] = t_oct_l_up,                           [7] = t_oct_r_up,  [8] = n_la5,    [9] = n_si5,   [10] = n_do6,   [11] = n_re6,   [12] = t_oct_r_down, 
//  [13] = n_red4,      [14] = n_re4,   [15] = n_do4,   [16] = n_si3,  [17] = n_la3,   [18] = n_lad3,                              [19] = n_lad5,     [20] = n_la5,   [21] = n_si5,  [22] = n_do6,   [23] = n_re6,   [24] = n_red5, 
//  [25] = n_sold3,     [26] = n_sol3,  [27] = n_fa3,   [28] = n_mi3,  [29] = n_re3,   [30] = n_red3,                              [31] = n_red5,     [32] = n_re5,   [33] = n_mi5,  [34] = n_fa5,   [35] = n_sol5,  [36] = n_sold5,
//  [37] = n_dod3,      [38] = n_do3,   [39] = n_si2,   [40] = n_la2,  [41] = n_sol2,  [42] = n_sold2,                             [43] = n_sold4,    [44] = n_sol4,  [45] = n_la4,  [46] = n_si4,   [47] = n_do5,   [48] = n_dod5,
//  [49] = n_fad2,      [50] = n_fa2,   [51] = n_mi2,   [52] = n_re2,  [53] = n_do2,   [54] = n_dod2,                              [55] = n_dod4,     [56] = n_do4,   [57] = n_re4,  [58] = n_mi4,   [59] = n_fa4,   [60] = n_fad4,
//                                      [62] = n_lad1,  [63] = n_si1,  [64] = n_la1,   [65] = n_sol1, [66] = n_fa1,  [67] = n_fa3, [68] = n_sol3,     [69] = n_la3,   [70] = n_si3,  [71] = n_lad4,    


//    [78] = n_fa3,
//    [77] = n_lad2,
   
//    [79] = n_fa5,
//    [80] = n_lad4,    

                   
//v4
//  [1] = t_oct_l_down, [2] = n_re5,    [3] = n_do5,    [4] = n_si4,   [5] = n_mi4,    [6] = t_oct_l_up,                           [7] = t_oct_r_up,  [8] = n_la6,     [9] = n_si6,    [10] = n_do7,   [11] = n_re7,   [12] = t_oct_r_down, 
//  [13] = n_red5,      [14] = n_re5,   [15] = n_fad3,  [16] = n_lad3, [17] = n_lad2,  [18] = n_lad4,                              [19] = n_lad3,     [20] = n_lad4,   [21] = n_lad5,  [22] = n_fad4,  [23] = n_fad5,   [24] = n_red6, 
//  [25] = n_dod4,      [26] = n_do4,   [27] = n_si3,   [28] = n_la3,  [29] = n_sol3,  [30] = n_sold3,                             [31] = n_sold5,    [32] = n_sol5,   [33] = n_la5,   [34] = n_si5,   [35] = n_do6,    [36] = n_dod4,
// [37] = n_red3,      [38] = n_mi3,   [39] = n_re3,   [40] = n_do3,  [41] = n_si2,   [42] = n_dod3,                              [43] = n_dod5,     [44] = n_si4,    [45] = n_do5,   [46] = n_re5,   [47] = n_mi5,    [48] = n_red5,
//  [49] = n_sold2,     [50] = n_sol2,  [51] = n_fa2,   [52] = n_mi2,  [53] = n_re2,   [54] = n_red2,                              [55] = n_red4,     [56] = n_re4,    [57] = n_mi4,   [58] = n_fa4,   [59] = n_sol4,   [60] = n_sold4,
//                                      [62] = n_la1,   [63] = n_si1,  [64] = n_do2,   [65] = n_la2, [66] = n_fa3,  [67] = n_fa5,  [68] = n_la4,      [69] = n_do4,    [70] = n_si3,   [71] = n_la3,    
//    [78] = n_fa4,
//    [77] = n_dod2,
   
//   [79] = n_lad4,
//   [80] = n_dod4,

//v4
  [1] = t_oct_l_down, [2] = n_re5,    [3] = n_do5,    [4] = n_si4,   [5] = n_mi4,    [6] = t_oct_l_up,                           [7] = t_oct_r_up,  [8] = n_la6,     [9] = n_si6,    [10] = n_do7,   [11] = n_re7,   [12] = t_oct_r_down, 

  // ERGOCORE_KEYMAP_BEGIN
  [13] = n_sold1,     [14] = n_do2,   [15] = n_red2,  [16] = n_red3, [17] = n_fad3,  [18] = n_si1,                               [19] = n_la2,      [20] = n_si3,    [21] = n_red5,  [22] = n_fad3,  [23] = n_si5,    [24] = n_sol2,
  [25] = n_re2,       [26] = n_do4,   [27] = n_sol2,  [28] = n_la2,  [29] = n_si3,   [30] = n_sol4,                                  [31] = n_la3,      [32] = n_si4,    [33] = n_mi5,   [34] = n_fad4,  [35] = n_dod5,   [36] = n_red4,
  [37] = n_si2,       [38] = n_re4,   [39] = n_la3,   [40] = n_re3,  [41] = n_fa3,   [42] = n_fa4,                                   [43] = n_la5,      [44] = n_do5,    [45] = n_mi4,   [46] = n_fa4,   [47] = n_re5,    [48] = n_do4,
  [49] = n_sold2,     [50] = n_dod4,  [51] = n_sold3, [52] = n_mi4,  [53] = n_do3,   [54] = n_lad2,                                  [55] = n_lad5,     [56] = n_lad4,   [57] = n_re4,   [58] = n_sol5,  [59] = n_fa5,    [60] = n_fa3,
                                      [62] = n_la4,   [63] = n_lad3, [64] = n_sol3,  [65] = n_mi3, [66] = n_fa2,     [67] = n_sold4, [68] = n_fad5,     [69] = n_la4,    [70] = n_sol4, [71] = n_sol3,
  // ERGOCORE_KEYMAP_END


    [78] = n_fa4,
    [77] = n_dod2,
   
    [79] = n_lad4,
    [80] = n_lad4,

    /*
 * Canonical physical positions (XX: unused):
 * | 1| 2| 3| 4| 5| 6|                     | 7| 8| 9|10|11|12|
 * |13|14|15|16|17|18|78|               |79|19|20|21|22|23|24|
 * |25|26|27|28|29|30|      |76|81|        |31|32|33|34|35|36|
 * |37|38|39|40|41|42|77|   |75|82|     |80|43|44|45|46|47|48|
 * |49|50|51|52|53|54|      |74|83|        |55|56|57|58|59|60|
 *    |XX|62|63|64|65|66|   |73|84|     |67|68|69|70|71|XX|
 */


    // Control keys, ordered by canonical position.
    // Exemple (NON assigné : le choix de la position physique revient à l'utilisateur) :
    //   [XX] = get_uid,   // XX = position libre de la matrice (ADR-0003)

    [76] = t_glob_up,   [81] = t_glob_down,
    [75] = alt_b,       [82] = alt_d,
    [74] = cle_b,       [83] = cle_d,
    [73] = untranspose, [84] = maint,

    
    [61] = none, 
    [72] = none,
};

keycode_t keymap_keycode_for_position(uint8_t position) {
    if (position == 0u || position > KEYMAP_POSITION_COUNT) {
        return KEYCODE_NONE_VALUE;
    }

    uint16_t encoded = base_layer[position];
    return (keycode_t){
        .kind = (keycode_kind_t)(encoded >> 8u),
        .value = (uint8_t)encoded,
    };
}

/*
 * Combos de positions (ADR-0031). La table est terminée par UNE entrée
 * sentinelle { NULL, 0u, 0u, none } : ne rien ajouter après elle, et ne jamais
 * déclarer un combo avec count = 0 (c'est le signal de fin de table).
 * Les tableaux de positions doivent rester vivants (static const).
 */
static const uint8_t combo_1_positions[] = { 76u, 81u };
static const uint8_t combo_2_positions[] = { 73u, 84u };

static const keymap_combo_t combo_table[] = {
    { .positions = combo_1_positions, .count = 2u,
      .timeout_ms = 50u,  .binding = untranspose },
    { .positions = combo_2_positions, .count = 2u,
      .timeout_ms = 200u, .binding = maint },
    { NULL, 0u, 0u, none },        // ← sentinelle, toujours en dernier
};

#define COMBO_TABLE_ENTRY_COUNT (sizeof(combo_table) / sizeof(combo_table[0]))

_Static_assert(COMBO_TABLE_ENTRY_COUNT >= 1u,
               "combo_table doit contenir au moins la sentinelle");
_Static_assert(COMBO_TABLE_ENTRY_COUNT <= 255u,
               "combo_table doit tenir dans un uint8_t (sentinelle incluse)");
_Static_assert(COMBO_MAX_POSITIONS >= 2u,
               "un combo doit avoir au moins deux positions");
_Static_assert(COMBO_MAX_POSITIONS <= 255u,
               "COMBO_MAX_POSITIONS doit tenir dans un uint8_t");
_Static_assert(KEYMAP_POSITION_COUNT <= 255u,
               "une position doit tenir dans un uint8_t");

uint8_t keymap_combo_count(void) {
    uint8_t count = 0u;

    while (count < (uint8_t)COMBO_TABLE_ENTRY_COUNT &&
           combo_table[count].count != 0u) {
        ++count;
    }
    return count;
}

const keymap_combo_t *keymap_combo_at(uint8_t index) {
    if (index >= keymap_combo_count()) {
        return NULL;
    }
    return &combo_table[index];
}

bool keymap_combo_is_member(uint8_t position) {
    const uint8_t combo_count = keymap_combo_count();

    if (position == 0u || position > KEYMAP_POSITION_COUNT) {
        return false;
    }

    for (uint8_t combo_index = 0u; combo_index < combo_count; ++combo_index) {
        const keymap_combo_t *combo = &combo_table[combo_index];

        if (combo->positions == NULL) {
            continue;
        }
        for (uint8_t member = 0u; member < combo->count; ++member) {
            if (combo->positions[member] == position) {
                return true;
            }
        }
    }

    return false;
}