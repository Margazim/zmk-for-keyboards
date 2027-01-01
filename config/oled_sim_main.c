/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * WebAssembly entry points for the browser preview. It runs the very same pet
 * core as the firmware and mimics the two halves: the left one simulates and
 * packs the scene, the right one unpacks and draws it. Not part of the firmware.
 * Rebuild with: python config/build_oled_sim.py
 */

#include <stddef.h>
#include <stdint.h>

#include "src/lily58_pet.c"

#define EXPORT(name) __attribute__((export_name(#name))) name

/* freestanding build: the compiler may still emit calls to these */
void *memset(void *dst, int value, size_t n) {
    volatile unsigned char *p = dst;
    while (n--) {
        *p++ = (unsigned char)value;
    }
    return dst;
}

void *memcpy(void *dst, const void *src, size_t n) {
    volatile unsigned char *p = dst;
    const unsigned char *q = src;
    while (n--) {
        *p++ = *q++;
    }
    return dst;
}

static struct lp_game central, standalone;
static struct lp_scene remote;
static struct lp_fx fx_left, fx_right;
static uint8_t frames[2][LP_FB_SIZE];
static bool was_linked;

void EXPORT(sim_init)(uint32_t seed) {
    static const struct lp_fx no_fx;
    lp_game_init(&central, seed, 0, true);
    lp_game_init(&standalone, seed * 7u + 3u, 1, false);
    remote = central.scene;
    fx_left = no_fx;
    fx_right = no_fx;
    was_linked = true;
}

/* one firmware tick (LP_TICK_MS) */
void EXPORT(sim_tick)(int species, int keys_left, int keys_right, int enters, int backspaces,
                      int linked, int host, int charging, int battery) {
    struct lp_input in = {0};
    in.keys_left = (uint8_t)keys_left;
    /* right hand keys only reach the central half over the split link */
    in.keys_right = (uint8_t)(linked ? keys_right : 0);
    in.enters = (uint8_t)enters;
    in.backspaces = (uint8_t)backspaces;
    in.linked = linked != 0;
    in.host_connected = host != 0;
    in.charging = charging != 0;
    in.battery = (uint8_t)battery;

    lp_game_set_species(&central, (uint8_t)species);
    lp_game_step(&central, &in);

    if (linked) {
        uint32_t first, second;
        lp_scene_pack(&central.scene, &first, &second);
        lp_scene_unpack(&remote, first, second);
    } else {
        struct lp_input own = {0};
        own.keys_right = (uint8_t)keys_right;
        own.host_connected = true;
        own.charging = charging != 0;
        own.battery = (uint8_t)battery;
        if (was_linked) {
            standalone.energy = central.energy;
            standalone.mood = central.mood;
        }
        lp_game_set_species(&standalone, (uint8_t)species);
        lp_game_step(&standalone, &own);
        remote = standalone.scene;
    }
    was_linked = linked != 0;

    bool low = battery > 0 && battery < 20;
    lp_fx_step(&fx_left, &central.scene);
    lp_fx_step(&fx_right, &remote);
    lp_render(frames[0], &central.scene, &fx_left, 0, linked != 0, low);
    lp_render(frames[1], &remote, &fx_right, 1, linked != 0, low);
}

const uint8_t *EXPORT(sim_frame)(int side) { return frames[side & 1]; }

/* for the captions under the preview */
int EXPORT(sim_action)(int side) { return side ? remote.action : central.scene.action; }
int EXPORT(sim_x)(int side) { return side ? remote.x : central.scene.x; }
int EXPORT(sim_energy)(void) { return central.energy; }
int EXPORT(sim_mood)(void) { return central.mood; }
