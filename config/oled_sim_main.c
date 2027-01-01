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
#include "src/lily58_pet_render.c"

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

/* the split link: every packet goes through pack and unpack */
static void transmit(void) {
    uint32_t first, second;
    lp_scene_pack(&central.scene, LP_PACKET_WORLD, &first, &second);
    lp_scene_unpack(&remote, first, second);
    for (int i = 0; i < LP_MAX_PETS; i++) {
        lp_scene_pack(&central.scene, i, &first, &second);
        lp_scene_unpack(&remote, first, second);
    }
}

void EXPORT(sim_init)(uint32_t seed) {
    static const struct lp_fx no_fx;
    static const struct lp_scene no_scene;
    lp_game_init(&central, seed, 0, true);
    lp_game_init(&standalone, seed * 7u + 3u, 1, false);
    remote = no_scene;
    transmit();
    fx_left = no_fx;
    fx_right = no_fx;
    was_linked = true;
}

/* a key of the adjust layer */
void EXPORT(sim_command)(int command) { lp_game_command(&central, (uint8_t)command); }

/* one firmware tick (LP_TICK_MS); flags: 1 linked, 2 host, 4 USB output, 8 charging */
void EXPORT(sim_tick)(int keys_left, int keys_right, int enters, int backspaces, int steer,
                      int flags, int profile, int battery) {
    bool linked = (flags & 1) != 0;
    struct lp_input in = {0};
    in.keys_left = (uint8_t)keys_left;
    /* right hand keys only reach the central half over the split link */
    in.keys_right = (uint8_t)(linked ? keys_right : 0);
    in.typed = (uint8_t)(in.keys_left + in.keys_right);
    in.enters = (uint8_t)enters;
    in.backspaces = (uint8_t)backspaces;
    in.steer = (uint8_t)steer;
    in.linked = linked;
    in.host_connected = (flags & 2) != 0;
    in.usb_output = (flags & 4) != 0;
    in.charging = (flags & 8) != 0;
    in.profile = (uint8_t)profile;
    in.battery = (uint8_t)battery;
    lp_game_step(&central, &in);

    if (linked) {
        transmit();
    } else {
        if (was_linked) { /* the right half carries on with the same animals */
            uint8_t species[LP_MAX_PETS];
            int n = 0;
            for (int i = 0; i < LP_MAX_PETS; i++) {
                if (remote.world.present & (1 << i)) {
                    species[n++] = remote.pet[i].species;
                }
            }
            lp_game_restore(&standalone, species, n);
            lp_game_event(&standalone, LP_EV_SPLIT_LOST);
        }
        struct lp_input own = {0};
        own.keys_right = (uint8_t)keys_right;
        own.typed = (uint8_t)keys_right;
        own.host_connected = true;
        own.charging = (flags & 8) != 0;
        own.battery = (uint8_t)battery;
        lp_game_step(&standalone, &own);
        remote = standalone.scene;
    }
    was_linked = linked;

    lp_fx_step(&fx_left, &central.scene);
    lp_fx_step(&fx_right, &remote);
    lp_render(frames[0], &central.scene, &fx_left, 0, linked);
    lp_render(frames[1], &remote, &fx_right, 1, linked);
}

const uint8_t *EXPORT(sim_frame)(int side) { return frames[side & 1]; }

/* for the captions under the preview and for the self test */
int EXPORT(sim_present)(int side) { return (side ? &remote : &central.scene)->world.present; }
int EXPORT(sim_status)(int side) { return (side ? &remote : &central.scene)->world.status; }
int EXPORT(sim_species)(int side, int slot) {
    return (side ? &remote : &central.scene)->pet[slot].species;
}
int EXPORT(sim_action)(int side, int slot) {
    return (side ? &remote : &central.scene)->pet[slot].action;
}
int EXPORT(sim_x)(int side, int slot) { return (side ? &remote : &central.scene)->pet[slot].x; }
int EXPORT(sim_y)(int side, int slot) { return (side ? &remote : &central.scene)->pet[slot].y; }
int EXPORT(sim_emote)(int side, int slot) {
    return (side ? &remote : &central.scene)->pet[slot].emote;
}
int EXPORT(sim_prop)(int side) { return (side ? &remote : &central.scene)->world.prop; }
int EXPORT(sim_game)(void) { return central.game; }
int EXPORT(sim_session)(void) { return central.session; }
int EXPORT(sim_energy)(void) { return central.energy; }
int EXPORT(sim_mood)(void) { return central.mood; }
