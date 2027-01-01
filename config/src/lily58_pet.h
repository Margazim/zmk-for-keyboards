/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * Portable core of the Lily58 OLED pets: simulation (lily58_pet.c), rendering
 * (lily58_pet_render.c) and the compact scene packets. No Zephyr, no LVGL -
 * the same code runs in the firmware and in the browser preview
 * (config/build_oled_sim.py).
 *
 * World: seen slightly from above, 64 x 128 pixels = the two portrait OLEDs
 * side by side. Up to LP_MAX_PETS animals roam it and play with each other.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#define LP_SCREEN_W 32
#define LP_SCREEN_H 128
#define LP_FB_SIZE (LP_SCREEN_W * LP_SCREEN_H)
#define LP_TICK_MS 100

#define LP_MAX_PETS 3

/* A data packet has bit 31 of the first word set. Bits 29..30 name its content:
 * 0..LP_MAX_PETS-1 is one pet, LP_PACKET_WORLD everything else. */
#define LP_PACKET_MARK 0x80000000u
#define LP_PACKET_WORLD LP_MAX_PETS
#define LP_PACKET_KINDS (LP_MAX_PETS + 1)

enum lp_species {
    LP_CAT,
    LP_CAPY,
    LP_FROG,
    LP_HAM,
    LP_BANANA,
    LP_TAMA,
    LP_DOG,
    LP_BUNNY,
    LP_PENGUIN,
    LP_AXOLOTL,
    LP_PARROT,
    LP_BETTA,
    LP_SPECIES_COUNT
};

/* What a key on the adjust layer can ask for. The numbers are the parameters of
 * &oled_action in lily58.keymap - keep both in sync. */
enum lp_command {
    LP_CMD_CAT = 0, /* species keys add the animal, or send it home again */
    LP_CMD_CAPY,
    LP_CMD_FROG,
    LP_CMD_HAM,
    LP_CMD_BANANA,
    LP_CMD_TAMA,
    LP_CMD_STATUS = 6, /* status screen on/off */
    LP_CMD_DOG = 7,
    LP_CMD_BUNNY,
    LP_CMD_PENGUIN,
    LP_CMD_AXOLOTL,
    LP_CMD_FEED = 11,
    LP_CMD_STROKE,
    LP_CMD_BALL,
    LP_CMD_PLAY,
    LP_CMD_CALL,
    LP_CMD_PARTY,
    LP_CMD_SLEEP, /* to bed / wake up */
    LP_CMD_UP = 18, /* steer the laser pointer */
    LP_CMD_DOWN,
    LP_CMD_LEFT,
    LP_CMD_RIGHT,
    LP_CMD_PARROT = 22,
    LP_CMD_BETTA,
    LP_CMD_COUNT
};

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
    LP_POUNCE,
    LP_PETTED,
    LP_ACTION_COUNT
};

enum lp_facing { LP_DOWN, LP_UP, LP_LEFT, LP_RIGHT };
enum lp_look { LP_AHEAD, LP_LOOK_LEFT, LP_LOOK_RIGHT, LP_LOOK_UP, LP_LOOK_DOWN, LP_LOOK_CROSS };
enum lp_prop { LP_NO_PROP, LP_BALL, LP_CRITTER, LP_LASER };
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

/* Things happening to the keyboard. The pets show them themselves: a hop, a
 * puzzled look, a little bubble above the head - never a sign or a HUD. */
enum lp_event {
    LP_EV_USB_IN,
    LP_EV_USB_OUT,
    LP_EV_BT_ON,
    LP_EV_BT_OFF,
    LP_EV_BATTERY,
    LP_EV_SPLIT_LOST,
    LP_EV_SPLIT_BACK,
};

/* Everything needed to draw one pet. */
struct lp_pose {
    uint8_t species;
    uint8_t action;
    uint8_t facing;
    uint8_t t; /* action tick, 0..63 */
    uint8_t x; /* feet position, world coordinates */
    uint8_t y;
    uint8_t z; /* height above the floor, 0..31 */
    uint8_t look;
    uint8_t emote;
};

/* Everything else on screen. */
struct lp_world {
    uint8_t present; /* one bit per pet slot */
    uint8_t paws;    /* bit 0: key on the left half, bit 1: right half */
    uint8_t prop;
    uint8_t prop_x;
    uint8_t prop_y;
    uint8_t prop_z; /* even values 0..30 */
    uint8_t prop_frame;
    uint8_t status; /* status screen selected */
    uint8_t nap;    /* sent to bed on purpose */
    uint8_t energy; /* 0..100 */
    uint8_t mood;   /* 0..100 */
};

/* One frame. This is what crosses the split link, packet by packet. */
struct lp_scene {
    struct lp_world world;
    struct lp_pose pet[LP_MAX_PETS];
};

/* What happened since the previous tick. */
struct lp_input {
    uint8_t keys_left; /* key presses per half, for the typing paws */
    uint8_t keys_right;
    uint8_t typed; /* presses that send a character: these mean "typing" */
    uint8_t enters;
    uint8_t backspaces;
    uint8_t steer; /* held laser keys: bit 0 up, 1 down, 2 left, 3 right */
    bool linked;   /* both halves can show the world */
    bool host_connected;
    bool usb_output; /* the keyboard types over USB, not Bluetooth */
    bool charging;
    uint8_t profile; /* Bluetooth profile 0..4 */
    uint8_t battery; /* percent, 0 = unknown */
};

struct lp_pet {
    uint8_t species, action, goal, facing, look, z;
    uint8_t emote, emote_t;
    uint8_t zoom_left, caught, jump_h;
    bool in_game;
    int16_t x, y; /* 1/16 pixel */
    int16_t tx, ty;
    int16_t from_x, from_y, to_x, to_y;
    uint16_t t, len, tap_ticks;
    uint16_t age; /* order of arrival: the oldest pet makes room first */
};

struct lp_game {
    struct lp_scene scene;
    uint32_t rng;
    uint8_t side; /* 0 = left screen, 1 = right screen */
    bool linked;

    struct lp_pet pet[LP_MAX_PETS];
    uint8_t present;
    uint16_t arrivals;

    /* the one thing lying or flying around */
    uint8_t prop, hits, perch, perch_t; /* perch: slot + 1 the butterfly sits on */
    int16_t prop_x, prop_y, prop_z;     /* 1/16 pixel */
    int16_t prop_vx, prop_vy;
    uint16_t prop_life, roll;

    uint8_t energy, mood;
    uint16_t energy_acc, key_acc, snack_keys;

    /* typing */
    uint16_t quiet_ticks; /* since the last typed character */
    uint16_t calm_ticks;  /* since the last key or command */
    uint16_t session;     /* ticks left of joining in */
    uint8_t typist;       /* slot + 1 */
    uint8_t last_typist, last_stroked;
    uint8_t oops, last_side, paws;
    bool typed_before;

    /* two pets playing together */
    uint8_t game, game_step;
    uint8_t players, player[LP_MAX_PETS]; /* who takes part, in turn order */
    uint16_t game_t, game_cool;

    bool nap, status;

    /* who was here before the fish got its aquarium */
    uint8_t before[LP_MAX_PETS], before_n;

    /* keyboard status, to notice changes */
    bool was_charging, was_host, was_usb, was_low;
    uint8_t was_profile;
    uint16_t host_remind, battery_remind;
    uint32_t clock;
};

struct lp_particle {
    int16_t x, y;
    int8_t vx, vy;
    uint8_t ttl, kind;
};

/* Purely cosmetic memory of one screen (footprints, dust, hearts, ...). */
struct lp_fx {
    uint32_t clock;
    bool primed;
    uint8_t present, prop, prop_x, prop_y, prop_z;
    struct {
        uint8_t species, z, print_x, print_y, foot, land;
    } pet[LP_MAX_PETS];
    struct {
        uint8_t x, y, ttl;
    } prints[16];
    struct lp_particle parts[24];
    uint8_t next_print, next_part;
};

void lp_game_init(struct lp_game *game, uint32_t seed, uint8_t side, bool linked);
void lp_game_command(struct lp_game *game, uint8_t command);
void lp_game_step(struct lp_game *game, const struct lp_input *input);
void lp_game_event(struct lp_game *game, uint8_t event);

/* Which animals are around, oldest first. Returns how many. */
int lp_game_roster(const struct lp_game *game, uint8_t species[LP_MAX_PETS]);
void lp_game_restore(struct lp_game *game, const uint8_t *species, int count);

void lp_scene_pack(const struct lp_scene *scene, int kind, uint32_t *first, uint32_t *second);
/* Returns the packet kind it filled in, or -1 for something else. */
int lp_scene_unpack(struct lp_scene *scene, uint32_t first, uint32_t second);

void lp_fx_step(struct lp_fx *fx, const struct lp_scene *scene);

/* fb receives LP_FB_SIZE bytes (row major, 1 = lit) for one portrait screen. */
void lp_render(uint8_t *fb, const struct lp_scene *scene, const struct lp_fx *fx, uint8_t side,
               bool linked);
