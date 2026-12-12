// Tests unitaires hôte de l'arbitre phys/virt des positions (ADR-0033).
// Module C pur : aucune dépendance Pico SDK.
#include <stdio.h>

#include "position_arbiter.h"

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        ++g_checks;                                                          \
        if (!(cond)) {                                                       \
            ++g_failures;                                                    \
            printf("ECHEC %s:%d: %s\n", __FILE__, __LINE__, #cond);          \
        }                                                                    \
    } while (0)

static void test_initial_state_and_invalid_positions(void) {
    position_arbiter_t arbiter;
    position_arbiter_event_t event;

    position_arbiter_init(&arbiter);
    CHECK(position_arbiter_phys_held_count(&arbiter) == 0u);
    CHECK(position_arbiter_virt_held_count(&arbiter) == 0u);
    CHECK(!position_arbiter_is_effective(&arbiter, 1u));

    CHECK(!position_arbiter_apply_phys(&arbiter, 0u, true, &event));
    CHECK(!position_arbiter_apply_phys(&arbiter, 85u, true, &event));
    CHECK(!position_arbiter_apply_virt(&arbiter, 0u, true, &event));
    CHECK(!position_arbiter_apply_virt(&arbiter, 85u, true, &event));
    CHECK(position_arbiter_phys_held_count(&arbiter) == 0u);
    CHECK(position_arbiter_virt_held_count(&arbiter) == 0u);
    CHECK(!position_arbiter_is_effective(&arbiter, 0u));
    CHECK(!position_arbiter_is_effective(&arbiter, 85u));
}

static void test_phys_only(void) {
    position_arbiter_t arbiter;
    position_arbiter_event_t event;

    position_arbiter_init(&arbiter);
    CHECK(position_arbiter_apply_phys(&arbiter, 1u, true, &event));
    CHECK(event.position == 1u && event.pressed);
    CHECK(position_arbiter_phys_held_count(&arbiter) == 1u);
    CHECK(position_arbiter_is_effective(&arbiter, 1u));

    // Double appui : aucun nouvel événement.
    CHECK(!position_arbiter_apply_phys(&arbiter, 1u, true, &event));
    CHECK(position_arbiter_phys_held_count(&arbiter) == 1u);

    CHECK(position_arbiter_apply_phys(&arbiter, 1u, false, &event));
    CHECK(event.position == 1u && !event.pressed);
    CHECK(position_arbiter_phys_held_count(&arbiter) == 0u);
    CHECK(!position_arbiter_is_effective(&arbiter, 1u));

    // Double relâchement : aucun nouvel événement.
    CHECK(!position_arbiter_apply_phys(&arbiter, 1u, false, &event));
}

static void test_overlap_phys_then_virt(void) {
    position_arbiter_t arbiter;
    position_arbiter_event_t event;

    position_arbiter_init(&arbiter);
    CHECK(position_arbiter_apply_phys(&arbiter, 10u, true, &event));
    CHECK(event.pressed);

    // La position virtuelle rejoint une position déjà tenue physiquement.
    CHECK(!position_arbiter_apply_virt(&arbiter, 10u, true, &event));
    CHECK(position_arbiter_phys_held_count(&arbiter) == 1u);
    CHECK(position_arbiter_virt_held_count(&arbiter) == 1u);

    // Le relâchement physique ne coupe pas l'état effectif (virt tient).
    CHECK(!position_arbiter_apply_phys(&arbiter, 10u, false, &event));
    CHECK(position_arbiter_phys_held_count(&arbiter) == 0u);
    CHECK(position_arbiter_is_effective(&arbiter, 10u));

    // Le relâchement virtuel coupe enfin l'état effectif.
    CHECK(position_arbiter_apply_virt(&arbiter, 10u, false, &event));
    CHECK(event.position == 10u && !event.pressed);
    CHECK(position_arbiter_virt_held_count(&arbiter) == 0u);
    CHECK(!position_arbiter_is_effective(&arbiter, 10u));
}

static void test_overlap_virt_then_phys(void) {
    position_arbiter_t arbiter;
    position_arbiter_event_t event;

    position_arbiter_init(&arbiter);
    CHECK(position_arbiter_apply_virt(&arbiter, 20u, true, &event));
    CHECK(event.pressed);

    // Pas d'écho : la source physique et son compteur restent intacts.
    CHECK(position_arbiter_phys_held_count(&arbiter) == 0u);
    CHECK(!position_arbiter_apply_phys(&arbiter, 20u, true, &event));
    CHECK(position_arbiter_phys_held_count(&arbiter) == 1u);
    CHECK(position_arbiter_virt_held_count(&arbiter) == 1u);

    CHECK(!position_arbiter_apply_virt(&arbiter, 20u, false, &event));
    CHECK(position_arbiter_is_effective(&arbiter, 20u));
    CHECK(position_arbiter_apply_phys(&arbiter, 20u, false, &event));
    CHECK(!event.pressed);
    CHECK(!position_arbiter_is_effective(&arbiter, 20u));
}

static void test_release_all_virt_preserves_phys(void) {
    position_arbiter_t arbiter;
    position_arbiter_event_t events[POSITION_ARBITER_POSITION_COUNT];
    position_arbiter_event_t event;
    uint8_t written;

    position_arbiter_init(&arbiter);
    CHECK(position_arbiter_apply_virt(&arbiter, 2u, true, &event));
    CHECK(position_arbiter_apply_phys(&arbiter, 3u, true, &event));
    CHECK(!position_arbiter_apply_virt(&arbiter, 3u, true, &event));
    CHECK(position_arbiter_apply_virt(&arbiter, 4u, true, &event));

    written = position_arbiter_release_all_virt(&arbiter, events,
                                                (uint8_t)POSITION_ARBITER_POSITION_COUNT);
    CHECK(written == 2u);
    CHECK(events[0].position == 2u && !events[0].pressed);
    CHECK(events[1].position == 4u && !events[1].pressed);
    CHECK(position_arbiter_virt_held_count(&arbiter) == 0u);
    CHECK(position_arbiter_phys_held_count(&arbiter) == 1u);
    CHECK(!position_arbiter_is_effective(&arbiter, 2u));
    CHECK(position_arbiter_is_effective(&arbiter, 3u));
    CHECK(!position_arbiter_is_effective(&arbiter, 4u));

    // Purge sans émission (entrée HOST_KBD : notes déjà libérées localement).
    CHECK(position_arbiter_apply_virt(&arbiter, 5u, true, &event));
    CHECK(position_arbiter_release_all_virt(&arbiter, NULL, 0u) == 0u);
    CHECK(position_arbiter_virt_held_count(&arbiter) == 0u);
    CHECK(!position_arbiter_is_effective(&arbiter, 5u));

    // Rien à purger : aucun événement.
    CHECK(position_arbiter_release_all_virt(&arbiter, events,
                                            (uint8_t)POSITION_ARBITER_POSITION_COUNT) == 0u);
}

int main(void) {
    test_initial_state_and_invalid_positions();
    test_phys_only();
    test_overlap_phys_then_virt();
    test_overlap_virt_then_phys();
    test_release_all_virt_preserves_phys();

    printf("test_position_arbiter: %d verifications, %d echecs\n",
           g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
