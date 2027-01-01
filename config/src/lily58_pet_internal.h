/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * Layout shared by the simulation and the renderer.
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

/* The fish and the bird are always seen from the side, facing left or right. */
static inline bool lp_in_profile(uint8_t species) {
    return species == LP_BETTA || species == LP_PARROT;
}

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

static inline void bed_spot(int slot, uint8_t side, bool linked, int *x, int *y) {
    if (linked) {
        *x = slot == 1 ? 16 : LP_SCREEN_W + 16;
        *y = slot == 2 ? 80 : 114;
    } else {
        *x = side * LP_SCREEN_W + 16;
        *y = 114 - slot * 32;
    }
}
