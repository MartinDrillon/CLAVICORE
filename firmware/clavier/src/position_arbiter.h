#ifndef POSITION_ARBITER_H
#define POSITION_ARBITER_H

#include <stdbool.h>
#include <stdint.h>

// ADR-0033 : arbitre des positions 1..84. L'état effectif injecté dans le
// moteur musical est `phys_held || virt_held`. Module C pur, sans dépendance
// Pico SDK, testable sur hôte.
//
// Une transition n'est signalée que sur changement réel de l'état effectif,
// ce qui protège note_state et combo contre un double appui ou un relâchement
// prématuré quand les sources physique et virtuelle se chevauchent.

#define POSITION_ARBITER_POSITION_COUNT 84u

typedef struct {
    uint8_t position;  // 1..84
    bool pressed;
} position_arbiter_event_t;

typedef struct {
    bool phys_held[POSITION_ARBITER_POSITION_COUNT + 1u];
    bool virt_held[POSITION_ARBITER_POSITION_COUNT + 1u];
    bool effective_held[POSITION_ARBITER_POSITION_COUNT + 1u];
} position_arbiter_t;

void position_arbiter_init(position_arbiter_t *arbiter);

// Applique une transition d'une source. Retourne true et écrit `event` si et
// seulement si l'état effectif change.
bool position_arbiter_apply_phys(position_arbiter_t *arbiter, uint8_t position,
                                 bool pressed, position_arbiter_event_t *event);
bool position_arbiter_apply_virt(position_arbiter_t *arbiter, uint8_t position,
                                 bool pressed, position_arbiter_event_t *event);

// Purge toutes les positions virtuelles. Écrit au plus `max_events`
// relâchements effectifs (positions non tenues physiquement) et retourne le
// nombre écrit. Le pointeur peut être NULL avec max_events == 0 pour purger
// sans émettre d'événement (l'appelant a déjà libéré les notes locales).
uint8_t position_arbiter_release_all_virt(position_arbiter_t *arbiter,
                                          position_arbiter_event_t *events,
                                          uint8_t max_events);

uint8_t position_arbiter_phys_held_count(const position_arbiter_t *arbiter);
uint8_t position_arbiter_virt_held_count(const position_arbiter_t *arbiter);
bool position_arbiter_is_effective(const position_arbiter_t *arbiter,
                                   uint8_t position);

#endif
