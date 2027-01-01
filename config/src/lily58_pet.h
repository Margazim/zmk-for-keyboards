/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * Portable core of the Lily58 OLED pet: simulation, rendering and the compact
 * scene packet. No Zephyr, no LVGL - the same code runs in the firmware and in
 * the browser preview (config/build_oled_sim.py).
 *
 * World: seen slightly from above, 64 x 128 pixels = the two portrait OLEDs
 * side by side. The pet roams it freely in both directions.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define LP_SCREEN_W 32
#define LP_SCREEN_H 128
#define LP_FB_SIZE (LP_SCREEN_W * LP_SCREEN_H)
#define LP_TICK_MS 100

/* A scene packet has bit 31 of the first word set, a stats packet bit 30.
 * Smaller first words are screen mode commands. */
#define LP_PACKET_SCENE 0x80000000u
#define LP_PACKET_STATS 0x40000000u

enum lp_species { LP_CAT, LP_CAPY, LP_FROG, LP_HAM, LP_BANANA, LP_TAMA, LP_SPECIES_COUNT };

enum lp_action {
    LP_IDLE,
    LP_WALK,
    LP_RUN,
    LP_SIT,
    LP_GROOM,
    LP_SLEEP,
    LP_WAKE,
    LP_YAWN,
    LP_JUMP,
    LP_HAPPY,
    LP_EAT,
    LP_SPECIAL,
    LP_DANCE,
    LP_TAP,
    LP_SWIPE,
    LP_POUNCE, /* 16 actions: 4 bits in the packet */
};

enum lp_facing { LP_DOWN, LP_UP, LP_LEFT, LP_RIGHT };
enum lp_look { LP_AHEAD, LP_LOOK_LEFT, LP_LOOK_RIGHT, LP_LOOK_UP, LP_LOOK_DOWN, LP_LOOK_CROSS };
enum lp_prop { LP_NO_PROP, LP_BALL, LP_CRITTER, LP_SNACK };
enum lp_emote {
    LP_NO_EMOTE,
    LP_HEART,
    LP_BANG,
    LP_QUESTION,
    LP_NOTE,
    LP_SWEAT,
    LP_BOLT,
    LP_BATTERY,
};

/* Everything needed to draw one frame. This is what crosses the split link. */
struct lp_scene {
    uint8_t species;
    uint8_t action;
    uint8_t facing;
    uint8_t t; /* action tick, 0..63 */
    uint8_t x; /* feet position, world coordinates */
    uint8_t y;
    uint8_t z; /* height above the floor, 0..31 */
    uint8_t look;
    uint8_t paws; /* bit 0: key on the left half, bit 1: right half */
    uint8_t emote;
    uint8_t prop;
    uint8_t prop_x;
    uint8_t prop_y;
    uint8_t prop_z; /* even values 0..30 */
    uint8_t prop_frame;
};

/* What happened since the previous tick. */
struct lp_input {
    uint8_t keys_left;
    uint8_t keys_right;
    uint8_t enters;
    uint8_t backspaces;
    bool linked; /* both halves can show the world */
    bool host_connected;
    bool charging;
    uint8_t battery; /* percent, 0 = unknown */
};

struct lp_game {
    struct lp_scene scene;
    uint32_t rng;
    uint8_t side; /* 0 = left screen, 1 = right screen */
    bool linked;

    int16_t x, y; /* 1/16 pixel */
    int16_t tx, ty;
    int16_t from_x, to_x;
    uint8_t species, action, goal, facing, look, z;
    uint16_t t, len;
    uint8_t emote, emote_t;

    uint8_t prop;
    int16_t prop_x, prop_y, prop_z; /* 1/16 pixel */
    int16_t prop_vx, prop_vy, prop_vz;
    uint16_t prop_life, roll;
    uint8_t hits, bites, perch_t, caught;

    uint8_t energy, mood; /* 0..100 */
    uint16_t energy_acc, key_acc, snack_keys, nag;
    uint16_t idle_ticks, tap_ticks;
    uint8_t hype, oops, last_side, zoom_left;
    bool was_charging;
};

struct lp_particle {
    int16_t x, y;
    int8_t vx, vy;
    uint8_t ttl, kind;
};

/* Purely cosmetic memory of one screen (footprints, dust, hearts, ...). */
struct lp_fx {
    uint32_t clock;
    struct lp_scene prev;
    struct {
        uint8_t x, y, ttl;
    } prints[10];
    struct lp_particle parts[16];
    uint8_t next_print, next_part, foot, land;
    uint8_t print_x, print_y;
    bool primed;
};

void lp_game_init(struct lp_game *game, uint32_t seed, uint8_t side, bool linked);
void lp_game_set_species(struct lp_game *game, uint8_t species);
void lp_game_step(struct lp_game *game, const struct lp_input *input);

void lp_scene_pack(const struct lp_scene *scene, uint32_t *first, uint32_t *second);
void lp_scene_unpack(struct lp_scene *scene, uint32_t first, uint32_t second);

void lp_fx_step(struct lp_fx *fx, const struct lp_scene *scene);

/* fb receives LP_FB_SIZE bytes (row major, 1 = lit) for one portrait screen. */
void lp_render(uint8_t *fb, const struct lp_scene *scene, const struct lp_fx *fx, uint8_t side,
               bool linked, bool low_battery);
