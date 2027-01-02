/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * Portable core of the Lily58 OLED pets: the animals (lily58_pet.c), the world
 * around them (lily58_pet_world.c), drawing both (lily58_pet_render.c and
 * lily58_pet_scenery.c) and the compact scene packets. No Zephyr, no LVGL -
 * the same code runs in the firmware and in the browser preview
 * (config/build_oled_sim.py).
 *
 * The two portrait OLEDs side by side are a window of 64 x 128 pixels into a
 * wider world, seen slightly from above. Positions count from the left edge of
 * that window; the camera (lp_world.cam) says where in the world it is. Up to
 * LP_MAX_PETS animals roam it and play with each other.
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
 * 0..LP_MAX_PETS-1 is one pet, 3 the rest. That comes in two parts, told apart
 * by bit 31 of the second word: what moves (LP_PACKET_WORLD) and the slowly
 * changing surroundings (LP_PACKET_BACK). */
#define LP_PACKET_MARK 0x80000000u
#define LP_PACKET_WORLD LP_MAX_PETS
#define LP_PACKET_BACK (LP_MAX_PETS + 1)
#define LP_PACKET_KINDS (LP_MAX_PETS + 2)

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
    LP_CMD_SURPRISE = 24, /* something that fits the moment */
    LP_CMD_HIDE,          /* hide and seek with you */
    LP_CMD_HOLD,          /* keep this group together, or let animals come and go */
    LP_CMD_DIAL_LEFT = 27, /* the encoders move the laser pointer in steps */
    LP_CMD_DIAL_RIGHT,
    LP_CMD_DIAL_UP,
    LP_CMD_DIAL_DOWN,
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
    LP_LOAF,    /* lying around, eyes open */
    LP_DOZE,    /* a power nap; real sleep is LP_SLEEP */
    LP_SLIDE,   /* the penguin's way of running */
    LP_DIG,     /* digging, building or pulling */
    LP_SHAKE,   /* shivering, or shaking off the rain */
    LP_WAVE,
    LP_PHOTO,   /* striking a pose */
    LP_COVER,   /* paws over the ears */
    LP_STRETCH,
    LP_HIDE,    /* behind a bush */
    LP_GAPE,    /* looking up with an open mouth */
    LP_SHOUT,   /* through a megaphone */
    LP_BLOW,    /* blowing bubbles */
    LP_ACTION_COUNT
};

enum lp_facing { LP_DOWN, LP_UP, LP_LEFT, LP_RIGHT };
enum lp_look { LP_AHEAD, LP_LOOK_LEFT, LP_LOOK_RIGHT, LP_LOOK_UP, LP_LOOK_DOWN, LP_LOOK_CROSS };
enum lp_prop { LP_NO_PROP, LP_BALL, LP_CRITTER, LP_LASER, LP_ROPE };
enum lp_emote {
    LP_NO_EMOTE,
    LP_HEART,
    LP_BANG,
    LP_QUESTION,
    LP_NOTE,
    LP_SWEAT,
    LP_BOLT,
    LP_BATTERY,
    LP_MUTE,
    LP_ANGRY,
    LP_STAR,
    LP_EMOTE_COUNT
};

/* What a pet carries around. */
enum lp_carry { LP_NO_CARRY, LP_BONE, LP_FLOWER, LP_COIN, LP_STICK, LP_LENS, LP_CUP, LP_BUCKET };

/* What it wears. Everything up to LP_CROWN is earned by typing. */
enum lp_wear {
    LP_BARE,
    LP_BOW,
    LP_CAP,
    LP_BLOSSOM,
    LP_SCARF,
    LP_GLASSES,
    LP_PARTY_HAT,
    LP_BEANIE,
    LP_PHONES,
    LP_TOP_HAT,
    LP_WIZARD,
    LP_HALO,
    LP_CROWN,
    LP_UMBRELLA,
    LP_WEAR_COUNT
};

enum lp_place { LP_MEADOW, LP_BEACH, LP_FOREST, LP_ROOM, LP_PLACE_COUNT };
enum lp_weather {
    LP_CLEAR,
    LP_RAIN,
    LP_SNOW,
    LP_WIND,
    LP_STORM,
    LP_RAINBOW,
    LP_FOG,
    LP_WEATHER_COUNT
};

/* What the weather leaves behind; it builds up and goes away slowly. */
enum lp_ground { LP_DRY, LP_WHITE_1, LP_WHITE_2, LP_WHITE_3, LP_WET_1, LP_WET_2, LP_WET_3 };

/* Guests passing through. The last three only swim by the betta. */
enum lp_visitor {
    LP_NOBODY,
    LP_HEDGEHOG,
    LP_DUCKS,
    LP_MOLE,
    LP_GHOST,
    LP_UFO,
    LP_SNAIL,
    LP_SHOOTING_STAR,
    LP_BALLOON,
    LP_BIRDS,
    LP_TRAIN,
    LP_SHOAL,
    LP_TURTLE,
    LP_SUBMARINE,
    LP_PLANE, /* of paper: something was sent */
    LP_TWISTER,
    LP_VISITOR_COUNT
};

/* The one thing standing on the ground. */
enum lp_mark {
    LP_NO_MARK,
    LP_MOUND, /* somebody buried a bone */
    LP_SNOW_1,
    LP_SNOW_2,
    LP_SNOWMAN,
    LP_SAND_1,
    LP_SAND_2,
    LP_CASTLE,
    LP_PUDDLE,
    LP_PEEL,
    LP_CHEST_OPEN,
    LP_CHEST,
    LP_GIFT,
    LP_GIFT_OPEN,
    LP_BUSH,
    LP_FIRE,
    LP_EGG, /* something new ... */
    LP_CHICK,
    LP_PRINTER,
    LP_SMOKE, /* a bush struck by lightning, down to the last ember */
    LP_BLAZE_1,
    LP_BLAZE_2,
    LP_BLAZE_3,
    LP_SPROUT, /* and what grows there afterwards */
    LP_MARK_COUNT
};

/* What the person at the keyboard is doing, as bits of lp_input.work. */
enum lp_work {
    LP_WORK_SAVE,
    LP_WORK_UNDO,
    LP_WORK_COPY,
    LP_WORK_CUT,
    LP_WORK_PASTE,
    LP_WORK_PHOTO,
    LP_WORK_LOUDER,
    LP_WORK_QUIETER,
    LP_WORK_MUTE,
    LP_WORK_MUSIC,
    LP_WORK_CAPS,
    LP_WORK_REDO,
    LP_WORK_FIND,
    LP_WORK_ALL,
    LP_WORK_NEW,
    LP_WORK_CLOSE,
    LP_WORK_PRINT,
    LP_WORK_SEND,
    LP_WORK_SWITCH,
    LP_WORK_LOCK,
    LP_WORK_DESKTOP,
    LP_WORK_ZOOM_IN,
    LP_WORK_ZOOM_OUT,
    LP_WORK_ESCAPE,
    LP_WORK_COUNTING, /* six digits in a row */
    LP_WORK_ASK,
    LP_WORK_EXCLAIM,
    LP_WORK_SMILE,
    LP_WORK_FROWN,
    LP_WORK_LAUGH,
    LP_WORK_HEARTS,
    LP_WORK_COUNT
};

/* Things that happen once in a while. */
enum lp_nature { LP_LIGHTNING, LP_EARTHQUAKE, LP_METEORS, LP_AURORA, LP_WHIRL, LP_NATURE_COUNT };

/* What a word on the list is about, see lily58_pet_keys.c. */
enum lp_said {
    LP_SAID_NAME, /* arg: lp_species */
    LP_SAID_HELLO,
    LP_SAID_LOVE,
    LP_SAID_LAUGH,
    LP_SAID_BRAVO,
    LP_SAID_SAD,
    LP_SAID_TIRED,
    LP_SAID_FOOD,
    LP_SAID_COFFEE,
    LP_SAID_PARTY,
    LP_SAID_BIRTHDAY,
    LP_SAID_MUSIC,
    LP_SAID_WEATHER, /* arg: lp_weather */
    LP_SAID_NIGHT,
    LP_SAID_PLACE,   /* arg: lp_place */
    LP_SAID_VISITOR, /* arg: lp_visitor */
    LP_SAID_BALL,
    LP_SAID_BUG,
    LP_SAID_MAGIC,
    LP_SAID_MEETING,
    LP_SAID_FIRE,
    LP_SAID_GIFT,
    LP_SAID_NATURE, /* arg: lp_nature */
    LP_SAID_COUNT
};

struct lp_word {
    const char *text;
    uint8_t said, arg;
};

#define LP_MAX_WORDS 160
extern const struct lp_word lp_words[];
extern const int lp_word_count;

/* Recognises shortcuts, signs, rhythm and words, one key press at a time. */
struct lp_keys {
    uint8_t fitted[LP_MAX_WORDS]; /* letters of each word typed so far */
    uint16_t last;
    uint8_t same, digits;
    char sign;
};

/* What one key press meant. */
struct lp_news {
    uint32_t work; /* one bit per lp_work */
    uint8_t word;  /* number in lp_words + 1 */
    uint8_t arrow; /* lp_look, 0 = no arrow key */
    bool beat;     /* the same key again and again */
    bool typed, enter, backspace;
};

/* page and code: HID usage; mods: the HID modifier byte */
void lp_keys_press(struct lp_keys *keys, uint16_t page, uint16_t code, uint8_t mods,
                   struct lp_news *news);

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
    int8_t x; /* feet position in the window, -32..95: may be out of sight */
    uint8_t y;
    uint8_t z; /* height above the floor, 0..31 */
    uint8_t look;
    uint8_t emote;
    uint8_t wear;
    uint8_t carry;
    uint8_t extra; /* hamster: full cheeks, tama: disguise + 1, betta: bubble nest */
};

/* Everything else that moves. */
struct lp_world {
    uint8_t present; /* one bit per pet slot */
    uint8_t paws;    /* bit 0: key on the left half, bit 1: right half */
    uint8_t prop;
    int8_t prop_x; /* like lp_pose.x */
    uint8_t prop_y;
    uint8_t prop_z; /* even values 0..30 */
    uint8_t prop_frame;
    uint8_t status; /* status screen selected */
    uint8_t nap;    /* sent to bed on purpose */
    uint8_t twin;   /* slot + 1 of the pet that has a double */
    uint8_t flash;  /* somebody takes a picture */
    uint8_t hold;   /* this group stays together */
    uint8_t marked; /* everything is selected */
    uint8_t close;  /* slot + 1 of the pet with its nose at the glass */
    uint8_t tiny;
    uint8_t quake;
    uint8_t ground; /* lp_ground */
    int16_t cam;    /* world x of the left edge of the window */
    int16_t anchor; /* where the camera was when the visitor came */
};

/* The surroundings. Both halves work out the details from these few numbers. */
struct lp_back {
    uint8_t place;
    uint8_t weather;
    uint8_t hour;    /* 0..63, see lp_is_night() */
    uint8_t garden;  /* 0..31, grows with every key typed */
    uint8_t visitor;
    uint8_t visit_t; /* its time in units of 32 ticks */
    uint8_t aim;     /* where the visitor is heading, 0..3 */
    uint8_t mark;
    int16_t mark_x; /* world x; inside struct lp_game counted from the window */
    uint8_t mark_y;
    uint8_t energy; /* 0..100 */
    uint8_t mood;   /* 0..100 */
};

/* One frame. This is what crosses the split link, packet by packet. */
struct lp_scene {
    struct lp_world world;
    struct lp_back back;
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
    int8_t dial_x, dial_y; /* encoder steps for the laser */
    bool stroke;           /* the stroking key is held down */
    uint32_t work;         /* one bit per lp_work */
    uint8_t word;          /* number in lp_words + 1, 0 = none */
    uint8_t arrow;         /* lp_look */
    bool beat;
    bool linked;   /* both halves can show the world */
    bool host_connected;
    bool usb_output; /* the keyboard types over USB, not Bluetooth */
    bool charging;
    uint8_t profile; /* Bluetooth profile 0..4 */
    uint8_t battery; /* percent, 0 = unknown */
};

#define LP_DEEDS 13 /* things a pet can do by itself, enum lp_deed */
#define LP_GAMES 14 /* games for two or three, enum lp_social */
#define LP_PAIRS (LP_SPECIES_COUNT * (LP_SPECIES_COUNT - 1) / 2)

struct lp_pet {
    uint8_t species, action, goal, facing, look, z;
    uint8_t emote, emote_t;
    uint8_t zoom_left, caught, jump_h, from_z, to_z;
    bool in_game;
    uint8_t wear, carry, extra;
    uint8_t loan; /* worn for a while only */
    uint16_t loan_t, extra_t;
    uint8_t vigor; /* 0..100, a nap brings it back */
    uint16_t tired;
    uint32_t did[LP_DEEDS]; /* when it last did what */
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
    uint8_t prop, kicks, perch, perch_t; /* perch: slot + 1 the butterfly sits on */
    int16_t prop_x, prop_y, prop_z;     /* 1/16 pixel */
    int16_t prop_vx, prop_vy;
    uint16_t prop_life, roll;

    uint8_t mood;
    uint16_t key_acc, snack_keys;

    /* typing */
    uint16_t quiet_ticks; /* since the last typed character */
    uint16_t calm_ticks;  /* since the last key or command */
    uint16_t session;     /* ticks left of joining in */
    uint8_t typist;       /* slot + 1 */
    uint8_t last_typist, last_stroked;
    uint8_t oops, last_side, paws;
    bool stroking;
    bool typed_before;

    /* two pets playing together */
    uint8_t game, game_step;
    uint8_t players, player[LP_MAX_PETS]; /* who takes part, in turn order */
    uint16_t game_t, game_cool;
    uint32_t played[LP_GAMES]; /* when each game was last played */
    uint8_t bond[LP_PAIRS];    /* 0 rivals .. 15 best friends */

    /* hide and seek with the person at the keyboard */
    uint8_t seek, seek_slot;
    uint16_t seek_t;

    /* the world around them */
    struct lp_back back;
    uint16_t hour_t, weather_t, mark_t, visit_t, visit_cool;
    uint32_t place_t;
    uint32_t visited[LP_VISITOR_COUNT];
    bool bone; /* buried somewhere */
    int16_t bone_x;
    uint8_t bone_y;
    struct { /* what a chest or a bush stands in front of for a moment */
        int16_t x;
        uint8_t mark, y;
        uint16_t t;
    } under;
    uint8_t lifted;   /* slot + 1 in the beam of the ufo */
    uint8_t surprise; /* counts the surprises */

    /* the camera, and outings from one place to the next */
    int16_t cam, cam_acc, anchor; /* cam_acc: 1/16 pixels still to go */
    int16_t fish_x;               /* where the betta was, in the world */
    int16_t view_x;               /* and where in the window it belongs, 1/16 pixel */
    uint8_t frame;                /* the screen the camera keeps it on */
    uint8_t trip, trip_to, trip_wish, later;
    int8_t trip_dir;
    uint8_t column[LP_MAX_PETS], marchers, late;
    uint16_t trip_t;
    uint32_t been[LP_PLACE_COUNT];

    /* who comes and goes */
    bool hold;
    uint16_t swap_t;
    uint32_t met[LP_SPECIES_COUNT];

    /* what the person at the keyboard does */
    uint16_t work_cool[LP_WORK_COUNT];
    uint16_t rewind, twin_t, flash_t, loud, speed, race_cool;
    uint32_t work_run; /* ticks without a real break */
    uint8_t twin;
    uint16_t word_cool[LP_SAID_COUNT];
    uint8_t marked_t, close, close_t, tiny_t, quake_t, forward, frozen;
    uint8_t arrow, arrow_t, arrow_n, beats, beat_t;
    uint16_t burst, clap_cool; /* keys typed in one go */
    bool party_due;            /* another thousand keys */

    /* weather on the ground, and nature at its wildest */
    uint8_t ground, hits, twirl, meteors;
    uint16_t ground_t, strike_t, nature_t;

    /* growing and collecting */
    uint32_t typed_total;
    uint8_t unlocked;
    uint8_t gift; /* lp_wear still wrapped up */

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
    uint8_t present, prop, prop_y, prop_z;
    int16_t prop_x, cam;
    uint8_t visitor, mark, close_t, strike;
    uint16_t visit_t; /* the visitor's clock, in ticks */
    struct {
        int16_t x, print_x;
        uint8_t species, extra, y, z, print_y, foot, land;
    } pet[LP_MAX_PETS];
    struct {
        int16_t x;
        uint8_t y, ttl;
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
/* Carry on with what another half was showing. */
void lp_game_adopt(struct lp_game *game, const struct lp_scene *scene);

/* Friendships, the garden and everything earned, to be kept in flash. */
#define LP_MEMORY_SIZE (6 + (LP_PAIRS + 1) / 2)
void lp_game_remember(const struct lp_game *game, uint8_t memory[LP_MEMORY_SIZE]);
void lp_game_recall(struct lp_game *game, const uint8_t *memory, int size);

void lp_scene_pack(const struct lp_scene *scene, int kind, uint32_t *first, uint32_t *second);
/* LP_PACKET_*, or -1 for something else. */
int lp_packet_kind(uint32_t first, uint32_t second);
/* Returns the packet kind it filled in, or -1 for something else. */
int lp_scene_unpack(struct lp_scene *scene, uint32_t first, uint32_t second);

void lp_fx_step(struct lp_fx *fx, const struct lp_scene *scene);

/* fb receives LP_FB_SIZE bytes (row major, 1 = lit) for one portrait screen. */
void lp_render(uint8_t *fb, const struct lp_scene *scene, const struct lp_fx *fx, uint8_t side,
               bool linked);
