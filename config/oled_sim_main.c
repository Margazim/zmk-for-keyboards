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

#include "src/lily58_pet_keys.c"
#include "src/lily58_pet.c"
#include "src/lily58_pet_world.c"
#include "src/lily58_pet_render.c"
#include "src/lily58_pet_scenery.c"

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
    for (int i = 0; i < LP_PACKET_KINDS; i++) {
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

static uint32_t work;
static struct lp_keys keys;
static uint8_t word, arrow;
static bool beat;
static int dial_x, dial_y;

/* shortcuts and media keys, one bit per lp_work */
void EXPORT(sim_work)(int bits) { work |= (uint32_t)bits; }
/* a real key press, with the HID codes the keyboard would send; returns the word it finished */
int EXPORT(sim_key)(int page, int code, int mods) {
    struct lp_news news;
    lp_keys_press(&keys, (uint16_t)page, (uint16_t)code, (uint8_t)mods, &news);
    work |= news.work;
    word = news.word ? news.word : word;
    arrow = news.arrow ? news.arrow : arrow;
    beat |= news.beat;
    return news.word;
}
int EXPORT(sim_letter)(int index, int at) { return index < lp_word_count ? lp_words[index].text[at] : -1; }
int EXPORT(sim_said)(int index) { return lp_words[index].said * 16 + lp_words[index].arg; }
void EXPORT(sim_word)(int index) { word = (uint8_t)(index + 1); }
void EXPORT(sim_nature)(int what) {
    if (central.back.place == LP_ROOM && !lp_aquarium(&central)) { /* the button should show something */
        lp_world_place(&central, LP_MEADOW);
    }
    (void)nature(&central, (uint8_t)what);
}
void EXPORT(sim_ground)(int ground) {
    central.ground = (uint8_t)ground;
    central.ground_t = 600;
}
/* the encoders on the adjust layer */
void EXPORT(sim_dial)(int dx, int dy) {
    dial_x += dx;
    dial_y += dy;
}
/* pretend this much has been typed: garden and clothes */
void EXPORT(sim_typed)(int keys) {
    uint8_t memory[LP_MEMORY_SIZE];
    lp_game_remember(&central, memory);
    for (int i = 0; i < 4; i++) {
        memory[2 + i] = (uint8_t)((uint32_t)keys >> (8 * i));
    }
    central.typed_total = 0;
    lp_game_recall(&central, memory, LP_MEMORY_SIZE);
}
/* set up a scene by hand, for looking at it */
void EXPORT(sim_scene)(int place, int weather, int hour) {
    lp_world_place(&central, (uint8_t)(place & 3));
    lp_world_weather(&central, (uint8_t)weather);
    central.back.hour = (uint8_t)hour;
}
void EXPORT(sim_visit)(int visitor, int aim) {
    central.back.visitor = (uint8_t)visitor;
    central.back.aim = (uint8_t)aim;
    central.visit_t = 0;
    central.anchor = central.cam;
}
int EXPORT(sim_play)(int game) {
    end_game(&central, false);
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(&central, i)) {
            start(&central.pet[i], LP_IDLE, 10);
            central.pet[i].goal = G_IDLE;
        }
    }
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(&central, i) && start_game(&central, &central.pet[i], (uint8_t)game)) {
            return 1;
        }
    }
    return 0;
}
int EXPORT(sim_do)(int slot, int deed) {
    return has(&central, slot) && do_deed(&central, &central.pet[slot], deed);
}
/* look somewhere else without moving anybody, for a panorama */
void EXPORT(sim_look)(int cam) {
    struct lp_scene there = central.scene;
    there.world.present &= (uint8_t)(lp_aquarium(&central) ? 7 : 0);
    there.world.cam = (int16_t)cam;
    there.pet[0].x = -32;
    there.pet[0].y = 20;
    there.back.visitor = 0;
    lp_render(frames[0], &there, &fx_left, 0, true);
    lp_render(frames[1], &there, &fx_left, 1, true);
}
/* a pose for the sprite sheet, straight into the picture */
void EXPORT(sim_pose)(int species, int action, int facing, int t, int wear, int carry, int extra) {
    static struct lp_scene still;
    static struct lp_fx calm;
    calm.clock = (uint32_t)t;
    still = central.scene;
    still.world = (struct lp_world){.present = 1};
    still.back.visitor = still.back.mark = 0;
    still.pet[0] = (struct lp_pose){.species = (uint8_t)species, .action = (uint8_t)action,
                                    .facing = (uint8_t)facing,   .t = (uint8_t)t,
                                    .x = 16,                     .y = 92,
                                    .wear = (uint8_t)wear,       .carry = (uint8_t)carry,
                                    .extra = (uint8_t)extra};
    lp_render(frames[0], &still, &calm, 0, true);
}

/* one firmware tick (LP_TICK_MS); flags: 1 linked, 2 host, 4 USB output, 8 charging,
 * 16 stroking key held */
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
    in.stroke = (flags & 16) != 0;
    in.work = work;
    in.word = word;
    in.arrow = arrow;
    in.beat = beat;
    word = arrow = 0;
    beat = false;
    in.dial_x = (int8_t)dial_x;
    in.dial_y = (int8_t)dial_y;
    work = 0;
    dial_x = dial_y = 0;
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
            lp_game_adopt(&standalone, &remote);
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
int EXPORT(sim_energy)(void) { return central.back.energy; }
int EXPORT(sim_mood)(void) { return central.mood; }
int EXPORT(sim_back)(int side, int what) { /* place, weather, hour, garden, visitor, mark */
    const struct lp_back *b = &(side ? &remote : &central.scene)->back;
    const uint8_t all[] = {b->place, b->weather, b->hour, b->garden, b->visitor, b->mark};
    return all[(unsigned)what % sizeof(all)];
}
int EXPORT(sim_hold)(void) { return central.hold; }
int EXPORT(sim_cam)(int side) { return (side ? &remote : &central.scene)->world.cam; }
int EXPORT(sim_trip)(int to) { return to < 0 ? central.trip : start_trip(&central, to); }
int EXPORT(sim_seek)(void) { return central.seek; }
