/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * Layout and helpers shared by the simulation and the renderer.
 */

#pragma once

#include "lily58_pet.h"

#define PET_HALF 12 /* horizontal room a pet needs on each side */
#define PET_MIN_Y 30
#define PET_MAX_Y 122

static inline int iabs(int v) { return v < 0 ? -v : v; }
static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }
static inline int iclamp(int v, int lo, int hi) { return imax(lo, imin(hi, v)); }

/* ---------- chance ---------- */

static inline uint32_t rnd(struct lp_game *g) {
    g->rng ^= g->rng << 13;
    g->rng ^= g->rng >> 17;
    g->rng ^= g->rng << 5;
    return g->rng;
}

static inline int rndn(struct lp_game *g, int n) { return (int)(rnd(g) % (uint32_t)n); }
static inline int between(struct lp_game *g, int lo, int hi) { return lo + rndn(g, hi - lo + 1); }
static inline bool chance(struct lp_game *g, int percent) { return rndn(g, 100) < percent; }

/* Draws from a weighted list, and makes what was not seen for a while up to
 * sixteen times as likely. This is what keeps the pets from repeating
 * themselves. Returns -1 if every weight is 0. */
int lp_pick_fresh(struct lp_game *g, const uint8_t *weight, const uint32_t *last, int n,
                  uint32_t stale_after);

/* ---------- where things stand ---------- */

/* The fish and the bird are always seen from the side, facing left or right. */
static inline bool lp_in_profile(uint8_t species) {
    return species == LP_BETTA || species == LP_PARROT;
}

/* These like it wet and need no umbrella. */
static inline bool lp_loves_rain(uint8_t species) {
    return species == LP_FROG || species == LP_AXOLOTL || species == LP_CAPY ||
           species == LP_PENGUIN || species == LP_BETTA;
}

static inline bool lp_is_night(uint8_t hour) { return hour >= 42; }
static inline bool lp_is_dusk(uint8_t hour) { return hour < 4 || (hour >= 38 && hour < 42); }

/* Where the toy of a pet slot (box, hot spring, wheel, ...) stands: pet feet.
 * With both screens the first two toys are always there; others pop up only
 * while their owner plays with them, so the meadow does not get crowded. */
static inline int toys_on_show(bool linked) { return linked ? 2 : 1; }

static inline void toy_spot(int slot, uint8_t side, bool linked, int *x, int *y) {
    if (linked) {
        *x = slot == 1 ? LP_SCREEN_W + 16 : 16;
        *y = slot == 2 ? 96 : 56;
    } else {
        *x = side * LP_SCREEN_W + 16;
        *y = slot == 0 ? 56 : slot == 1 ? 96 : 40;
    }
}

/* The beds stand in the house, and nowhere else. */
static inline void bed_spot(int slot, uint8_t side, bool linked, int *x, int *y) {
    if (linked) {
        *x = slot == 1 ? 16 : LP_SCREEN_W + 16;
        *y = slot == 2 ? 80 : 114;
    } else {
        *x = side * LP_SCREEN_W + 16;
        *y = 114 - slot * 32;
    }
}

/* ---------- the map ----------
 *
 * On land the four places lie in a row, each as wide as the window, with a bit
 * of path in between: home, the meadow, the forest and the beach. The betta has
 * a tank of its own, four windows wide. */
#define PLACE_STEP 96
#define LAND_W (3 * PLACE_STEP + 2 * LP_SCREEN_W)
#define TANK_W 256
#define TANK_NEST 48 /* under the surface, above the first leaf */

static inline int lp_place_origin(uint8_t place) {
    static const uint8_t order[LP_PLACE_COUNT] = {
        [LP_ROOM] = 0, [LP_MEADOW] = 1, [LP_FOREST] = 2, [LP_BEACH] = 3};
    return order[place % LP_PLACE_COUNT] * PLACE_STEP;
}

/* the broad leaves the betta sleeps on */
#define TANK_LEAVES 2
static inline int lp_tank_leaf(int i) { return i == 0 ? 48 : 160; }

/* ---------- the world, lily58_pet_world.c ---------- */

bool lp_aquarium(const struct lp_game *g);
static inline bool lp_blazing(const struct lp_game *g) {
    return g->back.mark >= LP_BLAZE_1 && g->back.mark <= LP_BLAZE_3;
}
uint16_t lp_visit_length(uint8_t visitor);
/* Where a visitor is t ticks after it arrived; x may be off screen. */
void lp_visit_spot(uint8_t visitor, int t, int aim, int *x, int *y);

void lp_world_init(struct lp_game *g);
void lp_world_step(struct lp_game *g);
void lp_world_weather(struct lp_game *g, uint8_t weather);
void lp_world_place(struct lp_game *g, uint8_t place);
bool lp_world_invite(struct lp_game *g); /* somebody who fits place and time */
void lp_world_mark(struct lp_game *g, uint8_t mark, int x, int y, uint16_t ticks);
uint8_t lp_garden_level(uint32_t typed);
