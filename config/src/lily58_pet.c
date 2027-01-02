/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * Behaviour of the Lily58 OLED pets (see lily58_pet.h). The world around them
 * lives in lily58_pet_world.c, the renderer in lily58_pet_render.c. All times
 * are in ticks of LP_TICK_MS (100 ms).
 */

#include <stddef.h>

#include "lily58_pet_internal.h"

#define Q(v) ((int16_t)((v) * 16))
#define PX(v) ((v) >> 4)

#define SLEEP_TICKS 3000 /* bedtime after 5 minutes without any key */
#define TYPE_SESSION 300 /* a pet joins in for 30 s when typing starts ... */
#define TYPE_PAUSE 300   /* ... and again only after a 30 s break */
#define SNACK_EVERY 150  /* typed characters per reward snack */
#define SPECIAL_TICKS 60
#define EAT_TICKS 36
#define PETTED_TICKS 30
#define PARTY_TICKS 60
#define LASER_TICKS 60
#define GAME_LIMIT 400
#define PASS_SHOTS 12 /* how often the ball is played in a rally */
#define BOOT_TICKS 50     /* do not react to the status settling after power up */
#define LINK_TICKS 150    /* ... or to the halves finding each other */
#define HOST_REMIND 600   /* puzzled while no computer is listening */
#define BATTERY_REMIND 1200 /* tired while the battery is low */
#define TIRED 25            /* below this vigor a pet takes a nap */
#define PLAY_MOOD 75        /* they keep themselves happy up to here, you do the rest */
#define KNOCK_TICKS 1500    /* after 2.5 quiet minutes somebody asks for you */
#define BREAK_TICKS 1800    /* three minutes without a key are a real break */
#define STRETCH_AFTER 30000 /* 50 minutes without one: time to stretch */
#define STRETCH_AGAIN 12000
#define FAST_TYPING 600     /* about 6 keys per second, see typing() */
#define LONG_BURST 250      /* this much typed in one go deserves applause */
#define MILESTONE 1000      /* keys between two little celebrations */

/* Why a pet is walking somewhere. */
enum lp_goal {
    G_IDLE,
    G_SLEEP,
    G_BALL,
    G_CRITTER,
    G_LASER,
    G_SPECIAL,
    G_TAP,
    G_CALL,
    G_GAME,
    G_DOZE,
    G_DIG,    /* the dog and its bone */
    G_BUILD,  /* a snowman or a sand castle */
    G_SPLASH, /* into the puddle */
    G_HOARD,
    G_SMELL,
    G_GAZE,
    G_VISIT,
    G_FRONT, /* to the glass, to you */
    G_SAVE,
    G_UNWRAP,
    G_LEAVE,
    G_HIDE,
    G_SEARCH, /* with a magnifying glass */
    G_POSE,   /* next to the printer */
    G_FEED, /* making room first, then the command happens */
    G_PARTY,
    G_PAT,
    G_UFO,
    G_TWIRL, /* caught by the whirlwind */
    G_FETCH, /* water, quick! */
    G_DOUSE,
    G_TRIP, /* marching to another place, see trip_step() */
};

/* What two or three pets can play together. */
enum lp_social {
    S_NONE,
    S_GREET,
    S_TAG,
    S_LEAP,
    S_PASS,
    S_DANCE,
    S_CUDDLE,
    S_PARADE,
    S_RACE,
    S_STACK, /* sitting on somebody's back */
    S_SEEK,
    S_GIFT,
    S_TUG,
    S_CAMP, /* around a fire at night */
    S_COUNT
};
_Static_assert(S_COUNT == LP_GAMES, "one entry per game in struct lp_game");

/* What a pet can do by itself. */
enum lp_deed {
    D_STROLL,
    D_ZOOM,
    D_IDLE,
    D_SIT,
    D_LOAF,
    D_GROOM,
    D_HOP,
    D_BALL,
    D_CRITTER,
    D_TOY,
    D_HABIT,   /* what only this species does, see habit() */
    D_OUTSIDE, /* something with the weather or the place, see outside() */
    D_VISIT,   /* saying hello to somebody passing by */
    D_COUNT
};
_Static_assert(D_COUNT == LP_DEEDS, "one entry per deed in struct lp_pet");

/* =========================================================================
 *  Personalities
 * ========================================================================= */

struct trait {
    uint8_t walk, run; /* 1/16 pixel per tick */
    uint8_t calm;      /* the pause between two things, ticks */
    uint8_t tire;      /* how fast it gets tired */
    uint8_t social;    /* percent: looks for company first */
    uint8_t deed[D_COUNT];
};

static const struct trait TRAITS[LP_SPECIES_COUNT] = {
    /*            walk run calm tire social  stroll zoom idle sit loaf groom hop ball critter toy habit outside visit */
    [LP_CAT] = {16, 48, 12, 10, 30, {12, 6, 6, 10, 12, 18, 2, 4, 14, 12, 12, 10, 8}},
    [LP_CAPY] = {10, 24, 26, 12, 45, {9, 0, 10, 12, 22, 2, 0, 1, 1, 16, 24, 10, 8}},
    [LP_FROG] = {18, 40, 16, 8, 40, {6, 2, 9, 9, 2, 0, 6, 2, 20, 12, 22, 16, 6}},
    [LP_HAM] = {20, 44, 4, 8, 35, {12, 10, 2, 3, 2, 14, 2, 4, 2, 24, 24, 8, 6}},
    [LP_BANANA] = {18, 38, 8, 8, 60, {9, 5, 3, 2, 4, 2, 8, 6, 2, 22, 24, 8, 8}},
    [LP_TAMA] = {14, 34, 10, 7, 55, {10, 4, 4, 5, 6, 1, 12, 6, 4, 16, 20, 10, 8}},
    [LP_DOG] = {23, 52, 3, 7, 80, {12, 14, 2, 3, 3, 1, 4, 20, 8, 8, 18, 12, 16}},
    [LP_BUNNY] = {20, 54, 7, 9, 50, {9, 16, 4, 4, 8, 9, 3, 3, 3, 12, 20, 10, 6}},
    [LP_PENGUIN] = {12, 52, 12, 8, 60, {12, 3, 8, 6, 2, 4, 3, 7, 3, 14, 20, 20, 8}},
    [LP_AXOLOTL] = {12, 28, 20, 8, 40, {15, 1, 12, 8, 10, 1, 1, 4, 6, 18, 20, 12, 8}},
    [LP_PARROT] = {24, 46, 7, 9, 55, {18, 8, 5, 4, 0, 10, 4, 4, 6, 14, 24, 8, 12}},
    [LP_BETTA] = {12, 30, 10, 6, 0, {34, 6, 12, 0, 4, 0, 0, 7, 10, 16, 10, 0, 12}},
};

/* =========================================================================
 *  Helpers
 * ========================================================================= */

static bool has(const struct lp_game *g, int i) { return (g->present >> i) & 1; }
static int slot_of(const struct lp_game *g, const struct lp_pet *p) { return (int)(p - g->pet); }

static int pet_count(const struct lp_game *g) {
    int n = 0;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        n += has(g, i);
    }
    return n;
}

static const struct trait *trait(const struct lp_pet *p) { return &TRAITS[p->species]; }

static bool walking(const struct lp_pet *p) {
    return p->action == LP_WALK || p->action == LP_RUN || p->action == LP_SLIDE;
}

static bool bedtime(const struct lp_pet *p) {
    return p->action == LP_SLEEP || p->action == LP_YAWN || (walking(p) && p->goal == G_SLEEP);
}

static bool is_typist(const struct lp_game *g, const struct lp_pet *p) {
    return g->session > 0 && g->typist == slot_of(g, p) + 1;
}

static bool typing_now(const struct lp_game *g) { return g->quiet_ticks < 15; }

/* How much two species like each other, 0..15. */
static uint8_t *bond(struct lp_game *g, uint8_t a, uint8_t b) {
    int lo = imin(a, b), hi = imax(a, b);
    return &g->bond[lo * (2 * LP_SPECIES_COUNT - lo - 1) / 2 + hi - lo - 1];
}

#define RIVALS 4   /* up to here */
#define FRIENDS 10 /* from here on */

static void grow_bond(struct lp_game *g, const struct lp_pet *a, const struct lp_pet *b, int by) {
    if (a->species != b->species) {
        uint8_t *v = bond(g, a->species, b->species);
        *v = (uint8_t)iclamp(*v + by, 0, 15);
    }
}

/* What they do among themselves keeps the mood fair, what you do lifts it. */
static void cheer(struct lp_game *g, int by) { g->mood = (uint8_t)imin(100, g->mood + by); }
static void have_fun(struct lp_game *g, int by) {
    if (g->mood < PLAY_MOOD) {
        g->mood = (uint8_t)imin(PLAY_MOOD, g->mood + by);
    }
}

static bool at_home(const struct lp_game *g) { return g->back.place == LP_ROOM && !lp_aquarium(g); }

static bool outdoors(const struct lp_game *g) {
    return g->back.place != LP_ROOM && !lp_aquarium(g);
}

static bool raining(const struct lp_game *g) {
    return outdoors(g) && (g->back.weather == LP_RAIN || g->back.weather == LP_STORM);
}

static void x_range(const struct lp_game *g, int *lo, int *hi) {
    const int half = PET_HALF;
    if (lp_aquarium(g)) { /* the whole tank, the camera follows */
        *lo = 16 - g->cam;
        *hi = TANK_W - 16 - g->cam;
    } else if (g->linked) {
        *lo = half;
        *hi = 2 * LP_SCREEN_W - half;
    } else {
        *lo = g->side * LP_SCREEN_W + half;
        *hi = g->side * LP_SCREEN_W + LP_SCREEN_W - half;
    }
}

/* Where things may roll or fly. */
static void prop_range(const struct lp_game *g, int *lo, int *hi) {
    if (lp_aquarium(g)) {
        *lo = 4 - g->cam;
        *hi = TANK_W - 5 - g->cam;
    } else {
        *lo = g->linked ? 3 : g->side * LP_SCREEN_W + 3;
        *hi = g->linked ? 2 * LP_SCREEN_W - 4 : g->side * LP_SCREEN_W + 28;
    }
}

/* Things on the ground stand at the outer edge, the pet next to them. */
static int edge_x(const struct lp_game *g, int x) {
    return !g->linked ? g->side * LP_SCREEN_W + 7 : x < LP_SCREEN_W ? 7 : 2 * LP_SCREEN_W - 8;
}
static int beside_x(int edge) {
    return edge + (edge % LP_SCREEN_W < 16 ? 13 : -13);
}

/* The x a resting pet has on the given screen, fully visible. */
static int screen_x(const struct lp_game *g, int screen, int x_on_screen) {
    return (g->linked ? screen : g->side) * LP_SCREEN_W + x_on_screen;
}

/* =========================================================================
 *  The camera
 * ========================================================================= */

/* Move the window over the world: everything that stays where it is shifts the
 * other way. */
static void scroll(struct lp_game *g, int by) {
    g->cam = (int16_t)(g->cam + by);
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        p->x = (int16_t)(p->x - Q(by));
        p->tx = (int16_t)(p->tx - Q(by));
        p->from_x = (int16_t)(p->from_x - Q(by));
        p->to_x = (int16_t)(p->to_x - Q(by));
    }
    g->prop_x = (int16_t)(g->prop_x - Q(by));
    g->back.mark_x = (int16_t)(g->back.mark_x - by);
    g->under.x = (int16_t)(g->under.x - by);
    g->bone_x = (int16_t)(g->bone_x - by);
}

/* Where in the window the betta is kept: the middle of one screen. */
static int frame_x(const struct lp_game *g) {
    return g->linked ? g->frame * LP_SCREEN_W + 16 : g->side * LP_SCREEN_W + 16;
}

static void tank_range(const struct lp_game *g, int *lo, int *hi) {
    *lo = g->linked ? 0 : -g->side * LP_SCREEN_W;
    *hi = TANK_W - LP_SCREEN_W - (g->linked ? LP_SCREEN_W : g->side * LP_SCREEN_W);
}

/* On a long swim look ahead: keep the fish on the screen it is coming from. On
 * a short one it may change over to the other half of the keyboard. */
static void choose_frame(struct lp_game *g, const struct lp_pet *p) {
    int far = PX(p->tx - p->x);
    if (!g->linked) {
        return;
    }
    if (iabs(far) > 60 && chance(g, 60)) {
        g->frame = far < 0;
    } else if (iabs(far) > 20 && chance(g, 45)) {
        g->frame = far > 0;
    }
}

/* Glide along with the betta. It drifts to its place in the window, and the
 * camera makes up for the rest of the way. */
static void camera_step(struct lp_game *g) {
    const struct lp_pet *p = NULL;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(g, i) && g->pet[i].species == LP_BETTA) {
            p = &g->pet[i];
        }
    }
    if (p == NULL) {
        return;
    }
    int lo, hi, world = p->x + Q(g->cam);
    int moved = iabs(world - g->fish_x);
    g->fish_x = (int16_t)world;
    tank_range(g, &lo, &hi);

    bool swims = walking(p);
    int goal = PX(swims ? p->tx : p->x) + g->cam - frame_x(g);
    if (g->linked && (goal < lo - 4 || goal > hi + 4)) { /* too close to the end of the tank */
        g->frame = goal < lo ? 0 : 1;
        goal = PX(swims ? p->tx : p->x) + g->cam - frame_x(g);
    }
    int spot = (swims ? p->tx : p->x) - Q(iclamp(goal, lo, hi) - g->cam); /* where it ends up */
    if (!swims) { /* the camera rests and only centres the fish gently */
        g->view_x = p->x;
    }
    int left = spot - g->view_x, step = iabs(left) > Q(2) ? 12 : 0;
    if (swims) { /* changing screens does not take longer than it has to */
        bool same_way = (left > 0) == (p->tx > p->x);
        step = imax(same_way ? imin(12, moved) : 12, /* so the camera never backs up */
                    iabs(left) * moved / imax(iabs(p->tx - p->x) + moved, 16));
    }
    g->view_x = (int16_t)(g->view_x + iclamp(left, -step, step));
    /* whole pixels, taken from the fish: this way it never trembles */
    int cam = iclamp(PX(world) - PX(g->view_x), lo, hi);
    if (cam != g->cam) {
        scroll(g, cam - g->cam);
    }
}

/* Somebody else's world: water for the betta, land for everybody else. */
static void reset_camera(struct lp_game *g) {
    g->back.mark = g->under.mark = LP_NO_MARK;
    g->back.visitor = LP_NOBODY;
    g->bone = false;
    g->trip = 0;
    g->cam_acc = 0;
    g->frame = 0;
    g->cam = (int16_t)(lp_aquarium(g) ? 64 : lp_place_origin(g->back.place));
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(g, i)) {
            g->fish_x = (int16_t)(g->pet[i].x + Q(g->cam));
            g->view_x = g->pet[i].x;
        }
    }
}

/* Where a pet sleeps: its own bed, or the nearest leaf in the tank. */
static void bed_of(const struct lp_game *g, int slot, int *x, int *y) {
    bed_spot(slot, g->side, g->linked, x, y);
    if (lp_aquarium(g)) {
        int here = PX(g->pet[slot].x) + g->cam, best = lp_tank_leaf(0);
        for (int i = 1; i < TANK_LEAVES; i++) {
            if (iabs(lp_tank_leaf(i) - here) < iabs(best - here)) {
                best = lp_tank_leaf(i);
            }
        }
        *x = best - g->cam;
        *y = 114;
    }
}

/* =========================================================================
 *  Moving a pet
 * ========================================================================= */

static void start(struct lp_pet *p, uint8_t action, uint16_t len) {
    p->action = action;
    p->t = 0;
    p->len = len;
    p->z = 0;
    if (!lp_in_profile(p->species) && action != LP_WALK && action != LP_RUN && action != LP_SWIPE &&
        action != LP_POUNCE && action != LP_JUMP && action != LP_SLIDE && action != LP_DIG) { /* fish and bird stay in profile */
        p->facing = LP_DOWN; /* face the person at the keyboard */
    }
    if (action == LP_IDLE || action == LP_SIT || action == LP_LOAF || action == LP_WAVE ||
        action == LP_PHOTO) {
        p->look = LP_AHEAD;
    }
    if (action == LP_TAP && p->y > Q(PET_MAX_Y - 5)) {
        p->y = Q(PET_MAX_Y - 5); /* room for the keyboard */
    }
}

static void emote(struct lp_pet *p, uint8_t what, uint8_t ticks) {
    p->emote = what;
    p->emote_t = ticks;
}

static void walk_to(struct lp_game *g, struct lp_pet *p, int x, int y, bool run, uint8_t goal) {
    int lo, hi;
    x_range(g, &lo, &hi);
    p->tx = Q(iclamp(x, lo, hi));
    p->ty = Q(iclamp(y, PET_MIN_Y, PET_MAX_Y));
    p->goal = goal;
    bool slide = run && p->species == LP_PENGUIN && !p->in_game;
    start(p, slide ? LP_SLIDE : run ? LP_RUN : LP_WALK, p->species == LP_BETTA ? 420 : 160);
    if (p->species == LP_BETTA) {
        choose_frame(g, p);
    }
}

/* Parabolic jump to another spot (or on the spot). */
static void leap(struct lp_game *g, struct lp_pet *p, int x, int y, uint16_t len, uint8_t height) {
    int lo, hi;
    x_range(g, &lo, &hi);
    p->from_x = p->x;
    p->from_y = p->y;
    p->to_x = Q(iclamp(x, lo, hi));
    p->to_y = Q(iclamp(y, PET_MIN_Y, PET_MAX_Y));
    p->jump_h = height;
    p->from_z = p->to_z = 0;
    start(p, LP_JUMP, len);
}

static void hop(struct lp_game *g, struct lp_pet *p, uint16_t len, uint8_t height) {
    leap(g, p, PX(p->x), PX(p->y), len, height);
}

/* A pet caught between the two screens steps fully onto one of them. */
static void tidy(struct lp_game *g, struct lp_pet *p) {
    if (!lp_aquarium(g) && g->linked && iabs(PX(p->x) - LP_SCREEN_W) < 10) {
        p->x = Q(PX(p->x) < LP_SCREEN_W ? 20 : 44);
    }
}

static uint8_t arc(int t, int len, int height) {
    if (t <= 0 || t >= len) {
        return 0;
    }
    return (uint8_t)iclamp(4 * height * t * (len - t) / (len * len), 0, 31);
}

static void face_toward(struct lp_pet *p, int dx, int dy) {
    if (lp_in_profile(p->species)) {
        if (dx != 0) {
            p->facing = dx < 0 ? LP_LEFT : LP_RIGHT;
        }
        return;
    }
    int ax = iabs(dx), ay = iabs(dy);
    bool horizontal = p->facing == LP_LEFT || p->facing == LP_RIGHT;
    /* hysteresis so diagonal walks do not flicker between two views */
    if (horizontal ? (ay * 2 > ax * 3) : (ax * 2 > ay * 3)) {
        horizontal = !horizontal;
    }
    if (horizontal) {
        p->facing = dx < 0 ? LP_LEFT : LP_RIGHT;
    } else {
        p->facing = dy < 0 ? LP_UP : LP_DOWN;
    }
}

static int distance(int dx, int dy) {
    int ax = iabs(dx), ay = iabs(dy);
    return imax(ax, ay) + imin(ax, ay) * 3 / 8;
}

/* One step towards (tx, ty); returns true on arrival. */
static bool move(struct lp_pet *p, int speed) {
    int dx = p->tx - p->x, dy = p->ty - p->y;
    int dist = distance(dx, dy);
    if (dist <= speed) {
        p->x = p->tx;
        p->y = p->ty;
        return true;
    }
    face_toward(p, dx, dy);
    p->x = (int16_t)(p->x + dx * speed / dist);
    p->y = (int16_t)(p->y + dy * speed / dist);
    return false;
}

/* Would a pet resting at (x, y) stand clear of the others? */
static bool spot_free(const struct lp_game *g, const struct lp_pet *me, int x, int y) {
    for (int i = 0; i < LP_MAX_PETS; i++) {
        const struct lp_pet *o = &g->pet[i];
        if (!has(g, i) || o == me) {
            continue;
        }
        int ox = PX(walking(o) ? o->tx : o->x), oy = PX(walking(o) ? o->ty : o->y);
        if (ox / LP_SCREEN_W == x / LP_SCREEN_W && iabs(oy - y) < 32) {
            return false;
        }
    }
    /* nor on top of the snowman */
    return g->back.mark == LP_NO_MARK || g->back.mark_x / LP_SCREEN_W != x / LP_SCREEN_W ||
           iabs(g->back.mark_y - y) > 14;
}

/* A new resting place: fully on one screen, away from where the pet and the
 * others are, preferably on the emptier screen. */
static void random_spot(struct lp_game *g, const struct lp_pet *p, int *x, int *y) {
    if (lp_aquarium(g)) { /* anywhere in the tank, mostly not too far */
        int here = PX(p->x) + g->cam, there = here;
        for (int tries = 0; tries < 12; tries++) {
            there = between(g, 18, TANK_W - 18);
            int far = iabs(there - here);
            if (far >= 24 && (far <= 110 || chance(g, 15))) {
                break;
            }
        }
        *x = there - g->cam;
        *y = between(g, PET_MIN_Y + 4, 112);
        return;
    }
    int mine = PX(p->x) >= LP_SCREEN_W;
    int crowd = 0;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(g, i) && &g->pet[i] != p) {
            crowd += (PX(g->pet[i].x) >= LP_SCREEN_W) == mine ? 1 : -1;
        }
    }
    for (int tries = 0; tries < 24; tries++) {
        int screen = g->side;
        if (g->linked) {
            screen = chance(g, crowd > 0 ? 75 : 40) ? !mine : mine;
        }
        *x = screen * LP_SCREEN_W + between(g, PET_HALF, LP_SCREEN_W - PET_HALF);
        *y = between(g, PET_MIN_Y, PET_MAX_Y);
        bool moved = screen != mine || iabs(*y - PX(p->y)) >= 22;
        if (moved && spot_free(g, p, *x, *y)) {
            break;
        }
    }
}

/* =========================================================================
 *  The ball, the butterfly and the laser pointer
 * ========================================================================= */

static void drop_prop(struct lp_game *g) {
    g->prop = LP_NO_PROP;
    g->prop_z = 0;
    g->perch = 0;
    g->perch_t = 0;
}

static void spawn_ball(struct lp_game *g, int x, int y) {
    drop_prop(g);
    g->prop = LP_BALL;
    g->prop_x = Q(x);
    g->prop_y = Q(y);
    g->prop_vx = (int16_t)between(g, -40, 40);
    g->prop_vy = (int16_t)between(g, -48, 48);
    g->prop_life = 300;
    g->kicks = 0;
}

static void spawn_critter(struct lp_game *g) {
    drop_prop(g);
    g->prop = LP_CRITTER;
    g->prop_x = Q(screen_x(g, rndn(g, 2), between(g, 6, 26)));
    g->prop_y = Q(14);
    g->prop_z = Q(8);
    g->prop_vx = (int16_t)between(g, -16, 16);
    g->prop_vy = 20;
    g->prop_life = 220;
}

static void bounce_axis(int16_t *pos, int16_t *vel, int lo, int hi) {
    if (*pos < Q(lo)) {
        *pos = Q(lo);
        *vel = (int16_t)iabs(*vel);
    } else if (*pos > Q(hi)) {
        *pos = Q(hi);
        *vel = (int16_t)-iabs(*vel);
    }
}

static void prop_step(struct lp_game *g) {
    int lo, hi;
    prop_range(g, &lo, &hi);

    switch (g->prop) {
    case LP_BALL:
        if (g->game == S_PASS) { /* the players move it */
            break;
        }
        g->prop_x = (int16_t)(g->prop_x + g->prop_vx);
        g->prop_y = (int16_t)(g->prop_y + g->prop_vy);
        bounce_axis(&g->prop_x, &g->prop_vx, lo, hi);
        bounce_axis(&g->prop_y, &g->prop_vy, 12, 124);
        g->roll = (uint16_t)(g->roll + iabs(g->prop_vx) + iabs(g->prop_vy));
        g->prop_vx = (int16_t)(g->prop_vx * 15 / 16);
        g->prop_vy = (int16_t)(g->prop_vy * 15 / 16);
        if (g->prop_life == 0 || --g->prop_life == 0) {
            drop_prop(g);
        }
        break;
    case LP_CRITTER:
        if (g->perch) { /* sitting on a nose */
            const struct lp_pet *p = &g->pet[g->perch - 1];
            g->prop_x = p->x;
            g->prop_y = (int16_t)(p->y + Q(1));
            g->prop_z = Q(12);
            if (g->perch_t == 0 || --g->perch_t == 0 ||
                (p->action != LP_IDLE && p->action != LP_SIT)) {
                g->perch = 0;
                g->prop_vx = (int16_t)(chance(g, 50) ? 24 : -24);
                g->prop_vy = -28;
                g->prop_z = Q(16);
            }
            break;
        }
        g->prop_vx = (int16_t)iclamp(g->prop_vx + between(g, -8, 8), -22, 22);
        g->prop_vy = (int16_t)iclamp(g->prop_vy + between(g, -8, 8), -26, 26);
        g->prop_x = (int16_t)(g->prop_x + g->prop_vx);
        g->prop_y = (int16_t)(g->prop_y + g->prop_vy);
        g->prop_z = (int16_t)iclamp(g->prop_z + between(g, -24, 24), Q(4), Q(18));
        bounce_axis(&g->prop_x, &g->prop_vx, lo, hi);
        if (g->prop_life > 0) {
            g->prop_life--;
            bounce_axis(&g->prop_y, &g->prop_vy, 24, 118);
        } else {
            g->prop_vy = -28; /* bored: flies away over the top */
            if (PX(g->prop_y) < 4) {
                drop_prop(g);
            }
        }
        break;
    case LP_LASER:
        if (g->prop_life == 0 || --g->prop_life == 0) {
            drop_prop(g);
        }
        break;
    default:
        break;
    }
}

/* =========================================================================
 *  Playing together
 * ========================================================================= */

static void settle(struct lp_game *g, struct lp_pet *p);
static void remove_pet(struct lp_game *g, int slot);

static void end_game(struct lp_game *g, bool happy) {
    if (g->game == S_NONE) {
        return;
    }
    if ((g->game == S_PASS && g->prop == LP_BALL) || g->prop == LP_ROPE) {
        drop_prop(g);
    }
    if (g->game == S_CAMP && g->back.mark == LP_FIRE) {
        g->mark_t = 20; /* the embers die down */
    }
    if (happy && g->game != S_RACE && g->game != S_TUG) {
        for (int i = 1; i < g->players; i++) { /* playing together makes friends */
            grow_bond(g, &g->pet[g->player[0]], &g->pet[g->player[i]], chance(g, 50));
        }
        have_fun(g, 3);
    }
    g->game = S_NONE;
    g->game_cool = (uint16_t)between(g, 30, 110);
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        if (!p->in_game) {
            continue;
        }
        p->in_game = false;
        p->goal = G_IDLE;
        p->carry = LP_NO_CARRY;
        if (!has(g, i)) {
            continue;
        }
        if (happy && p->emote_t > 0) { /* still showing how it went */
            start(p, LP_HAPPY, 14);
        } else if (happy) {
            emote(p, LP_HEART, 16);
            start(p, LP_HAPPY, 14);
        } else if (p->action != LP_JUMP) {
            settle(g, p);
        }
    }
}

/* The game of hide and seek with you is over. */
static void stop_seek(struct lp_game *g) {
    if (g->seek) {
        struct lp_pet *p = &g->pet[g->seek_slot];
        g->seek = 0;
        p->in_game = false;
        p->goal = G_IDLE;
        if (g->back.mark == LP_BUSH) {
            g->mark_t = 1;
        }
        if (p->action == LP_HIDE || walking(p)) {
            settle(g, p);
        }
    }
}

/* Take a pet out of whatever game it is in. */
static void release(struct lp_game *g, struct lp_pet *p) {
    if (p->in_game) {
        end_game(g, false);
        stop_seek(g);
    }
    p->zoom_left = 0;
    p->goal = G_IDLE;
    p->carry = LP_NO_CARRY;
}

static bool free_to_play(const struct lp_game *g, const struct lp_pet *p) {
    if (!has(g, slot_of(g, p)) || p->in_game || is_typist(g, p)) {
        return false;
    }
    switch (p->action) {
    case LP_IDLE:
    case LP_SIT:
    case LP_GROOM:
    case LP_HAPPY:
    case LP_LOAF:
    case LP_GAPE:
        return true;
    case LP_WALK:
    case LP_RUN:
    case LP_SLIDE:
        return p->goal == G_IDLE;
    default:
        return false;
    }
}

static bool someone_to_sit_on(const struct lp_pet *p) {
    return p->species == LP_CAPY || p->species == LP_TAMA;
}

/* What these two would like to play now. */
static uint8_t pick_game(struct lp_game *g, const struct lp_pet *a, const struct lp_pet *b) {
    uint8_t weight[S_COUNT] = {0};
    int like = a->species == b->species ? 7 : *bond(g, a->species, b->species);
    bool night = lp_is_night(g->back.hour);

    weight[S_GREET] = 5;
    weight[S_TAG] = like <= RIVALS ? 14 : 8;
    weight[S_LEAP] = 7;
    weight[S_PASS] = 16;
    weight[S_DANCE] = 7;
    weight[S_CUDDLE] = like >= FRIENDS ? 16 : like <= RIVALS ? 0 : 4;
    weight[S_PARADE] = 8;
    weight[S_RACE] = !g->linked ? 0 : like <= RIVALS ? 16 : 6;
    weight[S_STACK] = someone_to_sit_on(a) || someone_to_sit_on(b) ? 14 : 0;
    weight[S_SEEK] = 9;
    weight[S_GIFT] = like >= FRIENDS ? 14 : like <= RIVALS ? 1 : 5;
    weight[S_TUG] = !g->linked ? 0 : like <= RIVALS ? 16 : 7;
    weight[S_CAMP] = night && outdoors(g) && g->linked && g->back.weather == LP_CLEAR ? 20 : 0;
    if (g->back.weather == LP_STORM && outdoors(g)) {
        weight[S_CUDDLE] = (uint8_t)(weight[S_CUDDLE] + 12); /* scary! */
    }
    return (uint8_t)imax(S_GREET, lp_pick_fresh(g, weight, g->played, S_COUNT, 9000));
}

/* a starts a game, S_NONE lets them choose. Rallies, parades and the camp fire
 * take everybody who has time, the other games one friend. */
static bool start_game(struct lp_game *g, struct lp_pet *a, uint8_t kind) {
    int others[LP_MAX_PETS], n = 0;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (&g->pet[i] != a && free_to_play(g, &g->pet[i])) {
            others[n++] = i;
        }
    }
    if (n == 0) {
        return false;
    }
    if (n > 1) { /* rather with a friend */
        int first = 2 + *bond(g, a->species, g->pet[others[0]].species);
        int second = 2 + *bond(g, a->species, g->pet[others[1]].species);
        if (rndn(g, first + second) >= first) {
            int swap = others[0];
            others[0] = others[1];
            others[1] = swap;
        }
    }
    if (kind == S_NONE) {
        kind = pick_game(g, a, &g->pet[others[0]]);
    }
    if (kind != S_PASS && kind != S_PARADE && kind != S_CAMP) {
        n = 1;
    }
    if (kind == S_STACK && !someone_to_sit_on(a)) { /* the cushion goes first */
        int swap = slot_of(g, a);
        a = &g->pet[others[0]];
        others[0] = swap;
    }

    g->game = kind;
    g->played[kind] = g->clock + 1;
    g->game_step = 0;
    g->game_t = 0;
    g->players = (uint8_t)(n + 1);
    g->player[0] = (uint8_t)slot_of(g, a);
    for (int i = 0; i < n; i++) {
        g->player[i + 1] = (uint8_t)others[i];
    }
    for (int i = 0; i < g->players; i++) {
        struct lp_pet *p = &g->pet[g->player[i]];
        p->in_game = true;
        p->zoom_left = 0;
        p->goal = G_GAME;
        p->carry = LP_NO_CARRY;
        start(p, LP_IDLE, 200);
    }

    struct lp_pet *b = &g->pet[g->player[1]];
    int a_left = a->x <= b->x;
    int mid = iclamp(PX(a->y + b->y) / 2, 44, 104);
    int shared = PX(b->x) >= LP_SCREEN_W;

    switch (kind) {
    case S_TAG:
        emote(a, LP_BANG, 10);
        break;
    case S_PARADE: /* the leader sets off by itself */
        emote(a, LP_NOTE, 20);
        break;
    case S_LEAP: /* in a line, the one behind jumps first */
        walk_to(g, b, screen_x(g, shared, 16), 96, false, G_GAME);
        walk_to(g, a, screen_x(g, shared, 16), 118, false, G_GAME);
        break;
    case S_CUDDLE: /* side by side is too wide for one screen: one above the other */
        walk_to(g, a, screen_x(g, shared, 16), iclamp(mid + 12, 56, 116), false, G_GAME);
        walk_to(g, b, screen_x(g, shared, 16), iclamp(mid - 12, 32, 92), false, G_GAME);
        break;
    case S_PASS:
        drop_prop(g);
        for (int i = 0; i < g->players; i++) { /* a zigzag, or a line on one screen */
            struct lp_pet *p = &g->pet[g->player[i]];
            int screen = (i & 1) ? a_left : !a_left;
            int y = g->players == 2 ? mid : i == 0 ? 56 : i == 1 ? 82 : 108;
            if (!g->linked) {
                y = g->players == 2 ? (i ? mid - 24 : mid + 24) : 112 - 34 * i;
            }
            walk_to(g, p, screen_x(g, screen, screen ? 18 : 14), y, false, G_GAME);
        }
        break;
    case S_RACE: /* one lane per screen */
        walk_to(g, a, a_left ? 16 : LP_SCREEN_W + 16, 118, true, G_GAME);
        walk_to(g, b, a_left ? LP_SCREEN_W + 16 : 16, 118, true, G_GAME);
        break;
    case S_STACK:
        tidy(g, a);
        if (a->y < Q(50)) {
            walk_to(g, a, PX(a->x), 60, false, G_GAME);
        }
        break;
    case S_SEEK:
        walk_to(g, a, screen_x(g, !shared, 16), 116, false, G_GAME);
        break;
    case S_GIFT:
        tidy(g, b);
        a->carry = LP_FLOWER;
        walk_to(g, a, PX(b->x), PX(b->y) + (b->y > Q(84) ? -26 : 26), false, G_GAME);
        break;
    case S_CAMP: {
        static const uint8_t seat[LP_MAX_PETS][2] = {{18, 116}, {46, 98}, {46, 68}};
        lp_world_mark(g, LP_FIRE, 16, 90, 600);
        for (int i = 0; i < g->players; i++) {
            walk_to(g, &g->pet[g->player[i]], seat[i][0], seat[i][1], false, G_GAME);
        }
        break;
    }
    default: /* face to face: across the screens, or one above the other */
        if (g->linked) {
            walk_to(g, a, a_left ? 18 : 2 * LP_SCREEN_W - 18, mid, false, G_GAME);
            walk_to(g, b, a_left ? 2 * LP_SCREEN_W - 18 : 18, mid, false, G_GAME);
        } else {
            walk_to(g, a, screen_x(g, 0, 16), mid + 15, false, G_GAME);
            walk_to(g, b, screen_x(g, 0, 16), mid - 15, false, G_GAME);
        }
        break;
    }
    return true;
}

static bool arrived(const struct lp_pet *p) { return p->action == LP_IDLE && p->goal == G_GAME; }

static void face_partner(struct lp_pet *p, const struct lp_pet *o) {
    int dx = o->x - p->x, dy = o->y - p->y;
    p->look = iabs(dx) > iabs(dy) ? (dx < 0 ? LP_LOOK_LEFT : LP_LOOK_RIGHT)
                                  : (dy < 0 ? LP_LOOK_UP : LP_LOOK_DOWN);
    if (lp_in_profile(p->species) && dx != 0) {
        p->facing = dx < 0 ? LP_LEFT : LP_RIGHT;
    }
}

static void tag_step(struct lp_game *g, struct lp_pet *a, struct lp_pet *b) {
    struct lp_pet *it = (g->game_step & 1) ? b : a;
    struct lp_pet *away = it == a ? b : a;
    int x, y;

    if (away->action == LP_IDLE) {
        random_spot(g, away, &x, &y);
        walk_to(g, away, x, y, true, G_GAME);
    }
    if (it->action == LP_RUN) {
        it->tx = away->x;
        it->ty = away->y;
    } else if (it->action == LP_IDLE && it->t > 5) {
        walk_to(g, it, PX(away->x), PX(away->y), true, G_GAME);
    }

    if (g->game_t > 10 && distance(it->x - away->x, it->y - away->y) < Q(15)) {
        emote(away, LP_BANG, 10);
        if (++g->game_step >= 3) {
            end_game(g, true);
            return;
        }
        g->game_t = 0;
        start(away, LP_IDLE, 200); /* the new "it" catches its breath */
        random_spot(g, it, &x, &y);
        walk_to(g, it, x, y, true, G_GAME);
    }
}

static void leap_step(struct lp_game *g, struct lp_pet *a, struct lp_pet *b) {
    if (g->game_step == 0) {
        if (arrived(a) && arrived(b)) {
            g->game_step = 1;
            g->game_t = 0;
        }
        return;
    }
    struct lp_pet *jumper = (g->game_step & 1) ? a : b;
    struct lp_pet *base = jumper == a ? b : a;

    if (g->game_t < 8) {
        face_partner(base, jumper);
    } else if (g->game_t == 8) {
        int to = PX(base->y) - 22;
        if (to < PET_MIN_Y) {
            end_game(g, true);
            return;
        }
        leap(g, jumper, PX(base->x), to, 10, 24);
    } else if (jumper->action != LP_JUMP) {
        g->game_step++;
        g->game_t = 0;
    }
}

#define PASS_FLIGHT 12

static void pass_step(struct lp_game *g) {
    int n = g->players;
    if (g->game_step == 0) {
        for (int i = 0; i < n; i++) {
            if (!arrived(&g->pet[g->player[i]])) {
                return;
            }
        }
        const struct lp_pet *first = &g->pet[g->player[0]];
        drop_prop(g);
        g->prop = LP_BALL;
        g->prop_x = first->x;
        g->prop_y = first->y;
        g->prop_life = 300;
        g->game_step = 1;
        g->game_t = 0;
        return;
    }
    struct lp_pet *kicker = &g->pet[g->player[(g->game_step - 1) % n]];
    struct lp_pet *taker = &g->pet[g->player[g->game_step % n]];
    for (int i = 0; i < n; i++) { /* everybody keeps an eye on the ball */
        struct lp_pet *p = &g->pet[g->player[i]];
        face_partner(p, p == taker ? kicker : taker);
    }

    if (g->game_t <= PASS_FLIGHT) { /* a lob towards the other one's paws */
        int aside = taker->x > kicker->x ? -8 : taker->x < kicker->x ? 8 : 0;
        int tx = taker->x + Q(aside);
        int ty = taker->y + (aside ? 0 : taker->y > kicker->y ? Q(-6) : Q(6));
        int left = PASS_FLIGHT - g->game_t + 1;
        g->prop_x = (int16_t)(g->prop_x + (tx - g->prop_x) / left);
        g->prop_y = (int16_t)(g->prop_y + (ty - g->prop_y) / left);
        g->prop_z = Q(arc(g->game_t, PASS_FLIGHT, 14));
        g->roll = (uint16_t)(g->roll + 40);
    } else if (g->game_t == PASS_FLIGHT + 1) {
        if (g->game_step >= PASS_SHOTS) {
            end_game(g, true);
            return;
        }
        taker->facing = kicker->x < taker->x ? LP_LEFT : LP_RIGHT;
        start(taker, LP_SWIPE, 5);
    } else if (g->game_t >= PASS_FLIGHT + 4) {
        g->game_step++;
        g->game_t = 0;
    }
}

/* Nestling up: sit close, trade hearts. */
static void cuddle_step(struct lp_game *g, struct lp_pet *a, struct lp_pet *b) {
    if (g->game_step == 0) {
        if (arrived(a) && arrived(b)) {
            g->game_step = 1;
            g->game_t = 0;
            start(a, LP_SIT, 200);
            start(b, LP_SIT, 200);
        }
        return;
    }
    face_partner(a, b);
    face_partner(b, a);
    if (g->game_t % 16 == 4) {
        emote((g->game_t & 16) ? b : a, LP_HEART, 12);
    }
    if (g->game_t > 70) {
        end_game(g, true);
    }
}

/* Follow the leader across the meadow. */
static void parade_step(struct lp_game *g) {
    struct lp_pet *lead = &g->pet[g->player[0]];
    if (arrived(lead)) {
        if (++g->game_step > 3) {
            end_game(g, true);
            return;
        }
        int x, y;
        random_spot(g, lead, &x, &y);
        walk_to(g, lead, x, y, false, G_GAME);
        emote(lead, LP_NOTE, 16);
    }
    for (int i = 1; i < g->players; i++) {
        struct lp_pet *p = &g->pet[g->player[i]];
        const struct lp_pet *ahead = &g->pet[g->player[i - 1]];
        if (distance(p->x - ahead->x, p->y - ahead->y) <= Q(28)) {
            if (walking(p)) {
                p->z = 0;
                start(p, LP_IDLE, 200);
            }
        } else if (walking(p)) {
            p->tx = ahead->x;
            p->ty = ahead->y;
        } else if (p->action == LP_IDLE) {
            walk_to(g, p, PX(ahead->x), PX(ahead->y), false, G_GAME);
        }
    }
}

/* Ready, steady, go: from the bottom to the top, one lane each. */
static void race_step(struct lp_game *g, struct lp_pet *a, struct lp_pet *b) {
    if (g->game_step == 0) {
        if (arrived(a) && arrived(b)) {
            g->game_step = 1;
            g->game_t = 0;
        }
        return;
    }
    if (g->game_step == 1) { /* three little hops on the spot */
        a->look = b->look = LP_LOOK_UP;
        a->z = b->z = arc(g->game_t % 7, 7, 4);
        if (g->game_t >= 21) {
            emote(a, LP_BANG, 8);
            emote(b, LP_BANG, 8);
            walk_to(g, a, PX(a->x), PET_MIN_Y + 4, true, G_GAME);
            walk_to(g, b, PX(b->x), PET_MIN_Y + 4, true, G_GAME);
            g->game_step = 2;
        }
        return;
    }
    if (arrived(a) || arrived(b)) {
        struct lp_pet *winner = arrived(a) ? a : b, *loser = winner == a ? b : a;
        emote(winner, LP_STAR, 30);
        emote(loser, LP_SWEAT, 24);
        loser->z = 0;
        end_game(g, true);
    }
}

#define BACK_HEIGHT 13

static void stack_step(struct lp_game *g, struct lp_pet *base, struct lp_pet *rider) {
    switch (g->game_step) {
    case 0:
        if (arrived(base)) {
            start(base, LP_LOAF, 400);
            walk_to(g, rider, PX(base->x), PX(base->y) + (base->y > Q(92) ? -26 : 26), false,
                    G_GAME);
            g->game_step = 1;
        }
        break;
    case 1:
        if (arrived(rider)) {
            leap(g, rider, PX(base->x), PX(base->y) + 1, 9, 12);
            rider->to_z = BACK_HEIGHT;
            g->game_step = 2;
            g->game_t = 0;
        }
        break;
    case 2:
        if (rider->action == LP_IDLE) {
            start(rider, chance(g, 50) ? LP_SIT : LP_LOAF, 400);
            rider->z = BACK_HEIGHT;
            emote(base, LP_HEART, 16);
            g->game_step = 3;
            g->game_t = 0;
        }
        break;
    default:
        rider->z = BACK_HEIGHT;
        if (g->game_t % 60 == 30) {
            emote(rider, chance(g, 50) ? LP_HEART : LP_NOTE, 16);
        }
        if (g->game_t > 130) {
            int y = PX(base->y) + (base->y > Q(92) ? -24 : 24);
            end_game(g, true);
            leap(g, rider, PX(base->x), y, 8, 8);
            rider->from_z = BACK_HEIGHT;
        }
        break;
    }
}

/* One covers its eyes, the other one picks a bush. */
static void seek_step(struct lp_game *g, struct lp_pet *a, struct lp_pet *b) {
    switch (g->game_step) {
    case 0:
        if (arrived(a)) {
            start(a, LP_COVER, 200);
            walk_to(g, b, screen_x(g, PX(a->x) < LP_SCREEN_W, 16), between(g, 62, 98), true, G_GAME);
            g->game_step = 1;
            g->game_t = 0;
        }
        break;
    case 1:
        if (arrived(b)) {
            start(b, LP_HIDE, 400);
        }
        if (b->action == LP_HIDE && g->game_t > 35) {
            emote(a, LP_QUESTION, 30);
            start(a, LP_IDLE, 200);
            g->game_step = 2;
            g->game_t = 0;
        }
        break;
    case 2:
        if (g->game_t == 30) { /* looks in the wrong place first */
            walk_to(g, a, PX(a->x), 70, false, G_GAME);
        } else if (g->game_t > 34 && arrived(a)) {
            walk_to(g, a, PX(b->x), PX(b->y) + 24, false, G_GAME);
            g->game_step = 3;
        }
        break;
    default:
        if (arrived(a)) {
            emote(a, LP_BANG, 14);
            emote(b, LP_HEART, 20);
            end_game(g, true);
            hop(g, b, 8, 14);
        }
        break;
    }
}

/* A flower for a friend. */
static void gift_step(struct lp_game *g, struct lp_pet *a, struct lp_pet *b) {
    if (g->game_step == 0) {
        face_partner(b, a);
        if (arrived(a)) {
            hop(g, a, 8, 7);
            g->game_step = 1;
            g->game_t = 0;
        }
    } else if (g->game_t == 10) {
        a->carry = LP_NO_CARRY;
        b->loan = LP_BLOSSOM;
        b->loan_t = 900;
        emote(b, LP_HEART, 30);
    } else if (g->game_t == 24) {
        emote(a, LP_HEART, 20);
        grow_bond(g, a, b, 1);
        end_game(g, true);
    }
}

/* Tug of war across the gap between the screens. */
static void tug_step(struct lp_game *g, struct lp_pet *a, struct lp_pet *b) {
    if (g->game_step == 0) {
        if (arrived(a) && arrived(b)) {
            drop_prop(g);
            g->prop = LP_ROPE;
            g->prop_x = Q(LP_SCREEN_W);
            g->prop_y = a->y;
            a->facing = a->x < b->x ? LP_RIGHT : LP_LEFT;
            b->facing = a->x < b->x ? LP_LEFT : LP_RIGHT;
            start(a, LP_DIG, 400);
            start(b, LP_DIG, 400);
            (a->x < b->x ? a : b)->x = Q(14);
            (a->x < b->x ? b : a)->x = Q(50);
            g->game_step = 1;
            g->game_t = 0;
        }
        return;
    }
    if (g->game_t % 4 == 0) { /* to and fro; the one in front gets tired */
        int lead = PX(g->prop_x) - LP_SCREEN_W;
        g->prop_x = (int16_t)(g->prop_x + Q(between(g, -3, 3)) - (g->game_t < 70 ? lead * 4 : 0));
        int x = iclamp(PX(g->prop_x), LP_SCREEN_W - 9, LP_SCREEN_W + 9);
        g->prop_x = Q(x);
        struct lp_pet *left = a->x < b->x ? a : b, *right = left == a ? b : a;
        left->x = Q(14 + (x - LP_SCREEN_W) / 4); /* room for the rope in between */
        right->x = Q(50 + (x - LP_SCREEN_W) / 4);
        if (iabs(x - LP_SCREEN_W) >= 9 || g->game_t > 180) {
            struct lp_pet *winner = x < LP_SCREEN_W ? left : right;
            struct lp_pet *loser = winner == left ? right : left;
            emote(winner, LP_STAR, 26);
            emote(loser, LP_ANGRY, 24);
            end_game(g, true);
            start(loser, LP_SHAKE, 12); /* fell over, shakes it off */
        }
    }
}

static void camp_step(struct lp_game *g) {
    if (g->game_step == 0) {
        for (int i = 0; i < g->players; i++) {
            if (!arrived(&g->pet[g->player[i]])) {
                return;
            }
        }
        for (int i = 0; i < g->players; i++) {
            start(&g->pet[g->player[i]], i == 1 ? LP_LOAF : LP_SIT, 400);
        }
        g->game_step = 1;
        g->game_t = 0;
        return;
    }
    for (int i = 0; i < g->players; i++) {
        struct lp_pet *p = &g->pet[g->player[i]];
        p->look = p->x < Q(LP_SCREEN_W) ? LP_LOOK_UP : LP_LOOK_LEFT;
        if (g->game_t % 75 == 20 + i * 18) {
            emote(p, chance(g, 60) ? LP_NOTE : LP_HEART, 16);
        }
    }
    if (g->game_t > 240) {
        end_game(g, true);
    }
}

static void game_step(struct lp_game *g) {
    if (g->game == S_NONE) {
        if (g->game_cool > 0) {
            g->game_cool--;
        }
        return;
    }
    bool all_here = true;
    for (int i = 0; i < g->players; i++) {
        all_here &= has(g, g->player[i]) && g->pet[g->player[i]].in_game;
    }
    if (!all_here || ++g->game_t > GAME_LIMIT) {
        end_game(g, false);
        return;
    }
    struct lp_pet *a = &g->pet[g->player[0]], *b = &g->pet[g->player[1]];

    switch (g->game) {
    case S_GREET:
        if (g->game_step == 0) {
            if (arrived(a) && arrived(b)) {
                g->game_step = 1;
                g->game_t = 0;
                emote(a, LP_HEART, 26);
                emote(b, LP_HEART, 26);
                hop(g, a, 8, 10);
            }
        } else {
            face_partner(b, a);
            if (a->action == LP_IDLE) {
                face_partner(a, b);
            }
            if (g->game_t > 30) {
                end_game(g, true);
            }
        }
        break;
    case S_DANCE:
        if (g->game_step == 0) {
            if (arrived(a) && arrived(b)) {
                g->game_step = 1;
                start(a, LP_DANCE, 40);
                start(b, LP_DANCE, 40);
                emote(a, LP_NOTE, 40);
                emote(b, LP_NOTE, 40);
            }
        } else if (a->action != LP_DANCE && b->action != LP_DANCE) {
            end_game(g, true);
        }
        break;
    case S_TAG:
        tag_step(g, a, b);
        break;
    case S_LEAP:
        leap_step(g, a, b);
        break;
    case S_PASS:
        pass_step(g);
        break;
    case S_CUDDLE:
        cuddle_step(g, a, b);
        break;
    case S_PARADE:
        parade_step(g);
        break;
    case S_RACE:
        race_step(g, a, b);
        break;
    case S_STACK:
        stack_step(g, a, b);
        break;
    case S_SEEK:
        seek_step(g, a, b);
        break;
    case S_GIFT:
        gift_step(g, a, b);
        break;
    case S_TUG:
        tug_step(g, a, b);
        break;
    case S_CAMP:
        camp_step(g);
        break;
    default:
        end_game(g, false);
        break;
    }
}

/* =========================================================================
 *  Decisions
 * ========================================================================= */

/* Everybody has a bed, but best friends pile up in one. */
static void sleep_spot(struct lp_game *g, int slot, int *x, int *y) {
    bed_of(g, slot, x, y);
    for (int i = 0; i < slot; i++) {
        uint8_t a = g->pet[i].species, b = g->pet[slot].species;
        if (has(g, i) && a != b && *bond(g, a, b) >= FRIENDS + 2) {
            bed_spot(i, g->side, g->linked, x, y);
            *y -= 9 + 4 * (slot - i);
            return;
        }
    }
}

static void go_to_bed(struct lp_game *g, struct lp_pet *p) {
    if (!bedtime(p)) {
        p->zoom_left = 0;
        start(p, LP_YAWN, (uint16_t)between(g, 14, 40)); /* one after the other */
    }
}

static void wake(struct lp_pet *p) {
    if (p->action == LP_SLEEP) {
        emote(p, LP_BANG, 10);
        start(p, LP_WAKE, 10);
    } else if (bedtime(p)) {
        p->goal = G_IDLE;
        start(p, LP_IDLE, 10);
    }
}

static void settle(struct lp_game *g, struct lp_pet *p) {
    if (p->in_game) {
        start(p, LP_IDLE, 200); /* wait for the next move of the game */
    } else if (is_typist(g, p) && typing_now(g)) {
        start(p, LP_TAP, 0);
    } else {
        start(p, LP_IDLE, (uint16_t)between(g, 2 + trait(p)->calm / 3, 4 + trait(p)->calm));
    }
}

static void chase(struct lp_game *g, struct lp_pet *p, uint8_t goal) {
    bool creep = goal == G_CRITTER && p->species == LP_CAT && distance(g->prop_x - p->x, g->prop_y - p->y) < Q(40);
    walk_to(g, p, PX(g->prop_x), PX(g->prop_y), !creep, goal);
}

/* ---------- what it wears ---------- */

/* Keys typed until each piece of lp_wear is unwrapped. */
static const uint32_t EARNED[LP_CROWN] = {500,   1500,  3000,  5000,  8000,  12000,
                                          18000, 26000, 38000, 55000, 80000, 120000};

static void dress_up(struct lp_game *g, struct lp_pet *p) {
    p->wear = g->unlocked && chance(g, 60) ? (uint8_t)between(g, LP_BOW, g->unlocked) : LP_BARE;
}

static void lend(struct lp_pet *p, uint8_t wear, uint16_t ticks) {
    p->loan = wear;
    p->loan_t = ticks;
}

/* ---------- things on the ground ---------- */

/* Walk next to the edge of a screen, where there is room for something. */
static void go_beside(struct lp_game *g, struct lp_pet *p, int edge, int y, bool run,
                      uint8_t goal) {
    walk_to(g, p, beside_x(edge), y, run, goal);
}

static void face_mark(struct lp_game *g, struct lp_pet *p) {
    p->facing = g->back.mark_x < PX(p->x) ? LP_LEFT : LP_RIGHT;
}

/* A free spot for a new thing: on either screen, clear of toys and beds. */
static void ground_spot(struct lp_game *g, int *edge, int *y) {
    *edge = edge_x(g, rndn(g, 2) * LP_SCREEN_W);
    *y = between(g, 80, 92);
}

static bool ground_free(const struct lp_game *g) {
    return g->back.mark == LP_NO_MARK || g->back.mark == LP_MOUND;
}

/* Add one more layer to the snowman or the sand castle. */
static void go_build(struct lp_game *g, struct lp_pet *p) {
    int x = g->back.mark_x, y = g->back.mark_y;
    if (ground_free(g)) {
        ground_spot(g, &x, &y);
    }
    go_beside(g, p, x, y, false, G_BUILD);
}

static void built(struct lp_game *g, struct lp_pet *p) {
    bool snow = g->back.weather == LP_SNOW;
    uint8_t first = snow ? LP_SNOW_1 : LP_SAND_1;
    uint8_t next = ground_free(g) ? first : (uint8_t)(g->back.mark + 1);
    if (next < first || next > first + 2 || (!snow && g->back.place != LP_BEACH)) {
        /* it melted, or somebody put something else there */
        settle(g, p);
        return;
    }
    int x = edge_x(g, PX(p->x));
    lp_world_mark(g, next, x, PX(p->y), next == first + 2 ? 4200 : 1500);
    have_fun(g, 2);
    if (next == first + 2) {
        emote(p, LP_STAR, 24);
        start(p, LP_PHOTO, 24);
    } else if (chance(g, 65)) { /* on to the next layer */
        p->goal = G_BUILD;
        face_mark(g, p);
        start(p, LP_DIG, 26);
    } else {
        start(p, LP_HAPPY, 10);
    }
}

/* ---------- deeds ---------- */

static void visitor_at(const struct lp_game *g, int *x, int *y) {
    lp_visit_spot(g->back.visitor, g->visit_t, g->back.aim, x, y);
    *x += g->anchor - g->cam;
}

/* Saying hello to whoever is passing by, or running away from it. */
static bool visit(struct lp_game *g, struct lp_pet *p) {
    int x, y;
    visitor_at(g, &x, &y);
    switch (g->back.visitor) {
    case LP_NOBODY:
        return false;
    case LP_BIRDS:
    case LP_BALLOON:
    case LP_SHOOTING_STAR:
    case LP_UFO:
        start(p, LP_GAPE, 30);
        return true;
    case LP_GHOST:
    case LP_TWISTER:
        random_spot(g, p, &x, &y);
        emote(p, LP_BANG, 12);
        walk_to(g, p, x, y, true, G_IDLE);
        return true;
    default:
        if (x < 4 || x > 2 * LP_SCREEN_W - 4) {
            return false;
        }
        walk_to(g, p, x, y + (y > 86 ? -20 : 18), true, G_VISIT);
        return true;
    }
}

/* What this species, and only this one, likes to do. */
static bool habit(struct lp_game *g, struct lp_pet *p) {
    int x, y;
    switch (p->species) {
    case LP_CAT: /* somebody else's bed is the best bed */
        if (!at_home(g)) { /* or any sunny place */
            start(p, LP_LOAF, (uint16_t)between(g, 70, 140));
            return true;
        }
        bed_spot(slot_of(g, p) == 0, g->side, g->linked, &x, &y);
        walk_to(g, p, x, y, false, G_DOZE);
        return true;
    case LP_CAPY: /* masterly inactivity */
        start(p, LP_LOAF, (uint16_t)between(g, 150, 260));
        return true;
    case LP_FROG: /* three big leaps */
        p->zoom_left = 2;
        random_spot(g, p, &x, &y);
        leap(g, p, x, y, 11, 26);
        return true;
    case LP_HAM: /* stuffs its cheeks, and stores it all in the wheel */
        if (p->extra < 3) {
            random_spot(g, p, &x, &y);
            walk_to(g, p, x, y, true, G_HOARD);
        } else {
            toy_spot(slot_of(g, p), g->side, g->linked, &x, &y);
            walk_to(g, p, x, y, true, G_SPECIAL);
        }
        return true;
    case LP_BANANA:
        if (ground_free(g) && chance(g, 40)) { /* oops, a peel */
            lp_world_mark(g, LP_PEEL, PX(p->x), PX(p->y), 900);
            hop(g, p, 7, 10);
        } else {
            emote(p, LP_STAR, 20);
            start(p, LP_PHOTO, 26);
        }
        return true;
    case LP_TAMA: { /* turns into somebody else for a while */
        uint8_t as = (uint8_t)rndn(g, LP_SPECIES_COUNT);
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (has(g, i) && g->pet[i].species != LP_TAMA && chance(g, 50)) {
                as = g->pet[i].species; /* most of all into a friend */
            }
        }
        if (as == LP_TAMA || lp_in_profile(as)) {
            as = LP_CAT;
        }
        p->extra = (uint8_t)(as + 1);
        p->extra_t = (uint16_t)between(g, 110, 220);
        emote(p, LP_STAR, 12);
        hop(g, p, 8, 8);
        return true;
    }
    case LP_DOG:
        if (!g->bone) { /* hide it well ... */
            if (!ground_free(g)) {
                return false;
            }
            p->carry = LP_BONE;
            ground_spot(g, &x, &y);
            go_beside(g, p, x, y, false, G_DIG);
        } else { /* ... and find it again */
            emote(p, LP_BANG, 10);
            go_beside(g, p, g->bone_x, g->bone_y, true, G_DIG);
        }
        return true;
    case LP_BUNNY: /* jumps for joy, twisting in the air */
        p->zoom_left = 3;
        random_spot(g, p, &x, &y);
        leap(g, p, x, y, 8, 18);
        return true;
    case LP_PENGUIN: /* toboggan! */
        p->zoom_left = 3;
        random_spot(g, p, &x, &y);
        walk_to(g, p, x, y, true, G_IDLE);
        return true;
    case LP_AXOLOTL:
        start(p, LP_BLOW, 45);
        return true;
    case LP_PARROT: /* does what the others do */
        for (int i = 0; i < LP_MAX_PETS; i++) {
            const struct lp_pet *o = &g->pet[i];
            if (!has(g, i) || o == p) {
                continue;
            }
            switch (o->action) {
            case LP_GROOM:
            case LP_DANCE:
            case LP_HAPPY:
            case LP_PHOTO:
            case LP_GAPE:
            case LP_SHAKE:
                emote(p, LP_NOTE, 16);
                start(p, o->action, 24);
                return true;
            default:
                break;
            }
        }
        emote(p, LP_NOTE, 24);
        start(p, LP_SHOUT, 20);
        return true;
    case LP_BETTA: /* another row of bubbles for the nest */
        walk_to(g, p, TANK_NEST - g->cam, 44, false, G_BUILD);
        return true;
    default:
        return false;
    }
}

/* Something that goes with the weather, the place or the time of day. */
static bool outside(struct lp_game *g, struct lp_pet *p) {
    static const uint8_t flowers[3][2] = {{14, 102}, {45, 42}, {52, 108}};
    bool room = g->back.place == LP_ROOM;
    int x, y;

    if (g->mood >= 85 && chance(g, 20)) { /* a present, for you */
        p->carry = LP_FLOWER;
        walk_to(g, p, screen_x(g, rndn(g, 2), 16), PET_MAX_Y, false, G_FRONT);
        return true;
    }
    if (room) { /* what is going on out there? */
        walk_to(g, p, screen_x(g, 0, 16), PET_MIN_Y + 8, false, G_GAZE);
        return true;
    }
    switch (g->back.weather) {
    case LP_RAIN:
    case LP_STORM:
        if (!lp_loves_rain(p->species)) {
            if (p->species == LP_CAT) { /* into the box! */
                toy_spot(slot_of(g, p), g->side, g->linked, &x, &y);
                walk_to(g, p, x, y, true, G_SPECIAL);
            } else if (g->back.weather == LP_STORM) {
                emote(p, LP_BANG, 8);
                start(p, LP_COVER, 26);
            } else {
                start(p, LP_SHAKE, 16);
            }
            return true;
        }
        if (ground_free(g)) {
            lp_world_mark(g, LP_PUDDLE, screen_x(g, rndn(g, 2), 16), between(g, 84, 92), 1500);
        }
        if (g->back.mark == LP_PUDDLE) {
            walk_to(g, p, g->back.mark_x, g->back.mark_y, true, G_SPLASH);
        } else {
            start(p, LP_GAPE, 30);
        }
        return true;
    case LP_SNOW:
        if (p->species == LP_FROG || p->species == LP_AXOLOTL) { /* brrr */
            start(p, LP_SHAKE, 26);
        } else if (ground_free(g) || g->back.mark == LP_SNOW_1 || g->back.mark == LP_SNOW_2) {
            go_build(g, p);
        } else {
            start(p, LP_GAPE, 34); /* catching flakes */
        }
        return true;
    case LP_WIND: /* after the leaves */
        if (g->prop != LP_NO_PROP) {
            return false;
        }
        spawn_critter(g);
        p->goal = G_CRITTER;
        start(p, LP_IDLE, 6);
        return true;
    case LP_FOG: /* where is everybody? */
        emote(p, LP_QUESTION, 26);
        start(p, LP_IDLE, 28);
        return true;
    case LP_RAINBOW:
        emote(p, LP_HEART, 20);
        start(p, LP_GAPE, 36);
        return true;
    default:
        break;
    }
    if (lp_is_night(g->back.hour) && chance(g, 50)) { /* stars */
        start(p, LP_GAPE, 50);
        return true;
    }
    switch (g->back.place) {
    case LP_BEACH:
        if (ground_free(g) || g->back.mark == LP_SAND_1 || g->back.mark == LP_SAND_2) {
            go_build(g, p);
            return true;
        }
        return false;
    case LP_FOREST: /* peekaboo */
        start(p, LP_HIDE, 60);
        return true;
    default: { /* the flowers smell nice */
        const uint8_t *f = flowers[rndn(g, 3)];
        walk_to(g, p, f[0], f[1] + 6, false, G_SMELL);
        return true;
    }
    }
}

static bool do_deed(struct lp_game *g, struct lp_pet *p, int deed) {
    int x, y;
    bool fish = p->species == LP_BETTA;
    p->did[deed] = g->clock + 1;
    switch (deed) {
    case D_ZOOM:
        p->zoom_left = fish ? 0 : (uint8_t)between(g, 2, 4);
        random_spot(g, p, &x, &y);
        walk_to(g, p, x, y, true, G_IDLE);
        if (!fish) {
            emote(p, LP_BANG, 6);
        }
        return true;
    case D_IDLE:
        start(p, LP_IDLE, (uint16_t)between(g, 10, 26));
        return true;
    case D_SIT:
        start(p, LP_SIT, (uint16_t)between(g, 20, 40));
        return true;
    case D_LOAF:
        if (fish) { /* a rest on a broad leaf */
            bed_of(g, slot_of(g, p), &x, &y);
            walk_to(g, p, x, y, false, G_DOZE);
        } else {
            start(p, LP_LOAF, (uint16_t)between(g, 40, 110));
        }
        return true;
    case D_GROOM:
        start(p, LP_GROOM, (uint16_t)between(g, 18, 32));
        return true;
    case D_HOP:
        hop(g, p, 8, 14);
        return true;
    case D_BALL:
        if (g->game == S_PASS || (g->prop != LP_NO_PROP && g->prop != LP_BALL)) {
            return false;
        }
        if (g->prop == LP_NO_PROP) {
            random_spot(g, p, &x, &y);
            if (fish) { /* where it can see it */
                x = PX(p->x) + (chance(g, 50) ? 30 : -30);
            }
            spawn_ball(g, x, y);
        }
        p->look = LP_LOOK_DOWN;
        p->goal = G_BALL;
        start(p, LP_IDLE, 5);
        return true;
    case D_CRITTER:
        if (g->prop != LP_NO_PROP && g->prop != LP_CRITTER) {
            return false;
        }
        if (g->prop == LP_NO_PROP) {
            spawn_critter(g);
        }
        p->goal = G_CRITTER;
        start(p, LP_IDLE, 10);
        return true;
    case D_TOY:
        if (fish) { /* flaring, in front of its own reflection */
            start(p, LP_SPECIAL, SPECIAL_TICKS);
            return true;
        }
        toy_spot(slot_of(g, p), g->side, g->linked, &x, &y);
        walk_to(g, p, x, y, chance(g, 40), G_SPECIAL);
        return true;
    case D_HABIT:
        return habit(g, p);
    case D_OUTSIDE:
        return !fish && outside(g, p);
    case D_VISIT:
        return visit(g, p);
    default:
        random_spot(g, p, &x, &y);
        walk_to(g, p, x, y, false, G_IDLE);
        return true;
    }
}

static bool somebody_dozes(const struct lp_game *g) {
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(g, i) && (g->pet[i].action == LP_DOZE || g->pet[i].goal == G_DOZE)) {
            return true;
        }
    }
    return false;
}

/* Buckets! Back and forth between the water and the burning bush. */
static void fight_fire(struct lp_game *g, struct lp_pet *p) {
    int row = slot_of(g, p) * 15 - 15;
    if (p->carry != LP_BUCKET) {
        bool far = g->back.mark_x < LP_SCREEN_W;
        walk_to(g, p, screen_x(g, far, 16), iclamp(112 + row, 92, 120), true, G_FETCH);
    } else {
        walk_to(g, p, beside_x(g->back.mark_x), g->back.mark_y + row, true, G_DOUSE);
    }
}

/* A bush burns. Returns false where there is none. */
static bool strike(struct lp_game *g) {
    if (!outdoors(g) || g->trip || lp_blazing(g)) {
        return false;
    }
    int x, y;
    end_game(g, false);
    stop_seek(g);
    ground_spot(g, &x, &y);
    lp_world_mark(g, LP_BLAZE_3, x, y, 750);
    g->hits = 0;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        if (has(g, i) && p->action != LP_JUMP && !(is_typist(g, p) && typing_now(g))) {
            wake(p);
            release(g, p);
            emote(p, LP_BANG, 16);
            start(p, LP_IDLE, (uint16_t)between(g, 8, 20));
        }
    }
    return true;
}

static void choose(struct lp_game *g, struct lp_pet *p) {
    if (lp_blazing(g) && !p->in_game && !lp_aquarium(g) && !(is_typist(g, p) && typing_now(g))) {
        fight_fire(g, p);
        return;
    }
    p->goal = G_IDLE;
    p->carry = LP_NO_CARRY;
    if (p->in_game) {
        p->goal = G_GAME;
        start(p, LP_IDLE, 200);
        return;
    }
    if (is_typist(g, p) && typing_now(g)) {
        start(p, LP_TAP, 0);
        return;
    }
    if (g->prop == LP_LASER) {
        chase(g, p, G_LASER);
        return;
    }
    if (g->nap || g->calm_ticks >= SLEEP_TICKS) {
        if (at_home(g) || lp_aquarium(g)) {
            go_to_bed(g, p);
        } else {
            start(p, LP_IDLE, 10); /* they are about to go home, see lp_game_step() */
        }
        return;
    }
    /* do not settle down on the gap between the two screens */
    if (!lp_aquarium(g) && g->linked && iabs(PX(p->x) - LP_SCREEN_W) < 10) {
        walk_to(g, p, PX(p->x) < LP_SCREEN_W ? 18 : 46, PX(p->y), false, G_IDLE);
        return;
    }
    /* a power nap, one at a time so that somebody is always up */
    if (p->vigor < TIRED && !somebody_dozes(g)) {
        int x, y;
        if (!at_home(g) && chance(g, 12)) { /* time to go home, all of them */
            g->trip_wish = LP_ROOM + 1;
            g->place_t = (uint32_t)imin((int)g->place_t, 300);
        }
        if ((!at_home(g) && p->species != LP_BETTA) || p->species == LP_CAPY || chance(g, 35)) {
            /* right here */
            start(p, LP_DOZE, 400);
        } else {
            bed_of(g, slot_of(g, p), &x, &y);
            walk_to(g, p, x, y, false, G_DOZE);
        }
        return;
    }
    /* finish what is already lying around first */
    const uint8_t *deeds = trait(p)->deed;
    if (g->prop == LP_BALL && g->game != S_PASS && chance(g, 15 + 2 * deeds[D_BALL])) {
        chase(g, p, G_BALL);
        return;
    }
    if (g->prop == LP_CRITTER && g->prop_life > 0 && chance(g, 10 + 2 * deeds[D_CRITTER])) {
        chase(g, p, G_CRITTER);
        return;
    }
    if (g->game == S_NONE && g->game_cool == 0 && !g->seek &&
        chance(g, trait(p)->social + (g->mood >= 85 ? 15 : 0)) && start_game(g, p, S_NONE)) {
        return;
    }

    uint8_t weight[D_COUNT];
    bool night = lp_is_night(g->back.hour);
    for (int i = 0; i < D_COUNT; i++) {
        weight[i] = deeds[i];
    }
    if (night && p->species == LP_HAM) { /* up all night */
        weight[D_ZOOM] = (uint8_t)(weight[D_ZOOM] * 2);
        weight[D_TOY] = (uint8_t)(weight[D_TOY] * 2);
    } else if (night || (p->species == LP_HAM && g->back.hour > 8 && g->back.hour < 30)) {
        weight[D_LOAF] = (uint8_t)(weight[D_LOAF] * 2);
        weight[D_ZOOM] /= 2;
    }
    if (g->back.weather != LP_CLEAR && outdoors(g)) {
        weight[D_OUTSIDE] = (uint8_t)(weight[D_OUTSIDE] * 2);
    }
    if (raining(g) && !lp_loves_rain(p->species)) {
        weight[D_LOAF] = weight[D_GROOM] = 0;
    }
    if (g->back.visitor == LP_NOBODY) {
        weight[D_VISIT] = 0;
    }
    int deed = lp_pick_fresh(g, weight, p->did, D_COUNT, 2400);
    if (deed < 0 || !do_deed(g, p, deed)) {
        do_deed(g, p, D_STROLL);
    }
}

static void pounce(struct lp_pet *p, int x, int y) {
    p->facing = x < p->x ? LP_LEFT : LP_RIGHT;
    p->from_x = p->x;
    p->from_y = p->y;
    p->to_x = (int16_t)x;
    p->to_y = (int16_t)y;
    start(p, LP_POUNCE, 8);
}

/* What a command asked this pet to do, once it has room for it. */
static void act(struct lp_pet *p, uint8_t goal) {
    p->goal = G_IDLE;
    if (goal == G_FEED) {
        start(p, LP_EAT, EAT_TICKS);
    } else if (goal == G_PARTY) {
        emote(p, LP_NOTE, PARTY_TICKS);
        start(p, LP_DANCE, PARTY_TICKS);
    } else {
        start(p, LP_PETTED, PETTED_TICKS);
    }
}

/* Is the pet hidden by (or hiding) another one with a lower slot, or any? */
static bool crowded(const struct lp_game *g, const struct lp_pet *p, bool any) {
    int end = any ? LP_MAX_PETS : slot_of(g, p);
    for (int i = 0; i < end; i++) {
        const struct lp_pet *o = &g->pet[i];
        if (!has(g, i) || o == p) {
            continue;
        }
        int ox = PX(walking(o) ? o->tx : o->x), oy = PX(walking(o) ? o->ty : o->y);
        if (ox / LP_SCREEN_W == PX(p->x) / LP_SCREEN_W && iabs(oy - PX(p->y)) < 28) {
            return true;
        }
    }
    return false;
}

static void make_way_then(struct lp_game *g, struct lp_pet *p, uint8_t goal, bool any) {
    tidy(g, p);
    if (crowded(g, p, any)) {
        int x, y;
        random_spot(g, p, &x, &y);
        walk_to(g, p, x, y, true, goal);
    } else {
        act(p, goal);
    }
}

static void arrive(struct lp_game *g, struct lp_pet *p) {
    switch (p->goal) {
    case G_SLEEP: {
        bool someone_up = false;
        for (int i = 0; i < LP_MAX_PETS; i++) {
            someone_up |= has(g, i) && !bedtime(&g->pet[i]);
        }
        if (!someone_up) {
            drop_prop(g);
        }
        start(p, LP_SLEEP, 0);
        break;
    }
    case G_BALL:
        if (g->prop == LP_BALL && g->game != S_PASS) {
            p->facing = g->prop_x < p->x ? LP_LEFT : LP_RIGHT;
            start(p, LP_SWIPE, 6);
        } else {
            settle(g, p);
        }
        break;
    case G_CRITTER:
        if (g->prop == LP_CRITTER) {
            p->caught = chance(g, 40);
            pounce(p, g->prop_x, p->y);
        } else {
            settle(g, p);
        }
        break;
    case G_LASER:
        if (g->prop == LP_LASER) { /* the dot always gets away */
            p->caught = 0;
            pounce(p, g->prop_x, g->prop_y > Q(PET_MIN_Y) ? g->prop_y : Q(PET_MIN_Y));
        } else {
            settle(g, p);
        }
        break;
    case G_SPECIAL:
        start(p, LP_SPECIAL, SPECIAL_TICKS);
        break;
    case G_FEED:
    case G_PARTY:
    case G_PAT:
        act(p, p->goal);
        break;
    case G_CALL:
        emote(p, LP_HEART, 20);
        start(p, LP_HAPPY, 24);
        break;
    case G_DOZE:
        p->goal = G_IDLE;
        start(p, LP_DOZE, (uint16_t)(p->vigor < TIRED ? 400 : between(g, 90, 160)));
        break;
    case G_DIG:
    case G_BUILD:
        if (p->species == LP_BETTA) {
            start(p, LP_BLOW, 50);
            break;
        }
        p->facing = PX(p->x) % LP_SCREEN_W > 16 ? LP_LEFT : LP_RIGHT;
        start(p, LP_DIG, 28);
        break;
    case G_SPLASH:
        p->zoom_left = 4;
        hop(g, p, 7, 12);
        break;
    case G_HOARD:
        start(p, LP_EAT, EAT_TICKS);
        break;
    case G_SMELL:
        if (chance(g, 50)) {
            p->carry = LP_FLOWER;
        }
        emote(p, LP_HEART, 16);
        start(p, LP_SIT, 26);
        p->look = LP_LOOK_DOWN;
        break;
    case G_GAZE:
        start(p, LP_GAPE, (uint16_t)between(g, 30, 60));
        break;
    case G_VISIT:
        emote(p, LP_HEART, 18);
        start(p, LP_WAVE, 20);
        break;
    case G_FRONT:
        emote(p, p->carry ? LP_HEART : LP_QUESTION, 26);
        start(p, LP_WAVE, 28);
        break;
    case G_SAVE:
        face_mark(g, p);
        start(p, LP_WAVE, 18);
        break;
    case G_UNWRAP:
        p->goal = G_IDLE;
        if (g->gift != LP_BARE) {
            lp_world_mark(g, LP_GIFT_OPEN, g->back.mark_x, g->back.mark_y, 40);
            p->wear = g->gift;
            p->loan_t = 0;
            g->gift = LP_BARE;
            emote(p, LP_STAR, 34);
            start(p, LP_PHOTO, 34);
        } else {
            settle(g, p);
        }
        break;
    case G_SEARCH:
        if (p->zoom_left > 0) { /* not here ... */
            int x, y;
            p->zoom_left--;
            emote(p, LP_QUESTION, 24);
            random_spot(g, p, &x, &y);
            walk_to(g, p, x, y, false, G_SEARCH);
        } else { /* ... but here! */
            static const uint8_t finds[] = {LP_BONE, LP_FLOWER, LP_COIN};
            p->goal = G_IDLE;
            emote(p, LP_STAR, 26);
            start(p, LP_PHOTO, 26);
            p->carry = finds[rndn(g, 3)];
        }
        break;
    case G_FETCH:
        start(p, LP_DIG, 8);
        break;
    case G_DOUSE:
        face_mark(g, p);
        start(p, LP_WAVE, 11);
        break;
    case G_POSE:
        p->goal = G_IDLE;
        start(p, LP_PHOTO, 34);
        break;
    case G_LEAVE: /* goodbye, see you soon */
        emote(p, LP_HEART, 18);
        start(p, LP_WAVE, 20);
        break;
    case G_HIDE:
        start(p, LP_HIDE, 400);
        break;
    case G_UFO:
        start(p, LP_IDLE, 200);
        break;
    case G_GAME:
    case G_TAP:
        settle(g, p);
        break;
    default:
        if (p->zoom_left > 0) {
            int x, y;
            p->zoom_left--;
            random_spot(g, p, &x, &y);
            walk_to(g, p, x, y, true, G_IDLE);
        } else {
            settle(g, p);
        }
        break;
    }
}

/* =========================================================================
 *  Actions
 * ========================================================================= */

static void walk_step(struct lp_game *g, struct lp_pet *p) {
    if (p->goal == G_TRIP) {
        return; /* trip_step() moves it */
    }
    bool run = p->action != LP_WALK;
    int lo, hi;
    x_range(g, &lo, &hi);

    /* chase moving things; stop beside them, not on top */
    if (p->goal == G_BALL || p->goal == G_CRITTER || p->goal == G_LASER) {
        uint8_t want = p->goal == G_BALL ? LP_BALL
                                         : p->goal == G_CRITTER ? LP_CRITTER : LP_LASER;
        if (g->prop != want) {
            settle(g, p);
            return;
        }
        int px = PX(g->prop_x), py = iclamp(PX(g->prop_y), PET_MIN_Y, PET_MAX_Y);
        int off = PX(p->x) < px ? -10 : 10;
        if (px + off < lo || px + off > hi) {
            off = -off;
        }
        p->tx = Q(iclamp(px + off, lo, hi));
        p->ty = Q(py);
        int reach = p->goal == G_BALL ? 12 : 18;
        if (iabs(PX(p->x) - px) <= reach && iabs(PX(p->y) - py) <= 6) {
            p->z = 0;
            arrive(g, p);
            return;
        }
    }

    int speed = run ? trait(p)->run : trait(p)->walk;
    if (p->species == LP_CAT && p->goal == G_CRITTER && !run) { /* stalking */
        speed = 9;
    }
    if (p->in_game) {
        if (g->game == S_PARADE && slot_of(g, p) != g->player[0]) {
            speed = 26; /* keep up! */
        } else if (g->game == S_TAG) { /* the chaser is a bit faster */
            speed = slot_of(g, p) == g->player[g->game_step & 1] ? 50 : 32;
        } else if (g->game == S_RACE && g->game_step == 2) { /* anybody can win */
            speed = between(g, 14, 40);
        } else {
            speed = imax(speed, run ? 36 : 18); /* nobody likes to wait */
        }
    } else if (p->vigor < TIRED) {
        speed = speed * 3 / 4;
    }
    if (g->forward > 0) { /* redo: fast forward */
        speed *= 2;
    }

    bool done = false;
    if (p->species == LP_FROG || p->species == LP_BUNNY) { /* these hop */
        int period = run ? 5 : 8;
        int phase = p->t % period;
        if (phase >= 1 && phase <= 4) {
            done = move(p, speed * period / 4);
            p->z = arc(phase, 5, run ? 9 : 6);
        } else {
            p->z = 0;
            face_toward(p, p->tx - p->x, p->ty - p->y);
        }
    } else {
        done = move(p, speed);
    }

    if (done || p->t >= p->len) {
        p->z = 0;
        arrive(g, p);
    }
}

static void special_step(struct lp_game *g, struct lp_pet *p) {
    int t = p->t;
    p->z = 0;
    switch (p->species) {
    case LP_CAT: /* hop into the box, duck, peek around, hop out */
        p->z = t < 7 ? arc(t, 7, 12) : t > 50 ? arc(t - 50, 8, 14) : 0;
        p->look = (t > 26 && t < 36)    ? LP_LOOK_LEFT
                  : (t >= 36 && t < 46) ? LP_LOOK_RIGHT
                                        : LP_AHEAD;
        break;
    case LP_HAM:
        p->facing = (t > 30 && t < 46) ? LP_LEFT : LP_RIGHT;
        break;
    case LP_DOG: /* digging */
        p->facing = LP_RIGHT;
        break;
    case LP_PENGUIN: /* belly sliding to and fro */
        p->facing = (t % 20) < 10 ? LP_RIGHT : LP_LEFT;
        break;
    case LP_BANANA:
        p->z = (uint8_t)((t & 3) == 1 ? 3 : (t & 3) == 2 ? 2 : 0);
        break;
    case LP_TAMA: /* trampoline: every bounce goes higher */
        p->z = arc(t % 10, 10, imin(30, 10 + (t / 10) * 6));
        break;
    case LP_PARROT: /* chattering on its perch */
        p->facing = ((t / 25) & 1) ? LP_LEFT : LP_RIGHT;
        p->look = ((t / 14) & 1) ? LP_LOOK_UP : LP_AHEAD;
        if (t % 24 == 8) {
            emote(p, LP_NOTE, 10);
        }
        break;
    case LP_BETTA: /* fins spread, facing you sideways; see the renderer */
        break;
    case LP_AXOLOTL: /* bobbing in the water */
        p->z = (uint8_t)(((t / 4) & 1) * 2);
        break;
    default:
        break;
    }
    if (t >= p->len) {
        have_fun(g, 2);
        if (p->species == LP_HAM) { /* the larder is full, the cheeks are empty */
            p->extra = 0;
        }
        emote(p, LP_HEART, 14);
        start(p, LP_HAPPY, 12);
    }
}

static void tap_step(struct lp_game *g, struct lp_pet *p) {
    p->tap_ticks++;
    p->look = g->last_side == 1   ? LP_LOOK_LEFT
              : g->last_side == 2 ? LP_LOOK_RIGHT
                                  : LP_LOOK_DOWN;
    if (!is_typist(g, p)) { /* done for now, back to playing */
        if (p->tap_ticks > 60) {
            emote(p, LP_HEART, 12);
            start(p, LP_HAPPY, 12);
        } else {
            start(p, LP_IDLE, 10);
        }
        p->tap_ticks = 0;
    } else if (g->quiet_ticks > 20) {
        start(p, LP_IDLE, 10);
    } else if (p->tap_ticks > 90 && chance(g, 4)) { /* a little dance in between */
        emote(p, LP_NOTE, 20);
        start(p, LP_DANCE, 20);
        p->tap_ticks = 0;
    }
}

static void action_step(struct lp_game *g, struct lp_pet *p) {
    p->t++;

    switch (p->action) {
    case LP_IDLE:
        if (p->emote == LP_QUESTION && p->emote_t > 0) { /* looking around */
            p->look = (p->emote_t / 7) & 1 ? LP_LOOK_LEFT : LP_LOOK_RIGHT;
        } else if (!p->in_game && g->prop == LP_NO_PROP && p->t % 8 == 0 && chance(g, 45)) {
            p->look = (uint8_t)between(g, LP_AHEAD, LP_LOOK_DOWN);
        }
        if (p->t >= p->len) {
            if (p->goal == G_BALL && g->prop == LP_BALL) {
                chase(g, p, G_BALL);
            } else if (p->goal == G_CRITTER && g->prop == LP_CRITTER) {
                chase(g, p, G_CRITTER);
            } else {
                choose(g, p);
            }
        }
        break;
    case LP_SIT:
        if (p->t >= p->len) {
            if (p->carry == LP_CUP) { /* wide awake */
                p->carry = LP_NO_CARRY;
                p->vigor = 100;
                do_deed(g, p, D_ZOOM);
                break;
            }
            choose(g, p);
        }
        break;
    case LP_GROOM:
        if (p->t >= p->len) {
            if (p->goal == G_CALL) { /* all right, all right, coming */
                walk_to(g, p, PX(p->tx), PX(p->ty), false, G_CALL);
                break;
            }
            if (chance(g, 25)) { /* and something nice to wear */
                dress_up(g, p);
            }
            choose(g, p);
        }
        break;
    case LP_WALK:
    case LP_RUN:
    case LP_SLIDE:
        walk_step(g, p);
        if (p->action == LP_RUN && g->back.mark == LP_PEEL && !p->in_game &&
            p->species != LP_BANANA && distance(p->x - Q(g->back.mark_x), p->y - Q(g->back.mark_y)) < Q(7)) {
            int dir = p->facing == LP_LEFT ? -14 : 14; /* whoops! */
            g->mark_t = 1;
            p->zoom_left = 0;
            emote(p, LP_BANG, 12);
            leap(g, p, PX(p->x) + dir, PX(p->y) + 8, 9, 16);
            p->goal = G_DIG; /* lands on its behind, see LP_JUMP */
        }
        break;
    case LP_JUMP:
        if (p->goal == G_UFO) { /* up into the beam and back down again */
            int t = g->visit_t;
            if (g->back.visitor != LP_UFO || t >= 122) {
                g->lifted = 0;
                p->goal = G_IDLE;
                emote(p, LP_QUESTION, 24);
                start(p, LP_SHAKE, 14);
            } else {
                p->z = (uint8_t)iclamp(t < 84 ? (t - 60) : t < 104 ? 24 + ((t / 4) & 1) : (122 - t) * 3 / 2, 0, 26);
                p->facing = (t / 5) & 1 ? LP_LEFT : LP_RIGHT;
            }
            break;
        }
        if (p->goal == G_TWIRL) { /* round and round */
            int vx, vy, lo, hi;
            visitor_at(g, &vx, &vy);
            x_range(g, &lo, &hi);
            if (g->back.visitor != LP_TWISTER || p->t > 40) {
                g->lifted = 0;
                p->goal = G_IDLE;
                emote(p, LP_STAR, 26); /* dizzy, and wants to do it again */
                start(p, LP_SHAKE, 18);
            } else {
                p->x = Q(iclamp(vx, lo, hi));
                p->z = (uint8_t)imin(24, p->t * 2);
                p->facing = (p->t / 2) & 1 ? LP_LEFT : LP_RIGHT;
            }
            break;
        }
        if (p->species == LP_BUNNY && p->zoom_left > 0) { /* twists in the air */
            p->facing = (p->t / 2) & 1 ? LP_LEFT : LP_RIGHT;
        }
        p->x = (int16_t)(p->from_x + (p->to_x - p->from_x) * (int)imin(p->t, p->len) / p->len);
        p->y = (int16_t)(p->from_y + (p->to_y - p->from_y) * (int)imin(p->t, p->len) / p->len);
        p->z = (uint8_t)iclamp(arc(p->t, p->len, p->jump_h) + p->from_z +
                                   (p->to_z - p->from_z) * (int)imin(p->t, p->len) / p->len,
                               0, 31);
        if (p->t < p->len) {
            break;
        }
        if (p->goal == G_SPLASH && g->back.mark == LP_PUDDLE) {
            if (p->zoom_left-- > 1) {
                hop(g, p, 7, 12);
            } else {
                p->zoom_left = 0;
                p->goal = G_IDLE;
                have_fun(g, 2);
                emote(p, LP_HEART, 14);
                start(p, LP_HAPPY, 12);
            }
        } else if (p->goal == G_DIG) { /* slipped on the peel */
            p->goal = G_IDLE;
            emote(p, LP_ANGRY, 20);
            start(p, LP_SHAKE, 14);
        } else if (p->zoom_left > 0 && !p->in_game &&
                   (p->species == LP_FROG || p->species == LP_BUNNY)) {
            int x, y;
            p->zoom_left--;
            random_spot(g, p, &x, &y);
            leap(g, p, x, y, p->species == LP_FROG ? 11 : 8, p->species == LP_FROG ? 26 : 18);
        } else {
            uint8_t up = p->to_z;
            settle(g, p);
            p->z = p->in_game ? up : 0; /* on somebody's back */
        }
        break;
    case LP_HAPPY:
        p->z = arc(p->t % 6, 6, 6);
        if (p->t >= p->len) {
            if (p->goal == G_CALL) { /* stay with you for a while */
                p->goal = G_IDLE;
                start(p, LP_SIT, 60);
            } else {
                settle(g, p);
            }
        }
        break;
    case LP_EAT:
        if (p->goal != G_HOARD) { /* a leap to catch it in mid-air */
            p->z = p->species == LP_BETTA || p->t < 6 ? 0 : arc(p->t - 6, 7, 9);
        }
        if (p->t >= p->len) {
            p->vigor = (uint8_t)imin(100, p->vigor + 12);
            if (p->species == LP_HAM && p->extra < 3) {
                p->extra++;
            }
            if (p->goal == G_HOARD) {
                p->goal = G_IDLE;
                start(p, LP_IDLE, 6);
                break;
            }
            cheer(g, 3);
            emote(p, LP_HEART, 16);
            start(p, LP_HAPPY, 14);
        }
        break;
    case LP_PETTED:
        if (g->stroking && slot_of(g, p) == g->last_stroked) { /* purring */
            p->len = (uint16_t)(p->t + 12);
            if (p->t % 20 == 10) {
                emote(p, LP_HEART, 16);
                cheer(g, 1);
            }
            if (p->t > 120) { /* so nice that it dozes off */
                start(p, LP_DOZE, 300);
                break;
            }
        }
        if (p->t >= p->len) {
            emote(p, LP_HEART, 14);
            start(p, LP_HAPPY, 10);
        }
        break;
    case LP_SWIPE:
        if (p->t == 2 && g->prop == LP_BALL && g->game != S_PASS) {
            int dir = g->prop_x < p->x ? -1 : 1;
            g->prop_vx = (int16_t)(dir * between(g, 30, 70));
            g->prop_vy = (int16_t)(between(g, 40, 90) * (chance(g, 50) ? 1 : -1));
            g->prop_life = 300;
            g->kicks++;
        }
        if (p->t >= p->len) {
            if (p->in_game || g->prop != LP_BALL) {
                settle(g, p);
            } else if (g->kicks >= 6) {
                drop_prop(g);
                emote(p, LP_HEART, 12);
                start(p, LP_HAPPY, 12);
            } else {
                p->goal = G_BALL; /* watch it roll, then go after it */
                start(p, LP_IDLE, 6);
            }
        }
        break;
    case LP_POUNCE: {
        bool frog = p->species == LP_FROG; /* the frog stays put and uses its tongue */
        if (!frog) {
            p->x = (int16_t)(p->from_x + (p->to_x - p->from_x) * (int)imin(p->t, p->len) / p->len);
            p->y = (int16_t)(p->from_y + (p->to_y - p->from_y) * (int)imin(p->t, p->len) / p->len);
            p->z = arc(p->t, p->len, 16);
        }
        if (p->t == 4 && g->prop == LP_CRITTER && !p->caught) {
            g->prop_vx = (int16_t)(g->prop_x < p->x ? -40 : 40);
            g->prop_vy = -40;
        }
        if (p->t == 5 && p->caught && g->prop == LP_CRITTER) {
            drop_prop(g);
        }
        if (p->t >= p->len) {
            int lo, hi;
            x_range(g, &lo, &hi);
            p->x = (int16_t)iclamp(p->x, Q(lo), Q(hi));
            if (p->caught) {
                p->caught = 0;
                emote(p, LP_HEART, 14);
                start(p, LP_HAPPY, 14);
            } else if (g->prop == LP_LASER) {
                p->goal = G_IDLE; /* again! */
                start(p, LP_IDLE, 3);
            } else if (g->prop == LP_CRITTER && chance(g, 60)) {
                p->goal = G_CRITTER;
                start(p, LP_IDLE, 6);
            } else {
                settle(g, p);
            }
        }
        break;
    }
    case LP_DANCE:
        p->z = (uint8_t)((p->t & 3) == 1 ? 3 : (p->t & 3) == 2 ? 2 : 0);
        if (p->t >= p->len) {
            settle(g, p);
        }
        break;
    case LP_TAP:
        tap_step(g, p);
        break;
    case LP_YAWN:
        if (p->t >= p->len) {
            int x, y;
            sleep_spot(g, slot_of(g, p), &x, &y);
            walk_to(g, p, x, y, false, G_SLEEP);
        }
        break;
    case LP_WAKE:
        if (p->t >= p->len) {
            settle(g, p);
        }
        break;
    case LP_SPECIAL:
        special_step(g, p);
        break;
    case LP_LOAF:
    case LP_SHAKE:
    case LP_PHOTO:
    case LP_COVER:
    case LP_STRETCH:
    case LP_GAPE:
    case LP_SHOUT:
        if (p->t >= p->len) {
            settle(g, p);
        }
        break;
    case LP_DOZE: /* until it is fit again */
        if (p->t % 4 == 0 && p->vigor < 100) {
            p->vigor++;
        }
        if (p->t >= p->len || p->vigor >= 92) {
            if (p->t < 80 && p->t < p->len) {
                break; /* lying down for a second looks silly */
            }
            start(p, LP_STRETCH, 14);
        }
        break;
    case LP_HIDE:
        if (!p->in_game && p->t >= p->len) { /* peekaboo! */
            emote(p, LP_BANG, 10);
            hop(g, p, 8, 14);
        }
        break;
    case LP_BLOW:
        if (p->t >= p->len) {
            if (p->goal == G_BUILD && p->species == LP_BETTA) {
                p->extra = (uint8_t)imin(3, p->extra + 1);
                emote(p, LP_HEART, 14);
            }
            p->goal = G_IDLE;
            settle(g, p);
        }
        break;
    case LP_DIG:
        if (p->t < p->len || p->in_game) {
            break;
        }
        if (p->goal == G_FETCH) { /* the bucket is full */
            p->carry = lp_blazing(g) ? LP_BUCKET : LP_NO_CARRY;
            choose(g, p);
        } else if (p->goal == G_BUILD) {
            built(g, p);
        } else if (p->goal == G_DIG && p->carry == LP_BONE) { /* nobody will find it here */
            g->bone = true;
            g->bone_x = (int16_t)edge_x(g, PX(p->x));
            g->bone_y = (uint8_t)PX(p->y);
            p->carry = LP_NO_CARRY;
            start(p, LP_HAPPY, 12);
        } else if (p->goal == G_DIG && g->bone) { /* there it is! */
            g->bone = false;
            if (g->back.mark == LP_MOUND) {
                g->back.mark = LP_NO_MARK;
            }
            p->carry = LP_BONE;
            emote(p, LP_HEART, 20);
            start(p, LP_HAPPY, 26);
        } else {
            settle(g, p);
        }
        break;
    case LP_WAVE:
        if (p->goal == G_SAVE && p->t == 9) { /* in it goes, and the lid shuts */
            p->carry = LP_NO_CARRY;
            lp_world_mark(g, LP_CHEST, g->back.mark_x, g->back.mark_y, 35);
            emote(p, LP_HEART, 14);
        }
        if (p->goal == G_DOUSE && p->t == 6) { /* splash! */
            p->carry = LP_NO_CARRY;
            if (lp_blazing(g) && ++g->hits % 2 == 0) {
                g->back.mark--;
                if (!lp_blazing(g)) { /* it is out! */
                    g->mark_t = 70;
                    cheer(g, 6);
                    for (int i = 0; i < LP_MAX_PETS; i++) {
                        struct lp_pet *o = &g->pet[i];
                        if (has(g, i) && !o->in_game && !is_typist(g, o)) {
                            o->goal = G_IDLE;
                            o->carry = LP_NO_CARRY;
                            emote(o, LP_STAR, 30);
                            start(o, LP_HAPPY, 30);
                        }
                    }
                    break;
                }
            }
        }
        if (p->t >= p->len) {
            if (p->goal == G_LEAVE) {
                remove_pet(g, slot_of(g, p));
                break;
            }
            p->goal = G_IDLE;
            p->carry = LP_NO_CARRY;
            settle(g, p);
        }
        break;
    case LP_SLEEP:
    default:
        break;
    }
}

/* Eyes follow whatever is moving around. */
static void watch(struct lp_game *g, struct lp_pet *p) {
    if (g->perch == slot_of(g, p) + 1) {
        p->look = LP_LOOK_CROSS;
        return;
    }
    if (p->in_game || (p->action != LP_IDLE && p->action != LP_SIT && p->action != LP_LOAF)) {
        return;
    }
    if (g->arrow_t > 0) { /* and the arrow keys */
        p->look = g->arrow;
        return;
    }
    if (g->prop == LP_NO_PROP && g->back.visitor != LP_NOBODY && p->emote_t == 0) {
        int x, y; /* a stranger! */
        visitor_at(g, &x, &y);
        if (x > -4 && x < 2 * LP_SCREEN_W + 4) {
            int dx = x - PX(p->x);
            p->look = iabs(dx) > 8 ? (dx < 0 ? LP_LOOK_LEFT : LP_LOOK_RIGHT)
                                   : (y < PX(p->y) ? LP_LOOK_UP : LP_LOOK_DOWN);
            return;
        }
    }
    if (g->prop == LP_NO_PROP) { /* or on a friend passing by */
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (has(g, i) && &g->pet[i] != p && walking(&g->pet[i]) && p->emote_t == 0) {
                face_partner(p, &g->pet[i]);
                return;
            }
        }
        return;
    }
    int dx = PX(g->prop_x) - PX(p->x);
    int dy = PX(g->prop_y) - PX(p->y);
    if (iabs(dx) > 8) {
        p->look = dx < 0 ? LP_LOOK_LEFT : LP_LOOK_RIGHT;
    } else {
        p->look = dy < -10 ? LP_LOOK_UP : LP_LOOK_DOWN;
    }
    /* a butterfly may settle on a patient pet */
    if (g->prop == LP_CRITTER && !g->perch && p->species != LP_FROG && p->species != LP_BETTA &&
        g->prop_life > 0 &&
        iabs(dx) < 14 && iabs(dy) < 30 && chance(g, 3)) {
        g->perch = (uint8_t)(slot_of(g, p) + 1);
        g->perch_t = 30;
        p->len = (uint16_t)(p->t + 34);
        p->goal = G_IDLE;
    }
}

static bool resting(const struct lp_pet *p) {
    return p->action == LP_IDLE || p->action == LP_SIT || p->action == LP_GROOM ||
           p->action == LP_LOAF;
}

/* A resting pet should not sit on top of another one, or in the way of a game. */
static void make_room(struct lp_game *g) {
    for (int i = LP_MAX_PETS - 1; i >= 0; i--) {
        struct lp_pet *p = &g->pet[i];
        if (!has(g, i) || p->in_game || !resting(p) || g->perch == i + 1) {
            continue;
        }
        for (int j = 0; j < LP_MAX_PETS; j++) {
            const struct lp_pet *o = &g->pet[j];
            if (j == i || !has(g, j) || !(o->in_game || (j < i && resting(o)))) {
                continue;
            }
            if ((PX(o->x) >= LP_SCREEN_W) == (PX(p->x) >= LP_SCREEN_W) &&
                iabs(PX(o->y) - PX(p->y)) < 28) {
                int x, y;
                random_spot(g, p, &x, &y);
                walk_to(g, p, x, y, false, G_IDLE);
                break;
            }
        }
    }
}

/* =========================================================================
 *  The keyboard: typing and status changes
 * ========================================================================= */

/* May a key press pull the pet out of what it is doing right now? */
static bool interruptible(const struct lp_pet *p) {
    switch (p->action) {
    case LP_IDLE:
    case LP_SIT:
    case LP_GROOM:
    case LP_HAPPY:
    case LP_YAWN:
    case LP_DANCE:
    case LP_LOAF:
    case LP_DOZE:
    case LP_SHAKE:
    case LP_WAVE:
    case LP_PHOTO:
    case LP_COVER:
    case LP_STRETCH:
    case LP_GAPE:
    case LP_SHOUT:
    case LP_BLOW:
        return true;
    case LP_DIG:
        return !p->in_game;
    case LP_WALK:
    case LP_RUN:
    case LP_SLIDE:
        return p->goal != G_LASER && p->goal != G_CALL && p->goal < G_FEED;
    case LP_SPECIAL:
        return p->t > 8;
    default:
        return false;
    }
}

static bool interruptible_or_tapping(const struct lp_pet *p) {
    return p->action == LP_TAP || interruptible(p);
}

static uint8_t pick_typist(struct lp_game *g) { /* they take turns */
    for (int k = 1; k <= LP_MAX_PETS; k++) {
        int i = (g->last_typist + k) % LP_MAX_PETS;
        if (has(g, i) && !bedtime(&g->pet[i])) {
            g->last_typist = (uint8_t)i;
            return (uint8_t)(i + 1);
        }
    }
    return 0;
}

static void typing(struct lp_game *g, const struct lp_input *in) {
    int keys = in->keys_left + in->keys_right;
    bool pressed = keys > 0 || in->typed > 0;

    if (pressed || in->steer) {
        g->calm_ticks = 0;
    } else if (g->calm_ticks < 60000) {
        g->calm_ticks++;
    }
    if (pressed && !g->nap) {
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (has(g, i)) {
                wake(&g->pet[i]);
            }
        }
    }

    if (in->typed > 0) {
        if (!g->typed_before || g->quiet_ticks >= TYPE_PAUSE) {
            g->session = TYPE_SESSION;
            g->typist = 0;
        }
        g->typed_before = true;
        g->quiet_ticks = 0;
    } else if (g->quiet_ticks < 60000) {
        g->quiet_ticks++;
    }

    if (in->keys_left) {
        g->last_side = 1;
    } else if (in->keys_right) {
        g->last_side = 2;
    }
    g->oops = (uint8_t)imin(30, g->oops + in->backspaces * 5);
    if (g->oops > 0) {
        g->oops--;
    }
    g->key_acc = (uint16_t)(g->key_acc + in->typed);
    if (g->key_acc >= 40) {
        g->key_acc = 0;
        cheer(g, 1);
    }
    g->snack_keys = (uint16_t)imin(SNACK_EVERY, g->snack_keys + in->typed);
    /* settles at 1024 times the keys per tick, over about six seconds */
    g->speed = (uint16_t)imin(60000, g->speed - g->speed / 64 + in->typed * 16);
    if (in->typed > 0) {
        if ((g->typed_total + in->typed) / MILESTONE > g->typed_total / MILESTONE) {
            g->party_due = true;
        }
        g->typed_total += in->typed;
        g->back.garden = lp_garden_level(g->typed_total);
        if (g->unlocked < LP_CROWN && g->typed_total >= EARNED[g->unlocked]) {
            g->gift = ++g->unlocked;
        }
    }

    if (g->session == 0 || g->trip) { /* on an outing nobody types along */
        return;
    }
    g->session--;
    if (g->typist == 0 || !has(g, g->typist - 1)) {
        g->typist = pick_typist(g);
        if (g->typist == 0) {
            return;
        }
    }
    struct lp_pet *p = &g->pet[g->typist - 1];

    if (in->typed > 0 && p->action != LP_TAP && interruptible(p)) {
        release(g, p);
        if (p->action == LP_SPECIAL) { /* hop out of the toy first */
            p->y = (int16_t)imin(p->y + Q(28), Q(PET_MAX_Y - 5));
        }
        p->tap_ticks = 0;
        tidy(g, p);
        start(p, LP_TAP, 0);
    }
    if (in->enters > 0 && p->action == LP_TAP) {
        hop(g, p, 7, 12);
    }
    if (g->oops > 12 && p->emote_t == 0) {
        emote(p, LP_SWEAT, 14);
    }
    if (g->snack_keys >= SNACK_EVERY && p->action == LP_TAP) {
        g->snack_keys = 0;
        emote(p, LP_BANG, 8);
        start(p, LP_EAT, EAT_TICKS);
    }
}

/* Somebody who can show how it feels about the keyboard. */
static struct lp_pet *attentive(struct lp_game *g) {
    if (g->trip) {
        return NULL;
    }
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < LP_MAX_PETS; i++) {
            struct lp_pet *p = &g->pet[i];
            if (!has(g, i) || bedtime(p) || is_typist(g, p)) {
                continue;
            }
            bool calm = p->action == LP_IDLE || p->action == LP_SIT || p->action == LP_GROOM;
            if ((pass == 0 && calm && !p->in_game) || (pass == 1 && interruptible(p))) {
                return p;
            }
        }
    }
    return NULL;
}

void lp_game_event(struct lp_game *g, uint8_t event) {
    static const uint8_t bubbles[] = {
        [LP_EV_USB_IN] = LP_BOLT,       [LP_EV_USB_OUT] = LP_BANG,
        [LP_EV_BT_ON] = LP_HEART,       [LP_EV_BT_OFF] = LP_QUESTION,
        [LP_EV_BATTERY] = LP_BATTERY,   [LP_EV_SPLIT_LOST] = LP_QUESTION,
        [LP_EV_SPLIT_BACK] = LP_HEART,
    };
    if (event > LP_EV_SPLIT_BACK) {
        return;
    }

    struct lp_pet *p = attentive(g);
    if (p == NULL) { /* everybody is busy or asleep: just the bubble */
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (has(g, i)) {
                emote(&g->pet[i], bubbles[event], 24);
                return;
            }
        }
        return;
    }
    release(g, p);
    emote(p, bubbles[event], 26);

    switch (event) {
    case LP_EV_USB_IN:
    case LP_EV_BT_ON:
    case LP_EV_SPLIT_BACK:
        start(p, LP_HAPPY, 18);
        break;
    case LP_EV_USB_OUT:
        hop(g, p, 8, 9);
        break;
    case LP_EV_BATTERY:
        start(p, LP_SIT, 40);
        break;
    default: /* searching: looks left and right */
        start(p, LP_IDLE, 28);
        break;
    }
}

/* =========================================================================
 *  What you are working on
 * ========================================================================= */

/* Who reacts: somebody with time, else the one typing along. */
static struct lp_pet *reactor(struct lp_game *g) {
    struct lp_pet *p = attentive(g);
    if (p == NULL && g->session > 0 && g->typist > 0 && has(g, g->typist - 1) &&
        interruptible(&g->pet[g->typist - 1])) {
        p = &g->pet[g->typist - 1];
    }
    if (p != NULL) {
        release(g, p);
    }
    return p;
}

static void everybody(struct lp_game *g, uint8_t action, uint16_t ticks, uint8_t bubble) {
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        if (has(g, i) && !bedtime(p) && !is_typist(g, p) && interruptible(p)) {
            release(g, p);
            tidy(g, p);
            start(p, action, ticks);
            if (bubble != LP_NO_EMOTE) {
                emote(p, bubble, (uint8_t)imin(ticks, 60));
            }
        }
    }
}

/* Somebody who is not busy with the others, for the small reactions. */
static struct lp_pet *idler(struct lp_game *g) {
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[(i + g->clock) % LP_MAX_PETS];
        if (has(g, slot_of(g, p)) && !p->in_game && !bedtime(p) && !is_typist(g, p) &&
            p->goal != G_LEAVE && interruptible(p)) {
            release(g, p);
            return p;
        }
    }
    return NULL;
}

/* Everybody puts something on for a while. */
static void dress_all(struct lp_game *g, uint8_t wear, uint16_t ticks) {
    for (int i = 0; i < LP_MAX_PETS; i++) {
        lend(&g->pet[i], wear, ticks);
    }
}

/* Somebody passes by, if the way is free. */
static void guest(struct lp_game *g, uint8_t visitor) {
    bool swims = visitor == LP_SHOAL || visitor == LP_TURTLE || visitor == LP_SUBMARINE;
    if (g->back.visitor != LP_NOBODY || g->trip || (lp_aquarium(g) && !swims)) {
        return;
    }
    g->back.visitor = visitor;
    g->back.aim = (uint8_t)(g->linked ? rndn(g, 4) : g->side);
    g->back.visit_t = 0;
    g->visit_t = 0;
    g->visited[visitor] = g->clock + 1;
    g->anchor = g->cam;
}

static void comfort(struct lp_game *g) { /* there, there */
    struct lp_pet *p = reactor(g);
    if (p != NULL) {
        walk_to(g, p, screen_x(g, PX(p->x) >= LP_SCREEN_W, 16), PET_MAX_Y, true, G_FRONT);
        p->carry = LP_FLOWER;
    }
}

static void react(struct lp_game *g, int work) {
    if (g->trip || lp_blazing(g)) {
        return;
    }
    if (work == LP_WORK_LOUDER) {
        g->loud = (uint16_t)imin(120, g->loud + 12);
        if (g->loud > 70) { /* ouch, too loud! */
            everybody(g, LP_COVER, 16, LP_SWEAT);
            return;
        }
    } else if (work == LP_WORK_PHOTO) { /* say cheese */
        everybody(g, LP_PHOTO, 24, LP_NO_EMOTE);
        g->flash_t = 24;
        return;
    } else if (work == LP_WORK_MUSIC) {
        everybody(g, LP_DANCE, 32, LP_NOTE);
        for (int i = 0; i < LP_MAX_PETS; i++) {
            lend(&g->pet[i], LP_PHONES, 160);
        }
        return;
    } else if (work == LP_WORK_UNDO) { /* time runs backwards */
        g->rewind = 30;
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (has(g, i) && walking(&g->pet[i])) {
                return;
            }
        }
    }

    bool wet = lp_aquarium(g);
    struct lp_pet *p = NULL;
    switch (work) { /* what concerns everybody, or only needs somebody who is free */
    case LP_WORK_REDO:
        g->forward = 40;
        everybody(g, LP_IDLE, 2, LP_NO_EMOTE);
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (has(g, i) && g->pet[i].action == LP_IDLE && !g->pet[i].in_game) {
                do_deed(g, &g->pet[i], D_STROLL);
            }
        }
        return;
    case LP_WORK_ALL:
        g->marked_t = 30;
        everybody(g, LP_HAPPY, 18, LP_NO_EMOTE);
        return;
    case LP_WORK_SEND:
        guest(g, LP_PLANE);
        return;
    case LP_WORK_SWITCH: /* everybody changes places */
        for (int i = 0; i < LP_MAX_PETS; i++) {
            p = &g->pet[i];
            if (!has(g, i) || bedtime(p) || is_typist(g, p) || !interruptible(p)) {
                continue;
            }
            release(g, p);
            if (wet) {
                walk_to(g, p, PX(p->x) + (chance(g, 50) ? 60 : -60), PX(p->y), true, G_IDLE);
            } else if (g->linked) {
                walk_to(g, p, 2 * LP_SCREEN_W - PX(p->x), PX(p->y), true, G_IDLE);
            } else {
                walk_to(g, p, PX(p->x), PET_MIN_Y + PET_MAX_Y - PX(p->y), true, G_IDLE);
            }
        }
        return;
    case LP_WORK_LOCK: /* off to bed, until the next key */
        g->calm_ticks = SLEEP_TICKS;
        end_game(g, false);
        stop_seek(g);
        return;
    case LP_WORK_DESKTOP: /* clear the desk! */
        everybody(g, wet ? LP_SPECIAL : LP_HIDE, wet ? 40 : 24, LP_NO_EMOTE);
        return;
    case LP_WORK_ESCAPE: /* caught: nobody moves */
        g->frozen = 9;
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (has(g, i) && !bedtime(&g->pet[i])) {
                emote(&g->pet[i], LP_BANG, 9);
            }
        }
        return;
    case LP_WORK_ZOOM_OUT:
        g->tiny_t = 70;
        return;
    case LP_WORK_LAUGH:
        everybody(g, LP_HAPPY, 20, LP_NOTE);
        return;
    case LP_WORK_HEARTS:
        everybody(g, LP_HAPPY, 24, LP_HEART);
        cheer(g, 2);
        return;
    case LP_WORK_FROWN:
        comfort(g);
        return;
    case LP_WORK_ASK:
    case LP_WORK_EXCLAIM:
    case LP_WORK_SMILE:
    case LP_WORK_COUNTING:
        p = idler(g);
        if (p == NULL) { /* all busy: at least the one typing along shows it */
            if (g->session > 0 && g->typist > 0) {
                emote(&g->pet[g->typist - 1], work == LP_WORK_ASK       ? LP_QUESTION
                                              : work == LP_WORK_EXCLAIM ? LP_BANG
                                                                        : LP_HEART, 16);
            }
            return;
        }
        if (work == LP_WORK_ASK) { /* hm, good question */
            emote(p, LP_QUESTION, 26);
            start(p, LP_IDLE, 26);
        } else if (work == LP_WORK_EXCLAIM) {
            emote(p, LP_BANG, 14);
            hop(g, p, 7, 12);
        } else if (work == LP_WORK_SMILE) {
            emote(p, LP_HEART, 16);
            start(p, LP_HAPPY, 16);
        } else { /* does the sums */
            lend(p, LP_GLASSES, 130);
            start(p, LP_SIT, 60);
            p->look = LP_LOOK_DOWN;
        }
        return;
    default:
        break;
    }

    p = reactor(g);
    if (p == NULL) {
        return;
    }
    int x, y;
    switch (work) {
    case LP_WORK_FIND: /* looks everywhere */
        emote(p, LP_QUESTION, 30);
        random_spot(g, p, &x, &y);
        walk_to(g, p, x, y, false, G_SEARCH);
        p->zoom_left = 1;
        p->carry = LP_LENS;
        break;
    case LP_WORK_NEW: /* what might that be? */
        if (wet) {
            start(p, LP_BLOW, 30);
            break;
        }
        lp_world_mark(g, LP_EGG, edge_x(g, PX(p->x)), iclamp(PX(p->y), 44, 116), 45);
        p->x = Q(beside_x(g->back.mark_x));
        emote(p, LP_BANG, 14);
        start(p, LP_SIT, 90);
        break;
    case LP_WORK_CLOSE:
        start(p, wet ? LP_SPECIAL : LP_HIDE, 34);
        break;
    case LP_WORK_PRINT: /* a portrait, please */
        if (wet) {
            start(p, LP_PHOTO, 30);
            break;
        }
        x = edge_x(g, PX(p->x));
        y = iclamp(PX(p->y), 44, 116);
        lp_world_mark(g, LP_PRINTER, x, y, 75);
        go_beside(g, p, x, y, true, G_POSE);
        break;
    case LP_WORK_ZOOM_IN: /* nose to the glass */
        if (wet) {
            start(p, LP_PHOTO, 30);
            break;
        }
        tidy(g, p);
        g->close = (uint8_t)(slot_of(g, p) + 1);
        g->close_t = 42;
        start(p, LP_SIT, 44);
        break;
    case LP_WORK_SAVE: /* into the treasure chest */
        x = edge_x(g, PX(p->x));
        y = iclamp(PX(p->y), 40, 116);
        lp_world_mark(g, LP_CHEST_OPEN, x, y, 120);
        p->carry = LP_COIN;
        go_beside(g, p, x, y, true, G_SAVE);
        p->carry = LP_COIN;
        break;
    case LP_WORK_UNDO:
        random_spot(g, p, &x, &y);
        walk_to(g, p, x, y, false, G_IDLE);
        break;
    case LP_WORK_COPY:
    case LP_WORK_PASTE: /* seeing double */
        g->twin = (uint8_t)(slot_of(g, p) + 1);
        g->twin_t = 60;
        tidy(g, p);
        if (work == LP_WORK_COPY) {
            start(p, LP_WAVE, 24);
        } else {
            hop(g, p, 8, 14);
        }
        break;
    case LP_WORK_CUT: /* gone - and somewhere else */
        random_spot(g, p, &x, &y);
        if (lp_aquarium(g) && g->linked) { /* on the other screen, in front of the camera */
            x = PX(p->x) < LP_SCREEN_W ? LP_SCREEN_W + 16 : 16;
            g->frame = x > LP_SCREEN_W;
        } else if (lp_aquarium(g)) {
            x = PX(p->x);
        }
        p->x = Q(x);
        p->y = Q(y);
        emote(p, LP_BANG, 12);
        start(p, LP_IDLE, 14);
        break;
    case LP_WORK_LOUDER:
        emote(p, LP_NOTE, 16);
        start(p, LP_DANCE, 18);
        break;
    case LP_WORK_QUIETER:
        emote(p, LP_NOTE, 8);
        start(p, LP_LOAF, 24);
        break;
    case LP_WORK_MUTE: /* shh! */
        emote(p, LP_MUTE, 28);
        start(p, LP_COVER, 24);
        break;
    case LP_WORK_CAPS:
        emote(p, LP_BANG, 20);
        start(p, LP_SHOUT, 24);
        break;
    default:
        break;
    }
}

static int find(const struct lp_game *g, uint8_t species);
static void add_pet(struct lp_game *g, uint8_t species);
static bool start_trip(struct lp_game *g, int to);

/* Nature at its wildest. Returns false if it does not fit the place. */
static bool nature(struct lp_game *g, uint8_t what) {
    bool free_sky = outdoors(g) && !g->trip && !lp_blazing(g);
    switch (what) {
    case LP_LIGHTNING:
        if (!free_sky) {
            return false;
        }
        lp_world_weather(g, LP_STORM);
        g->strike_t = 25;
        return true;
    case LP_EARTHQUAKE:
        g->quake_t = 24;
        if (!g->trip) {
            everybody(g, LP_SHAKE, 24, LP_BANG);
        }
        return true;
    case LP_METEORS:
    case LP_AURORA:
        if (!free_sky) {
            return false;
        }
        if (!lp_is_night(g->back.hour)) {
            g->back.hour = 44;
        }
        lp_world_weather(g, LP_CLEAR);
        if (what == LP_METEORS) {
            g->meteors = 7;
        } else if (g->back.place != LP_BEACH) { /* the northern lights need snow */
            g->ground = LP_WHITE_3;
            g->ground_t = 1800;
        }
        everybody(g, LP_GAPE, 60, LP_NO_EMOTE);
        return true;
    default:
        if (!free_sky || g->back.visitor != LP_NOBODY) {
            return false;
        }
        lp_world_weather(g, LP_WIND);
        guest(g, LP_TWISTER);
        return true;
    }
}

static void nature_step(struct lp_game *g) {
    if (g->strike_t > 0 && --g->strike_t == 0 && !strike(g) && g->back.weather == LP_STORM) {
        g->strike_t = 100; /* they are on their way or at home: later, perhaps */
    }
    if (g->meteors > 0 && g->back.visitor == LP_NOBODY && g->clock % 12 == 0) {
        g->meteors--;
        if (outdoors(g)) {
            guest(g, LP_SHOOTING_STAR);
        }
    }
    if (g->nature_t > 0) {
        g->nature_t--;
    } else if (!g->nap && g->calm_ticks < SLEEP_TICKS && g->game == S_NONE && !g->seek) {
        bool night = lp_is_night(g->back.hour);
        uint8_t what = (uint8_t)(night ? (chance(g, 50) ? LP_METEORS : LP_AURORA)
                                       : chance(g, 40) ? LP_LIGHTNING
                                       : chance(g, 65) ? LP_WHIRL
                                                       : LP_EARTHQUAKE);
        g->nature_t = nature(g, what) ? (uint16_t)between(g, 18000, 32000) : 600;
    }
}

/* A word from the list in lily58_pet_keys.c. */
static void hear(struct lp_game *g, const struct lp_word *word) {
    bool wet = lp_aquarium(g);
    switch (word->said) {
    case LP_SAID_NAME: { /* somebody called? */
        int slot = find(g, word->arg);
        if (slot < 0) {
            if (!g->hold && !wet && word->arg != LP_BETTA && pet_count(g) < LP_MAX_PETS) {
                add_pet(g, word->arg); /* drops in because you talked about it */
                g->swap_t = (uint16_t)between(g, 6000, 12000);
            }
            return;
        }
        struct lp_pet *p = &g->pet[slot];
        emote(p, LP_HEART, 24);
        if (!bedtime(p) && !is_typist(g, p) && interruptible(p)) {
            release(g, p);
            hop(g, p, 8, 14);
        }
        cheer(g, 1);
        return;
    }
    case LP_SAID_HELLO:
        everybody(g, LP_WAVE, 24, LP_NO_EMOTE);
        return;
    case LP_SAID_LOVE:
        react(g, LP_WORK_HEARTS);
        return;
    case LP_SAID_LAUGH:
        react(g, LP_WORK_LAUGH);
        return;
    case LP_SAID_BRAVO:
        everybody(g, LP_HAPPY, 20, LP_STAR);
        return;
    case LP_SAID_SAD:
        comfort(g);
        return;
    case LP_SAID_TIRED:
        everybody(g, LP_STRETCH, 26, LP_NO_EMOTE);
        return;
    case LP_SAID_FOOD:
        for (int i = 0; i < LP_MAX_PETS; i++) {
            struct lp_pet *p = &g->pet[i];
            if (has(g, i) && !bedtime(p) && interruptible(p)) {
                release(g, p);
                start(p, LP_EAT, EAT_TICKS);
            }
        }
        return;
    case LP_SAID_COFFEE: { /* one cup, and off it goes */
        struct lp_pet *p = reactor(g);
        if (p != NULL) {
            start(p, LP_SIT, 40);
            p->carry = LP_CUP;
        }
        return;
    }
    case LP_SAID_PARTY:
        everybody(g, LP_DANCE, PARTY_TICKS, LP_NOTE);
        return;
    case LP_SAID_BIRTHDAY:
        dress_all(g, LP_PARTY_HAT, 900);
        everybody(g, LP_DANCE, PARTY_TICKS, LP_NOTE);
        return;
    case LP_SAID_MUSIC:
        react(g, LP_WORK_MUSIC);
        return;
    case LP_SAID_WEATHER:
        if (!wet && !(word->arg == LP_SNOW && g->back.place == LP_BEACH) &&
            word->arg != g->back.weather) {
            lp_world_weather(g, word->arg);
        }
        return;
    case LP_SAID_NIGHT:
        if (!lp_is_night(g->back.hour)) {
            g->back.hour = 42;
        }
        return;
    case LP_SAID_PLACE:
        if (g->game == S_NONE && !g->seek && g->back.visitor == LP_NOBODY) {
            (void)start_trip(g, word->arg);
        }
        return;
    case LP_SAID_VISITOR:
        guest(g, word->arg);
        return;
    case LP_SAID_BALL: {
        struct lp_pet *p = idler(g);
        if (p != NULL && !start_game(g, p, S_PASS)) {
            do_deed(g, p, D_BALL);
        }
        return;
    }
    case LP_SAID_BUG: /* catch it! */
        if (g->prop == LP_NO_PROP) {
            spawn_critter(g);
        }
        for (int i = 0; i < LP_MAX_PETS && g->prop == LP_CRITTER; i++) {
            struct lp_pet *p = &g->pet[i];
            if (has(g, i) && !p->in_game && !bedtime(p) && !is_typist(g, p) && interruptible(p)) {
                release(g, p);
                emote(p, LP_BANG, 12);
                chase(g, p, G_CRITTER);
            }
        }
        return;
    case LP_SAID_MAGIC:
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (has(g, i)) {
                lend(&g->pet[i], (uint8_t)between(g, LP_BOW, LP_CROWN), 900);
            }
        }
        everybody(g, LP_PHOTO, 24, LP_STAR);
        return;
    case LP_SAID_MEETING: /* everybody looks very important */
        dress_all(g, LP_GLASSES, 220);
        everybody(g, LP_SIT, 90, LP_NO_EMOTE);
        return;
    case LP_SAID_FIRE:
    case LP_SAID_GIFT: {
        bool camp = word->said == LP_SAID_FIRE;
        struct lp_pet *p = idler(g);
        if (p != NULL && !(camp && (!g->linked || !outdoors(g)))) {
            (void)start_game(g, p, camp ? S_CAMP : S_GIFT);
        }
        return;
    }
    case LP_SAID_NATURE:
        (void)nature(g, word->arg);
        return;
    default:
        return;
    }
}

/* Words, arrow keys and rhythm. */
static void listen(struct lp_game *g, const struct lp_input *in) {
    for (int i = 0; i < LP_SAID_COUNT; i++) {
        g->word_cool[i] -= g->word_cool[i] > 0;
    }
    g->marked_t -= g->marked_t > 0;
    g->close_t -= g->close_t > 0;
    g->tiny_t -= g->tiny_t > 0;
    g->quake_t -= g->quake_t > 0;
    g->forward -= g->forward > 0;
    g->frozen -= g->frozen > 0;
    g->arrow_t -= g->arrow_t > 0;
    g->clap_cool -= g->clap_cool > 0;
    if (g->nap || g->trip || lp_blazing(g)) {
        return;
    }

    if (in->word > 0 && in->word <= lp_word_count) {
        const struct lp_word *word = &lp_words[in->word - 1];
        if (g->word_cool[word->said] == 0) { /* once is funny, always is not */
            g->word_cool[word->said] = word->said == LP_SAID_NAME ? 150 : 600;
            hear(g, word);
        }
    }

    if (in->arrow) {
        g->arrow_n = in->arrow == g->arrow && g->arrow_t > 0 ? (uint8_t)(g->arrow_n + 1) : 1;
        g->arrow = in->arrow;
        g->arrow_t = 14;
        struct lp_pet *p = g->arrow_n >= 5 ? idler(g) : NULL;
        if (p != NULL) { /* all right, that way */
            int dx = in->arrow == LP_LOOK_LEFT ? -1 : in->arrow == LP_LOOK_RIGHT ? 1 : 0;
            int dy = in->arrow == LP_LOOK_UP ? -1 : in->arrow == LP_LOOK_DOWN ? 1 : 0;
            g->arrow_n = 0;
            walk_to(g, p, PX(p->x) + dx * 32, PX(p->y) + dy * 34, true, G_IDLE);
        }
    }

    if (in->beat) { /* hopping in time */
        struct lp_pet *p = g->session > 0 && g->typist > 0 ? &g->pet[g->typist - 1] : idler(g);
        g->beat_t = 20;
        if (p != NULL && has(g, slot_of(g, p)) && !p->in_game && ++g->beats < 16 &&
            p->action != LP_JUMP && interruptible_or_tapping(p)) {
            hop(g, p, 4, (uint8_t)(8 + g->beats));
        } else if (p != NULL && g->beats >= 16 && p->action != LP_JUMP) { /* dizzy */
            g->beats = 0;
            emote(p, LP_STAR, 20);
            start(p, LP_SHAKE, 18);
        }
    } else if (g->beat_t > 0 && --g->beat_t == 0) {
        g->beats = 0;
    }

    if (in->keys_left + in->keys_right >= 5) { /* fists on the keyboard: an earthquake */
        g->quake_t = 10;
        everybody(g, LP_SHAKE, 14, LP_BANG);
    }

    g->burst = (uint16_t)imin(60000, g->burst + in->typed);
    if (g->quiet_ticks == 40) {
        if (g->burst >= LONG_BURST && g->clap_cool == 0) { /* bravo! */
            g->clap_cool = 1800;
            everybody(g, LP_WAVE, 26, LP_STAR);
        }
        g->burst = 0;
    }
    if (g->party_due && g->quiet_ticks > 8) { /* another thousand */
        g->party_due = false;
        everybody(g, LP_PHOTO, 26, LP_STAR);
    }
}

static void work_step(struct lp_game *g, const struct lp_input *in) {
    /* ticks before the same thing is noticed again */
    static const uint8_t pause[LP_WORK_COUNT] = {
        [LP_WORK_SAVE] = 60,    [LP_WORK_COPY] = 70,  [LP_WORK_CUT] = 40,
        [LP_WORK_PASTE] = 40,   [LP_WORK_PHOTO] = 60, [LP_WORK_LOUDER] = 3,
        [LP_WORK_QUIETER] = 30, [LP_WORK_MUTE] = 30,  [LP_WORK_MUSIC] = 60,
        [LP_WORK_CAPS] = 30,    [LP_WORK_REDO] = 20,  [LP_WORK_FIND] = 120,
        [LP_WORK_ALL] = 40,     [LP_WORK_NEW] = 120,  [LP_WORK_CLOSE] = 60,
        [LP_WORK_PRINT] = 120,  [LP_WORK_SEND] = 50,  [LP_WORK_SWITCH] = 40,
        [LP_WORK_LOCK] = 20,    [LP_WORK_DESKTOP] = 40, [LP_WORK_ZOOM_IN] = 60,
        [LP_WORK_ZOOM_OUT] = 60, [LP_WORK_ESCAPE] = 100, [LP_WORK_COUNTING] = 200,
        [LP_WORK_ASK] = 50,     [LP_WORK_EXCLAIM] = 50, [LP_WORK_SMILE] = 40,
        [LP_WORK_FROWN] = 200,  [LP_WORK_LAUGH] = 80, [LP_WORK_HEARTS] = 80,
    };
    for (int i = 0; i < LP_WORK_COUNT; i++) {
        if (g->work_cool[i] > 0) {
            g->work_cool[i]--;
        } else if (((in->work >> i) & 1) && !g->nap) {
            g->work_cool[i] = pause[i];
            react(g, i);
        }
    }
    g->rewind -= g->rewind > 0;
    g->twin_t -= g->twin_t > 0;
    g->flash_t -= g->flash_t > 0;
    g->loud -= g->loud > 0;
    g->race_cool -= g->race_cool > 0;

    if (g->nap || g->calm_ticks >= SLEEP_TICKS) {
        g->work_run = 0;
        return;
    }
    /* you are on fire: they drop everything and race along */
    if (g->speed > FAST_TYPING && g->race_cool == 0 && !g->seek && !g->trip) {
        struct lp_pet *first = NULL;
        int runners = 0;
        for (int i = 0; i < LP_MAX_PETS; i++) {
            struct lp_pet *p = &g->pet[i];
            if (has(g, i) && !is_typist(g, p) && !bedtime(p) && interruptible(p)) {
                first = p;
                runners++;
            }
        }
        if (runners > 0) {
            g->race_cool = 1800;
            everybody(g, LP_IDLE, 10, LP_NO_EMOTE);
            if (runners < 2 || !g->linked || !start_game(g, first, S_RACE)) {
                do_deed(g, first, D_ZOOM);
            }
        }
    }
    /* no break for ages: they show you how to stretch */
    if (g->calm_ticks >= BREAK_TICKS) {
        g->work_run = 0;
    } else if (g->typed_before && ++g->work_run >= STRETCH_AFTER && !typing_now(g) &&
               !g->trip) {
        g->work_run = STRETCH_AFTER - STRETCH_AGAIN;
        everybody(g, LP_STRETCH, 40, LP_NO_EMOTE);
    }
    if (g->calm_ticks == KNOCK_TICKS && !lp_aquarium(g)) { /* still there? */
        struct lp_pet *p = reactor(g);
        if (p != NULL) {
            walk_to(g, p, screen_x(g, rndn(g, 2), 16), PET_MAX_Y, false, G_FRONT);
        }
    }
}

/* =========================================================================
 *  Visitors, presents, and who stays for how long
 * ========================================================================= */

static struct lp_pet *nearest_free(struct lp_game *g, int x) {
    struct lp_pet *best = NULL;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        if (free_to_play(g, p) &&
            (best == NULL || iabs(PX(p->x) - x) < iabs(PX(best->x) - x))) {
            best = p;
        }
    }
    return best;
}

static void company_step(struct lp_game *g) {
    uint8_t who = g->back.visitor;
    int t = g->visit_t;
    if (who == LP_NOBODY) {
        return;
    }
    if (who == LP_UFO) {
        int x = (g->back.aim & 1) ? LP_SCREEN_W + 16 : 16;
        if (t == 22) {
            struct lp_pet *p = nearest_free(g, x);
            if (p != NULL) {
                g->lifted = (uint8_t)(slot_of(g, p) + 1);
                walk_to(g, p, x, 78, true, G_UFO);
            }
        } else if (t >= 60 && t < 100 && g->lifted && has(g, g->lifted - 1)) {
            struct lp_pet *p = &g->pet[g->lifted - 1];
            if (p->goal == G_UFO && p->action == LP_IDLE) {
                emote(p, LP_BANG, 16);
                start(p, LP_JUMP, 400);
            }
        }
        return;
    }
    if (who == LP_TWISTER) {
        int x, y;
        visitor_at(g, &x, &y);
        struct lp_pet *p = g->twirl < 2 && !g->lifted ? nearest_free(g, x) : NULL;
        if (t < 3) {
            g->twirl = 0;
        } else if (p != NULL && iabs(PX(p->x) - x) < 9 && iabs(PX(p->y) - y) < 34) {
            g->lifted = (uint8_t)(slot_of(g, p) + 1);
            g->twirl++;
            release(g, p);
            emote(p, LP_BANG, 14);
            start(p, LP_JUMP, 400);
            p->goal = G_TWIRL;
        }
        return;
    }
    bool first = true;
    if (t == (who == LP_SHOOTING_STAR ? 3 : who == LP_SNAIL ? 900 : 60)) {
        for (int i = 0; i < LP_MAX_PETS; i++) { /* one goes to say hello, the rest looks */
            struct lp_pet *p = &g->pet[i];
            if (!free_to_play(g, p)) {
                continue;
            }
            if (who == LP_SHOOTING_STAR) { /* make a wish */
                emote(p, LP_HEART, 30);
            } else {
                emote(p, LP_BANG, 10);
            }
            if (first || who == LP_GHOST || who < LP_HEDGEHOG || who == LP_SHOOTING_STAR ||
                who == LP_BALLOON || who == LP_BIRDS) {
                (void)visit(g, p);
            }
            first = false;
        }
    }
}

static void wardrobe_step(struct lp_game *g) {
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        p->loan_t -= p->loan_t > 0;
        if (p->species == LP_TAMA && p->extra > 0 && (p->extra_t == 0 || --p->extra_t == 0)) {
            p->extra = 0; /* itself again */
        }
    }
    if (g->gift == LP_BARE || g->clock % 20 != 0 || g->trip || lp_aquarium(g)) {
        if (g->gift != LP_BARE && lp_aquarium(g)) { /* no wrapping paper under water */
            for (int i = 0; i < LP_MAX_PETS; i++) {
                if (has(g, i)) {
                    g->pet[i].wear = g->gift;
                }
            }
            g->gift = LP_BARE;
        }
        return;
    }
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(g, i) && g->pet[i].goal == G_UNWRAP) {
            return; /* on its way */
        }
    }
    if (g->back.mark != LP_GIFT) {
        if (g->back.mark < LP_PUDDLE) {
            int x, y;
            ground_spot(g, &x, &y);
            lp_world_mark(g, LP_GIFT, x, y, 6000);
        }
        return;
    }
    struct lp_pet *p = nearest_free(g, g->back.mark_x);
    if (p != NULL && !typing_now(g)) {
        emote(p, LP_BANG, 10);
        go_beside(g, p, g->back.mark_x, g->back.mark_y, true, G_UNWRAP);
    }
}

/* =========================================================================
 *  Outings: now and then the whole group sets off to another place. They march
 *  in a column and the camera goes with them; somebody usually notices late and
 *  has to run.
 * ========================================================================= */

enum { TRIP_NONE, TRIP_GATHER, TRIP_MARCH };

#define LATE_TICKS 70 /* the last one notices when it is nearly out of sight, or by now */

/* The column: the leader on the screen in front, the others behind it. */
static void column_spot(const struct lp_game *g, int place, int *x, int *y) {
    static const uint8_t rows[LP_MAX_PETS] = {84, 72, 106}, alone[LP_MAX_PETS] = {62, 90, 118};
    if (g->linked) {
        bool front = place == 0;
        *x = front == (g->trip_dir > 0) ? LP_SCREEN_W + 14 : 18;
        *y = rows[place];
    } else {
        *x = g->side * LP_SCREEN_W + 16;
        *y = alone[place];
    }
}

static void stop_trip(struct lp_game *g) {
    if (g->trip == TRIP_NONE) {
        return;
    }
    g->trip = TRIP_NONE;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        if (has(g, i) && p->in_game) {
            p->in_game = false;
            p->goal = G_IDLE;
            p->z = 0;
            start(p, LP_IDLE, (uint16_t)between(g, 4, 16));
        }
    }
    lp_world_place(g, g->trip_to);
}

/* Where to? The neighbours first, and what was not seen for long. */
static int next_place(struct lp_game *g) {
    uint8_t weight[LP_PLACE_COUNT];
    int here = lp_place_origin(g->back.place);
    for (int i = 0; i < LP_PLACE_COUNT; i++) {
        int far = iabs(lp_place_origin((uint8_t)i) - here) / PLACE_STEP;
        weight[i] = far == 0 ? 0 : far == 1 ? 3 : 1;
    }
    return lp_pick_fresh(g, weight, g->been, LP_PLACE_COUNT, 36000);
}

/* How far a pet is from falling out of the window at the back. */
static int edge_lead(const struct lp_game *g, const struct lp_pet *p) {
    int left = g->linked ? 0 : g->side * LP_SCREEN_W;
    int right = left + (g->linked ? 2 * LP_SCREEN_W : LP_SCREEN_W) - 1;
    return g->trip_dir > 0 ? PX(p->x) - left : right - PX(p->x);
}

static bool start_trip(struct lp_game *g, int to) {
    bool late = g->nap || g->calm_ticks >= SLEEP_TICKS - 600; /* then only home */
    if (g->trip || lp_aquarium(g) || lp_blazing(g) || (late && to != LP_ROOM) || to < 0 ||
        to >= LP_PLACE_COUNT || to == g->back.place) {
        return false;
    }
    end_game(g, false);
    stop_seek(g);
    if (g->prop != LP_CRITTER) { /* a butterfly may come along */
        drop_prop(g);
    }
    g->lifted = 0;
    g->trip = TRIP_GATHER;
    g->trip_to = (uint8_t)to;
    g->trip_t = 0;
    g->trip_dir = lp_place_origin((uint8_t)to) > g->cam ? 1 : -1;
    g->cam_acc = 0;
    g->marchers = 0;
    int first = rndn(g, LP_MAX_PETS);
    for (int k = 0; k < LP_MAX_PETS; k++) {
        int i = (first + k) % LP_MAX_PETS;
        if (!has(g, i)) {
            continue;
        }
        struct lp_pet *p = &g->pet[i];
        int place = g->marchers++, x, y;
        g->column[place] = (uint8_t)i;
        wake(p);
        release(g, p);
        tidy(g, p);
        p->in_game = true;
        column_spot(g, place, &x, &y);
        if (p->action == LP_SPECIAL) { /* hop out of the toy first */
            p->y = (int16_t)imin(p->y + Q(28), Q(PET_MAX_Y - 5));
        }
        walk_to(g, p, x, y, false, G_TRIP);
        emote(p, place == 0 ? LP_BANG : LP_NOTE, 14);
    }
    /* a slow-coach, unless there is nobody to run after: the one at the back */
    g->late = g->marchers > 1 && chance(g, 65) ? g->marchers : 0;
    if (g->late) {
        int last = g->late - 1;
        for (int k = 1; k < last; k++) {
            if (edge_lead(g, &g->pet[g->column[k]]) < edge_lead(g, &g->pet[g->column[last]])) {
                uint8_t swap = g->column[k];
                g->column[k] = g->column[last];
                g->column[last] = swap;
            }
        }
        struct lp_pet *p = &g->pet[g->column[last]];
        p->emote_t = 0;
        start(p, chance(g, 50) ? LP_GROOM : LP_IDLE, 400);
    }
    return true;
}

/* One pet of the column: keep up with the camera, or catch up. */
static void march(struct lp_game *g, struct lp_pet *p, int place, int pace) {
    int x, y;
    column_spot(g, place, &x, &y);
    int dx = Q(x) - p->x, dy = Q(y) - p->y;
    bool behind = iabs(dx) > Q(6);
    uint8_t gait = !behind ? LP_WALK : p->species == LP_PENGUIN ? LP_SLIDE : LP_RUN;
    if (p->action != gait) {
        start(p, gait, 400);
    }
    int most = pace + (behind ? 34 : 12);
    p->x = (int16_t)(p->x + iclamp(dx, -most, most));
    p->y = (int16_t)(p->y + iclamp(dy, -14, 14));
    if (g->trip == TRIP_MARCH || iabs(dx) > Q(2)) {
        p->facing = g->trip == TRIP_MARCH ? (g->trip_dir > 0 ? LP_RIGHT : LP_LEFT)
                                          : (dx > 0 ? LP_RIGHT : LP_LEFT);
    }
    if (p->species == LP_FROG || p->species == LP_BUNNY) { /* these hop along */
        p->z = arc(p->t % 7, 6, behind ? 9 : 6);
    }
    if (p->emote_t == 0 && rndn(g, 90) == 0) { /* in high spirits */
        emote(p, chance(g, 70) ? LP_NOTE : LP_HEART, 14);
    }
}

static void trip_step(struct lp_game *g) {
    if (g->trip == TRIP_NONE) {
        bool sleepy = g->nap || g->calm_ticks >= SLEEP_TICKS;
        if (sleepy && !at_home(g)) { /* everybody home, it is bedtime */
            (void)start_trip(g, LP_ROOM);
            return;
        }
        if (sleepy || g->place_t > 0 || lp_aquarium(g) || g->game != S_NONE || g->seek || g->session > 0 ||
            g->back.visitor != LP_NOBODY || g->prop == LP_LASER) {
            return;
        }
        for (int i = 0; i < LP_MAX_PETS; i++) { /* let them finish first */
            if (has(g, i) && !free_to_play(g, &g->pet[i])) {
                return;
            }
        }
        int to = g->trip_wish ? g->trip_wish - 1 : next_place(g);
        g->trip_wish = 0;
        if (!start_trip(g, to)) {
            g->place_t = 1800;
        }
        return;
    }

    g->trip_t++;
    int target = lp_place_origin(g->trip_to), left = iabs(target - g->cam), pace = 0;
    if (g->trip == TRIP_GATHER) {
        const struct lp_pet *lead = &g->pet[g->column[0]];
        int x, y;
        column_spot(g, 0, &x, &y);
        if ((g->trip_t > 10 && iabs(PX(lead->x) - x) < 4) || g->trip_t > 60) {
            g->trip = TRIP_MARCH;
            g->trip_t = 0;
        }
    } else { /* sets off gently and slows down before it arrives */
        pace = imin(imin(4 + g->trip_t, 27), 5 + left * 2);
        g->cam_acc = (int16_t)(g->cam_acc + pace);
        int by = imin(g->cam_acc / 16, left);
        g->cam_acc = (int16_t)(g->cam_acc % 16);
        scroll(g, by * g->trip_dir);
        left -= by;
        if (g->back.place != g->trip_to && left < PLACE_STEP / 2) {
            g->back.place = g->trip_to; /* that is where they are now */
            if (g->trip_to == LP_BEACH && g->back.weather == LP_SNOW) {
                lp_world_weather(g, LP_CLEAR);
            }
        }
    }

    for (int k = 0; k < g->marchers; k++) {
        struct lp_pet *p = &g->pet[g->column[k]];
        if (!has(g, g->column[k])) {
            continue;
        }
        if (k + 1 == g->late) {
            if (g->trip == TRIP_GATHER || (edge_lead(g, p) > -12 && g->trip_t < LATE_TICKS)) {
                continue; /* still busy with something else */
            }
            g->late = 0; /* hey, wait for me! */
            emote(p, LP_BANG, 18);
            p->goal = G_TRIP;
        }
        march(g, p, k, pace);
    }

    if (g->trip == TRIP_MARCH && left == 0) {
        bool all_here = true;
        for (int k = 0; k < g->marchers; k++) {
            int x, y;
            column_spot(g, k, &x, &y);
            all_here &= iabs(PX(g->pet[g->column[k]].x) - x) < 8;
        }
        if (!all_here && g->trip_t < 400) {
            return;
        }
        struct lp_pet *lead = &g->pet[g->column[0]];
        stop_trip(g);
        emote(lead, LP_HEART, 18);
        start(lead, LP_HAPPY, 18);
        have_fun(g, 4);
        if (g->later) { /* what you asked for on the way */
            uint8_t command = g->later - 1;
            g->later = 0;
            lp_game_command(g, command);
        }
    }
}

static int find(const struct lp_game *g, uint8_t species);
static void add_pet(struct lp_game *g, uint8_t species);

/* Animals come and go by themselves, unless you keep them together. */
static void guests_step(struct lp_game *g) {
    if (g->hold || g->nap || g->calm_ticks >= SLEEP_TICKS || lp_aquarium(g)) {
        return;
    }
    if (g->swap_t > 0) {
        g->swap_t--;
        return;
    }
    if (g->game != S_NONE || g->seek || g->trip || g->back.visitor != LP_NOBODY) {
        return;
    }
    int n = pet_count(g);
    if (n == LP_MAX_PETS || (n == 2 && chance(g, 30))) {
        struct lp_pet *oldest = NULL;
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (has(g, i) && (oldest == NULL || g->pet[i].age < oldest->age)) {
                oldest = &g->pet[i];
            }
        }
        g->swap_t = 200; /* somebody new comes soon */
        if (oldest != NULL && !is_typist(g, oldest) && interruptible(oldest)) {
            release(g, oldest);
            walk_to(g, oldest, screen_x(g, oldest->x >= Q(LP_SCREEN_W), 16), PET_MIN_Y + 2, false,
                    G_LEAVE);
        }
        return;
    }
    uint8_t weight[LP_SPECIES_COUNT];
    for (int i = 0; i < LP_SPECIES_COUNT; i++) { /* the betta only comes when called */
        weight[i] = i == LP_BETTA || find(g, (uint8_t)i) >= 0 ? 0 : 1;
    }
    int next = lp_pick_fresh(g, weight, g->met, LP_SPECIES_COUNT, 144000);
    if (next >= 0) {
        add_pet(g, (uint8_t)next);
    }
    g->swap_t = (uint16_t)between(g, 12000, 20000);
}

/* =========================================================================
 *  Hide and seek with you: behind which bush is it? Any key on the left or the
 *  right half is a guess.
 * ========================================================================= */

enum { SEEK_OFF, SEEK_RUN, SEEK_GUESS };

static bool start_seek(struct lp_game *g) {
    int n = pet_count(g);
    if (!g->linked || n == 0 || lp_aquarium(g)) {
        return false;
    }
    int k = rndn(g, n), i = 0;
    for (; i < LP_MAX_PETS; i++) {
        if (has(g, i) && k-- == 0) {
            break;
        }
    }
    struct lp_pet *p = &g->pet[i];
    release(g, p);
    p->in_game = true;
    g->seek = SEEK_RUN;
    g->seek_slot = (uint8_t)i;
    g->seek_t = 0;
    emote(p, LP_BANG, 8);
    walk_to(g, p, screen_x(g, rndn(g, 2), 16), 88, true, G_HIDE);
    return true;
}

static void seek_you_step(struct lp_game *g, const struct lp_input *in) {
    if (!g->seek) {
        return;
    }
    struct lp_pet *p = &g->pet[g->seek_slot];
    g->seek_t++;
    if (g->seek == SEEK_RUN) {
        if (p->action == LP_HIDE) {
            g->seek = SEEK_GUESS;
            g->seek_t = 0;
            lp_world_mark(g, LP_BUSH, 2 * LP_SCREEN_W - PX(p->x), PX(p->y), 400);
        } else if (g->seek_t > 200) {
            stop_seek(g);
        }
        return;
    }
    if (p->action != LP_HIDE || g->back.mark != LP_BUSH) {
        stop_seek(g);
        return;
    }
    if (g->seek_t == 18 && chance(g, 50)) { /* while both bushes rustle it may change sides */
        p->x = (int16_t)(Q(2 * LP_SCREEN_W) - p->x);
        g->back.mark_x = (int16_t)(2 * LP_SCREEN_W - g->back.mark_x);
    }
    /* now and then the tips of its ears show */
    p->look = g->seek_t > 40 && g->seek_t % 50 < 6 ? LP_LOOK_UP : LP_AHEAD;

    bool right = PX(p->x) >= LP_SCREEN_W;
    bool guess_left = in->keys_left > 0, guess_right = in->keys_right > 0;
    if (g->seek_t > 26 && guess_left != guess_right) {
        bool found = guess_right == right;
        stop_seek(g);
        emote(p, found ? LP_HEART : LP_NOTE, 30);
        cheer(g, found ? 8 : 3);
        if (found) { /* caught! */
            hop(g, p, 9, 18);
        } else { /* giggles */
            start(p, LP_HAPPY, 24);
        }
    } else if (g->seek_t > 240) { /* too good a hiding place */
        stop_seek(g);
        emote(p, LP_STAR, 24);
        start(p, LP_WAVE, 24);
    }
}

static void status_step(struct lp_game *g, const struct lp_input *in) {
    bool low = in->battery > 0 && in->battery < 20 && !in->charging;

    if (g->clock > BOOT_TICKS) {
        if (in->charging != g->was_charging) {
            lp_game_event(g, in->charging ? LP_EV_USB_IN : LP_EV_USB_OUT);
        } else if (!in->usb_output && (in->host_connected != g->was_host ||
                                       in->profile != g->was_profile || g->was_usb)) {
            lp_game_event(g, in->host_connected ? LP_EV_BT_ON : LP_EV_BT_OFF);
            g->host_remind = 0;
        }
        if (low && (!g->was_low || ++g->battery_remind >= BATTERY_REMIND)) {
            g->battery_remind = 0;
            lp_game_event(g, LP_EV_BATTERY);
        }
        if (!in->host_connected && !in->usb_output && g->calm_ticks < SLEEP_TICKS &&
            ++g->host_remind >= HOST_REMIND) {
            g->host_remind = 0;
            lp_game_event(g, LP_EV_BT_OFF);
        }
    }
    g->was_charging = in->charging;
    g->was_host = in->host_connected;
    g->was_usb = in->usb_output;
    g->was_profile = in->profile;
    g->was_low = low;
}

static void set_linked(struct lp_game *g, bool linked) {
    int lo, hi;
    end_game(g, false);
    stop_seek(g);
    stop_trip(g);
    drop_prop(g);
    g->lifted = 0;
    g->linked = linked;
    if (lp_aquarium(g)) { /* both halves can look at different ends of the tank */
        int from, to;
        tank_range(g, &from, &to);
        scroll(g, iclamp(g->cam, from, to) - g->cam);
    }
    x_range(g, &lo, &hi);
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        if (!has(g, i)) {
            continue;
        }
        p->zoom_left = 0;
        p->x = (int16_t)iclamp(p->x, Q(lo), Q(hi));
        if (p->action == LP_SLEEP) { /* everyone into their own bed again */
            int x, y;
            sleep_spot(g, i, &x, &y);
            p->x = Q(x);
            p->y = Q(y);
        }
        if (!bedtime(p)) {
            start(p, LP_IDLE, (uint16_t)between(g, 5, 20));
        } else if (p->action != LP_SLEEP) {
            start(p, LP_YAWN, 10);
        }
    }
    if (g->clock > LINK_TICKS) {
        lp_game_event(g, linked ? LP_EV_SPLIT_BACK : LP_EV_SPLIT_LOST);
    }
}

static void needs_step(struct lp_game *g) {
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        if (!has(g, i)) {
            continue;
        }
        int drain = 0;
        switch (p->action) {
        case LP_RUN:
        case LP_SLIDE:
        case LP_DANCE:
        case LP_SPECIAL:
        case LP_DIG:
            drain = 3;
            break;
        case LP_WALK:
        case LP_JUMP:
            drain = 1;
            break;
        case LP_SLEEP:
            if (g->clock % 10 == 0 && p->vigor < 100) {
                p->vigor++;
            }
            break;
        case LP_LOAF:
        case LP_SIT:
            if (g->clock % 50 == 0 && p->vigor < 100) {
                p->vigor++;
            }
            break;
        default:
            break;
        }
        p->tired = (uint16_t)(p->tired + drain * trait(p)->tire);
        if (p->tired >= 700) {
            p->tired = 0;
            p->vigor -= p->vigor > 5;
        }
    }
    if (g->clock % 900 == 0 && g->mood > 60) { /* never below: nobody sulks here */
        g->mood--;
    }
}

/* =========================================================================
 *  The roster
 * ========================================================================= */

static int find(const struct lp_game *g, uint8_t species) {
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(g, i) && g->pet[i].species == species) {
            return i;
        }
    }
    return -1;
}

static void remove_pet(struct lp_game *g, int slot) {
    release(g, &g->pet[slot]);
    if (g->lifted == slot + 1) {
        g->lifted = 0;
    }
    if (g->twin == slot + 1) {
        g->twin_t = 0;
    }
    if (g->close == slot + 1) {
        g->close_t = 0;
    }
    if (g->perch == slot + 1) {
        g->perch = 0;
    }
    if (g->typist == slot + 1) {
        g->typist = 0;
    }
    g->present &= (uint8_t)~(1u << slot);
}

static void add_pet(struct lp_game *g, uint8_t species) {
    bool was_wet = lp_aquarium(g);
    /* the betta is never kept with others: it empties the meadow, and anyone
     * else arriving drains the water again */
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(g, i) && (species == LP_BETTA || g->pet[i].species == LP_BETTA)) {
            drop_prop(g);
            remove_pet(g, i);
        }
    }

    int slot = -1;
    for (int i = LP_MAX_PETS - 1; i >= 0; i--) {
        if (!has(g, i)) {
            slot = i;
        }
    }
    if (slot < 0) { /* full: the one who has been around longest goes home */
        slot = 0;
        for (int i = 1; i < LP_MAX_PETS; i++) {
            if (g->pet[i].age < g->pet[slot].age) {
                slot = i;
            }
        }
        remove_pet(g, slot);
    }

    struct lp_pet *p = &g->pet[slot];
    *p = (struct lp_pet){0};
    p->species = species;
    p->age = ++g->arrivals;
    p->vigor = (uint8_t)between(g, 65, 95);
    g->met[species] = g->clock + 1;
    dress_up(g, p);
    p->facing = lp_in_profile(species) ? LP_RIGHT : LP_DOWN;
    p->x = Q(screen_x(g, g->side, 16));
    p->y = Q(82);
    if (g->present) {
        int x, y;
        random_spot(g, p, &x, &y);
        p->x = Q(x);
        p->y = Q(y);
    }
    g->present |= (uint8_t)(1u << slot);
    if (lp_aquarium(g) != was_wet) {
        reset_camera(g);
    }
    emote(p, LP_HEART, 16);
    start(p, LP_HAPPY, 14);
}

static void publish(struct lp_game *g) {
    struct lp_world *w = &g->scene.world;

    w->present = g->present;
    w->paws = g->paws;
    w->prop = g->prop;
    w->prop_x = w->prop_y = w->prop_z = w->prop_frame = 0;
    if (PX(g->prop_x) < -32 || PX(g->prop_x) > 95) {
        w->prop = LP_NO_PROP; /* far out of sight */
    } else if (g->prop != LP_NO_PROP) {
        w->prop_x = (int8_t)PX(g->prop_x);
        w->prop_y = (uint8_t)iclamp(PX(g->prop_y), 0, 127);
        w->prop_z = (uint8_t)(iclamp(PX(g->prop_z), 0, 30) & ~1);
        if (g->prop == LP_BALL) {
            w->prop_frame = (uint8_t)((g->roll >> 6) & 3);
        }
    }
    w->status = g->status;
    w->nap = g->nap;
    w->twin = g->twin_t ? g->twin : 0;
    w->flash = g->flash_t > 0;
    w->hold = g->hold;
    w->marked = g->marked_t > 0;
    w->close = g->close_t > 0 && has(g, g->close - 1) ? g->close : 0;
    w->tiny = g->tiny_t > 0;
    w->quake = g->quake_t > 0;
    w->ground = g->ground;

    int vigor = 0;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        vigor += has(g, i) ? g->pet[i].vigor : 0;
    }
    g->back.energy = (uint8_t)(vigor / imax(1, pet_count(g)));
    g->back.mood = g->mood;
    g->scene.back = g->back;
    g->scene.back.mark_x = (int16_t)(g->back.mark != LP_NO_MARK ? g->back.mark_x + g->cam : 0);
    w->cam = g->cam;
    w->anchor = g->anchor;

    for (int i = 0; i < LP_MAX_PETS; i++) {
        const struct lp_pet *p = &g->pet[i];
        struct lp_pose *s = &g->scene.pet[i];
        if (!has(g, i)) {
            *s = (struct lp_pose){0};
            continue;
        }
        bool still = p->action == LP_IDLE || p->action == LP_SIT || p->action == LP_SLEEP ||
                     p->action == LP_TAP || p->action == LP_LOAF || p->action == LP_DOZE ||
                     p->action == LP_HIDE || p->action == LP_GAPE;
        s->species = p->species;
        s->action = p->action;
        s->facing = p->facing;
        /* resting poses animate from the screen's own clock: nothing to stream */
        s->t = still ? 0 : (uint8_t)(p->t & 63);
        s->x = (int8_t)iclamp(PX(p->x), -32, 95);
        s->y = (uint8_t)iclamp(PX(p->y), 0, 127);
        s->z = (uint8_t)iclamp(p->z, 0, 31);
        s->look = p->look;
        s->emote = p->emote_t ? p->emote : LP_NO_EMOTE;
        s->carry = p->carry;
        s->extra = p->extra;
        s->wear = p->loan_t ? p->loan : p->wear;
        if (g->rewind > 0 && walking(p)) { /* moonwalk */
            static const uint8_t back[] = {[LP_DOWN] = LP_UP, [LP_UP] = LP_DOWN,
                                           [LP_LEFT] = LP_RIGHT, [LP_RIGHT] = LP_LEFT};
            s->facing = back[p->facing & 3];
            s->t = (uint8_t)(63 - s->t);
        }
        bool sheltered = p->action == LP_SPECIAL || p->action == LP_HIDE || p->action == LP_TAP ||
                         p->action == LP_SLEEP || p->action == LP_DOZE || p->action == LP_RUN;
        sheltered |= lp_blazing(g); /* no time for umbrellas */
        if (raining(g) && !sheltered && !lp_loves_rain(p->species)) {
            s->wear = LP_UMBRELLA;
        } else if (outdoors(g) && g->back.weather == LP_SNOW && s->wear == LP_BARE) {
            s->wear = LP_BEANIE;
        }
    }
}

void lp_game_restore(struct lp_game *g, const uint8_t *species, int count) {
    end_game(g, false);
    stop_seek(g);
    stop_trip(g);
    drop_prop(g);
    g->present = 0;
    g->typist = 0;
    for (int i = 0; i < count; i++) {
        if (species[i] == LP_BETTA) { /* saved by an older version with friends */
            species = &species[i];
            count = 1;
            break;
        }
    }
    for (int i = 0; i < count && i < LP_MAX_PETS; i++) {
        if (species[i] < LP_SPECIES_COUNT && find(g, species[i]) < 0) {
            add_pet(g, species[i]);
        }
    }
    if (!g->present) {
        add_pet(g, LP_CAT);
    }
    reset_camera(g);
    publish(g);
}

int lp_game_roster(const struct lp_game *g, uint8_t species[LP_MAX_PETS]) {
    int n = 0;
    uint16_t after = 0;
    while (n < LP_MAX_PETS) { /* oldest first */
        int next = -1;
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (has(g, i) && g->pet[i].age > after &&
                (next < 0 || g->pet[i].age < g->pet[next].age)) {
                next = i;
            }
        }
        if (next < 0) {
            break;
        }
        after = g->pet[next].age;
        species[n++] = g->pet[next].species;
    }
    return n;
}

void lp_game_adopt(struct lp_game *g, const struct lp_scene *scene) {
    uint8_t species[LP_MAX_PETS];
    int n = 0;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if ((scene->world.present >> i) & 1) {
            species[n++] = scene->pet[i].species;
        }
    }
    lp_game_restore(g, species, n);
    lp_world_place(g, scene->back.place);
    lp_world_weather(g, scene->back.weather);
    g->back.hour = scene->back.hour;
    g->back.garden = scene->back.garden;
    g->ground = scene->world.ground;
    g->back.visitor = LP_NOBODY;
    if (lp_aquarium(g)) { /* where the fish was last seen */
        int lo, hi;
        tank_range(g, &lo, &hi);
        g->cam = (int16_t)iclamp(scene->world.cam, lo, hi);
    }
    g->hold = scene->world.hold != 0;
    publish(g);
}

/* ---------- memory: version, hold, keys typed, one nibble per friendship ---------- */

#define MEMORY_VERSION 1

void lp_game_remember(const struct lp_game *g, uint8_t memory[LP_MEMORY_SIZE]) {
    memory[0] = MEMORY_VERSION;
    memory[1] = g->hold;
    for (int i = 0; i < 4; i++) {
        memory[2 + i] = (uint8_t)(g->typed_total >> (8 * i));
    }
    for (int i = 0; i < (LP_PAIRS + 1) / 2; i++) {
        int next = 2 * i + 1 < LP_PAIRS ? g->bond[2 * i + 1] : 0;
        memory[6 + i] = (uint8_t)(g->bond[2 * i] | (next << 4));
    }
}

void lp_game_recall(struct lp_game *g, const uint8_t *memory, int size) {
    if (size != LP_MEMORY_SIZE || memory[0] != MEMORY_VERSION) {
        return;
    }
    g->hold = memory[1] != 0;
    uint32_t typed = 0;
    for (int i = 0; i < 4; i++) {
        typed |= (uint32_t)memory[2 + i] << (8 * i);
    }
    g->typed_total += typed; /* keep what was typed while the flash was read */
    for (int i = 0; i < LP_PAIRS; i++) {
        g->bond[i] = (memory[6 + i / 2] >> ((i & 1) * 4)) & 15;
    }
    g->unlocked = 0;
    while (g->unlocked < LP_CROWN && g->typed_total >= EARNED[g->unlocked]) {
        g->unlocked++;
    }
    g->gift = LP_BARE;
    g->back.garden = lp_garden_level(g->typed_total);
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(g, i)) {
            dress_up(g, &g->pet[i]);
        }
    }
    publish(g);
}

/* Who gets along with whom before they have spent any time together. */
static void first_impressions(struct lp_game *g) {
    static const uint8_t pairs[][3] = {
        {LP_CAT, LP_DOG, 2},      {LP_CAT, LP_PARROT, 2},    {LP_CAT, LP_HAM, 3},
        {LP_DOG, LP_BUNNY, 9},    {LP_FROG, LP_AXOLOTL, 11}, {LP_FROG, LP_PARROT, 4},
        {LP_HAM, LP_BUNNY, 10},   {LP_PENGUIN, LP_DOG, 9},   {LP_BANANA, LP_PARROT, 3},
        {LP_BANANA, LP_TAMA, 10}, {LP_CAT, LP_TAMA, 8},      {LP_PENGUIN, LP_AXOLOTL, 8},
    };
    for (int i = 0; i < LP_PAIRS; i++) {
        g->bond[i] = 6;
    }
    for (int i = 0; i < LP_SPECIES_COUNT; i++) {
        if (i != LP_CAPY) {
            *bond(g, LP_CAPY, (uint8_t)i) = 10; /* everybody likes the capybara */
        }
    }
    for (unsigned i = 0; i < sizeof(pairs) / sizeof(pairs[0]); i++) {
        *bond(g, pairs[i][0], pairs[i][1]) = pairs[i][2];
    }
}

void lp_game_init(struct lp_game *g, uint32_t seed, uint8_t side, bool linked) {
    *g = (struct lp_game){0};
    g->rng = seed ? seed : 0x1234ABCDu;
    g->side = side;
    g->linked = linked;
    g->mood = 72;
    g->surprise = (uint8_t)rndn(g, 6);
    first_impressions(g);
    lp_world_init(g);
    g->quiet_ticks = TYPE_PAUSE;
    g->last_typist = LP_MAX_PETS - 1;
    g->last_stroked = LP_MAX_PETS - 1;
    g->game_cool = 40;
    add_pet(g, LP_CAT);
    publish(g);
}

/* =========================================================================
 *  Commands from the keyboard
 * ========================================================================= */

static int species_of(uint8_t command) {
    if (command <= LP_CMD_TAMA) {
        return command;
    }
    if (command >= LP_CMD_DOG && command <= LP_CMD_AXOLOTL) {
        return command - 1;
    }
    if (command == LP_CMD_PARROT || command == LP_CMD_BETTA) {
        return LP_PARROT + (command - LP_CMD_PARROT);
    }
    return -1;
}

static void toggle_pet(struct lp_game *g, uint8_t species) {
    int slot = find(g, species);
    if (slot < 0) {
        if (species == LP_BETTA) {
            g->before_n = (uint8_t)lp_game_roster(g, g->before);
        }
        add_pet(g, species);
    } else if (g->status) {
        return; /* coming back from the status screen: just show it */
    } else if (species == LP_BETTA) { /* back to the friends from before */
        static const uint8_t cat = LP_CAT;
        lp_game_restore(g, g->before_n ? g->before : &cat, g->before_n ? g->before_n : 1);
    } else if (pet_count(g) > 1) {
        remove_pet(g, slot);
    } else { /* the last one stays, and says so */
        emote(&g->pet[slot], LP_HEART, 16);
        start(&g->pet[slot], LP_HAPPY, 14);
    }
}

static void laser_move(struct lp_game *g, int dx, int dy) {
    if ((dx == 0 && dy == 0) || g->trip) {
        return;
    }
    if (g->prop != LP_LASER) {
        end_game(g, false);
        drop_prop(g);
        g->prop = LP_LASER;
        g->prop_x = Q(g->side * LP_SCREEN_W + 16);
        g->prop_y = Q(64);
    }
    g->prop_life = LASER_TICKS;
    int lo = g->linked ? 3 : g->side * LP_SCREEN_W + 3; /* always in view */
    int hi = g->linked ? 2 * LP_SCREEN_W - 4 : g->side * LP_SCREEN_W + 28;
    g->prop_x = Q(iclamp(PX(g->prop_x) + dx, lo, hi));
    g->prop_y = Q(iclamp(PX(g->prop_y) + dy, 20, 122));
}

static void laser_chase(struct lp_game *g) {
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        if (has(g, i) && p->action != LP_POUNCE && !(walking(p) && p->goal == G_LASER)) {
            release(g, p);
            chase(g, p, G_LASER);
        }
    }
}

/* One key, always something else: a visitor, a game, other weather, a fancy
 * dress party, another place. */
static void surprise(struct lp_game *g) {
    bool wet = lp_aquarium(g);
    for (int tries = 0; tries < 6; tries++) {
        switch (g->surprise++ % 6) {
        case 0:
            if (g->back.visitor == LP_NOBODY && lp_world_invite(g)) {
                return;
            }
            break;
        case 1:
            for (int i = 0; i < LP_MAX_PETS; i++) {
                struct lp_pet *p = &g->pet[i];
                if (has(g, i) && !is_typist(g, p)) {
                    start(p, LP_IDLE, 10);
                    p->goal = G_IDLE;
                }
            }
            for (int i = 0; i < LP_MAX_PETS; i++) {
                if (has(g, i) && free_to_play(g, &g->pet[i]) &&
                    start_game(g, &g->pet[i], S_NONE)) {
                    return;
                }
            }
            break;
        case 2:
            if (!wet && g->back.place != LP_ROOM) {
                uint8_t next = (uint8_t)between(g, LP_RAIN, LP_RAINBOW);
                if (next == g->back.weather) {
                    next = next == LP_RAINBOW ? LP_RAIN : (uint8_t)(next + 1);
                }
                if (next == LP_SNOW && g->back.place == LP_BEACH) {
                    next = LP_STORM;
                }
                lp_world_weather(g, next);
                return;
            }
            break;
        case 3: /* even things nobody has earned yet */
            for (int i = 0; i < LP_MAX_PETS; i++) {
                struct lp_pet *p = &g->pet[i];
                if (has(g, i)) {
                    lend(p, (uint8_t)between(g, LP_BOW, LP_CROWN), 900);
                    emote(p, LP_STAR, 20);
                    if (interruptible(p)) {
                        start(p, LP_PHOTO, 24);
                    }
                }
            }
            return;
        case 4:
            if (!wet && nature(g, (uint8_t)rndn(g, LP_NATURE_COUNT))) {
                return;
            }
            break;
        default: /* an outing, or a long swim to the other end */
            if (wet) {
                for (int i = 0; i < LP_MAX_PETS; i++) {
                    struct lp_pet *p = &g->pet[i];
                    if (has(g, i)) {
                        int far = PX(p->x) + g->cam < TANK_W / 2 ? TANK_W - 30 : 30;
                        emote(p, LP_STAR, 14);
                        walk_to(g, p, far - g->cam, between(g, 50, 96), true, G_IDLE);
                    }
                }
                return;
            }
            if (start_trip(g, next_place(g))) {
                return;
            }
            break;
        }
    }
}

void lp_game_command(struct lp_game *g, uint8_t command) {
    if (command >= LP_CMD_COUNT) {
        return;
    }
    if (command == LP_CMD_STATUS) {
        g->status = !g->status;
        publish(g);
        return;
    }

    if (g->trip) { /* they will do it as soon as they are there */
        g->later = (uint8_t)(command + 1);
        g->status = false;
        emote(&g->pet[g->column[0]], LP_BANG, 10);
        publish(g);
        return;
    }

    int species = species_of(command);
    if (species >= 0) {
        toggle_pet(g, (uint8_t)species);
        g->status = false;
        publish(g);
        return;
    }

    g->status = false;
    g->calm_ticks = 0;
    if (command == LP_CMD_HOLD) { /* "stay with me" or "off you go" */
        g->hold = !g->hold;
        g->swap_t = (uint16_t)between(g, 3000, 6000);
        for (int i = 0; i < LP_MAX_PETS; i++) {
            struct lp_pet *p = &g->pet[i];
            if (has(g, i)) {
                emote(p, g->hold ? LP_HEART : LP_NOTE, 24);
                if (!p->in_game && interruptible(p)) {
                    start(p, g->hold ? LP_SIT : LP_WAVE, 24);
                }
            }
        }
        publish(g);
        return;
    }
    if (command == LP_CMD_SLEEP) {
        g->nap = !g->nap;
        end_game(g, false);
        stop_seek(g);
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (!has(g, i)) {
                continue;
            }
            if (g->nap) {
                drop_prop(g);
                if (at_home(g) || lp_aquarium(g)) { /* else they go home first */
                    go_to_bed(g, &g->pet[i]);
                }
            } else {
                wake(&g->pet[i]);
            }
        }
        publish(g);
        return;
    }
    g->nap = false;

    if (command == LP_CMD_STROKE) { /* one after the other */
        for (int k = 1; k <= LP_MAX_PETS; k++) {
            int i = (g->last_stroked + k) % LP_MAX_PETS;
            if (!has(g, i)) {
                continue;
            }
            struct lp_pet *p = &g->pet[i];
            g->last_stroked = (uint8_t)i;
            cheer(g, 3);
            if (p->action == LP_SLEEP) {
                emote(p, LP_HEART, 20); /* smiles without waking */
            } else {
                release(g, p);
                make_way_then(g, p, G_PAT, true);
            }
            break;
        }
        publish(g);
        return;
    }

    end_game(g, false);
    stop_seek(g);
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(g, i)) {
            g->pet[i].zoom_left = 0;
            g->pet[i].carry = LP_NO_CARRY;
            wake(&g->pet[i]);
        }
    }

    switch (command) {
    case LP_CMD_UP:
    case LP_CMD_DOWN:
    case LP_CMD_LEFT:
    case LP_CMD_RIGHT:
        /* a tap nudges the dot; holding the key is handled by input.steer */
        laser_move(g, command == LP_CMD_LEFT ? -5 : command == LP_CMD_RIGHT ? 5 : 0,
                   command == LP_CMD_UP ? -5 : command == LP_CMD_DOWN ? 5 : 0);
        laser_chase(g);
        break;
    case LP_CMD_SURPRISE:
        surprise(g);
        break;
    case LP_CMD_HIDE:
        if (!start_seek(g)) { /* no second screen to hide on: at least a peekaboo */
            for (int i = 0; i < LP_MAX_PETS; i++) {
                if (has(g, i)) {
                    start(&g->pet[i], lp_aquarium(g) ? LP_SPECIAL : LP_HIDE, 60);
                    break;
                }
            }
        }
        break;
    case LP_CMD_BALL: {
        if (pet_count(g) > 1) { /* everybody drops what they do and passes it around */
            struct lp_pet *first = NULL;
            end_game(g, false);
            drop_prop(g);
            for (int i = 0; i < LP_MAX_PETS; i++) {
                struct lp_pet *p = &g->pet[i];
                if (!has(g, i) || is_typist(g, p)) {
                    continue;
                }
                if (p->action == LP_SPECIAL) { /* hop out of the toy first */
                    p->y = (int16_t)imin(p->y + Q(28), Q(PET_MAX_Y - 5));
                }
                p->z = 0;
                p->goal = G_IDLE;
                emote(p, LP_BANG, 8);
                start(p, LP_IDLE, 5);
                first = p;
            }
            if (first && start_game(g, first, S_PASS)) {
                break;
            }
        }
        int x = screen_x(g, rndn(g, 2), 16), y = between(g, 48, 100);
        spawn_ball(g, x, y);
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (has(g, i)) {
                emote(&g->pet[i], LP_BANG, 8);
                chase(g, &g->pet[i], G_BALL);
            }
        }
        break;
    }
    case LP_CMD_PLAY: {
        drop_prop(g);
        bool playing = false;
        for (int i = 0; i < LP_MAX_PETS && !playing; i++) {
            struct lp_pet *p = &g->pet[i];
            if (has(g, i)) {
                p->goal = G_IDLE;
                start(p, LP_IDLE, 10);
            }
        }
        for (int i = 0; i < LP_MAX_PETS && !playing; i++) {
            if (has(g, i)) {
                playing = start_game(g, &g->pet[i], S_NONE);
            }
        }
        for (int i = 0; i < LP_MAX_PETS && !playing; i++) {
            struct lp_pet *p = &g->pet[i];
            if (has(g, i)) { /* alone: zoomies it is */
                int x, y;
                p->zoom_left = 3;
                random_spot(g, p, &x, &y);
                walk_to(g, p, x, y, true, G_IDLE);
                emote(p, LP_BANG, 8);
            }
        }
        break;
    }
    case LP_CMD_CALL: {
        int k = 0;
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (!has(g, i)) {
                continue;
            }
            int x = screen_x(g, k == 1, 16);
            int y = g->linked ? (k == 2 ? 78 : 114) : 114 - k * 32;
            if (g->pet[i].species == LP_CAT) { /* in its own time */
                g->pet[i].tx = Q(x);
                g->pet[i].ty = Q(y);
                start(&g->pet[i], LP_GROOM, (uint16_t)between(g, 20, 45));
                g->pet[i].goal = G_CALL;
            } else {
                walk_to(g, &g->pet[i], x, y, true, G_CALL);
            }
            k++;
        }
        drop_prop(g);
        break;
    }
    case LP_CMD_FEED:
    case LP_CMD_PARTY:
        for (int i = 0; i < LP_MAX_PETS; i++) {
            struct lp_pet *p = &g->pet[i];
            if (!has(g, i)) {
                continue;
            }
            make_way_then(g, p, command == LP_CMD_FEED ? G_FEED : G_PARTY, false);
        }
        break;
    default:
        break;
    }
    publish(g);
}

void lp_game_step(struct lp_game *g, const struct lp_input *in) {
    g->clock++;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (g->pet[i].emote_t > 0) {
            g->pet[i].emote_t--;
        }
    }
    if (in->linked != g->linked) {
        set_linked(g, in->linked);
    }
    status_step(g, in);
    laser_move(g, ((in->steer >> 3) & 1) * 4 - ((in->steer >> 2) & 1) * 4,
               ((in->steer >> 1) & 1) * 4 - (in->steer & 1) * 4);
    if ((in->dial_x || in->dial_y) && !g->trip) {
        if (g->prop != LP_LASER) {
            end_game(g, false);
            stop_seek(g);
        }
        g->calm_ticks = 0;
        laser_move(g, in->dial_x * 5, in->dial_y * 5);
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (has(g, i)) {
                wake(&g->pet[i]);
            }
        }
        laser_chase(g);
    }
    g->stroking = in->stroke;
    typing(g, in);
    work_step(g, in);
    listen(g, in);
    nature_step(g);
    lp_world_step(g);
    company_step(g);
    wardrobe_step(g);
    guests_step(g);
    seek_you_step(g, in);
    trip_step(g);
    prop_step(g);
    game_step(g);

    bool sleepy = g->nap || g->calm_ticks >= SLEEP_TICKS;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        if (!has(g, i)) {
            continue;
        }
        if (sleepy && !g->trip && (at_home(g) || lp_aquarium(g)) && (p->action == LP_IDLE || p->action == LP_SIT || p->action == LP_GROOM ||
                       p->action == LP_LOAF || p->action == LP_WALK) &&
            !bedtime(p)) {
            release(g, p);
            go_to_bed(g, p);
        }
        if (g->frozen > 0 && !bedtime(p)) { /* caught in the act */
            p->look = LP_AHEAD;
            continue;
        }
        action_step(g, p);
        watch(g, p);
    }
    if (g->clock % 11 == 0 && !sleepy) {
        make_room(g);
    }
    camera_step(g);
    needs_step(g);

    g->paws = (uint8_t)((in->keys_left ? 1 : 0) | (in->keys_right ? 2 : 0));
    publish(g);
}

/* =========================================================================
 *  Scene packets: marker bit, two bits kind, up to 61 bits of payload
 * ========================================================================= */

#define PET_FIELDS(F)                                                                              \
    F(species, 4, 0)                                                                               \
    F(action, 5, 0)                                                                                \
    F(facing, 2, 0)                                                                                \
    F(t, 6, 0)                                                                                     \
    F(x, 7, 0)                                                                                     \
    F(y, 7, 0)                                                                                     \
    F(z, 5, 0)                                                                                     \
    F(look, 3, 0)                                                                                  \
    F(emote, 4, 0)                                                                                 \
    F(wear, 4, 0)                                                                                  \
    F(carry, 3, 0)                                                                                 \
    F(extra, 4, 0)

#define WORLD_FIELDS(F)                                                                            \
    F(present, 3, 0)                                                                               \
    F(paws, 2, 0)                                                                                  \
    F(prop, 3, 0)                                                                                  \
    F(prop_x, 7, 0)                                                                                \
    F(prop_y, 7, 0)                                                                                \
    F(prop_z, 4, 1)                                                                                \
    F(prop_frame, 2, 0)                                                                            \
    F(status, 1, 0)                                                                                \
    F(nap, 1, 0)                                                                                   \
    F(twin, 2, 0)                                                                                  \
    F(flash, 1, 0)                                                                                 \
    F(hold, 1, 0)                                                                                  \
    F(marked, 1, 0)                                                                                \
    F(close, 2, 0)                                                                                 \
    F(tiny, 1, 0)                                                                                  \
    F(quake, 1, 0)                                                                                 \
    F(ground, 3, 0)                                                                                \
    F(cam, 9, 0)                                                                                   \
    F(anchor, 9, 0)

#define BACK_FIELDS(F)                                                                             \
    F(place, 2, 0)                                                                                 \
    F(weather, 3, 0)                                                                               \
    F(hour, 6, 0)                                                                                  \
    F(garden, 5, 0)                                                                                \
    F(visitor, 4, 0)                                                                               \
    F(visit_t, 8, 0)                                                                               \
    F(aim, 2, 0)                                                                                   \
    F(mark, 5, 0)                                                                                  \
    F(mark_x, 9, 0)                                                                                \
    F(mark_y, 7, 0)                                                                                \
    F(energy, 4, 3)                                                                                \
    F(mood, 4, 3)

/* a world packet shares its kind with the surroundings: one bit less */
#define COUNT(field, bits, shift) +(bits)
_Static_assert(0 PET_FIELDS(COUNT) <= 61, "a pet must fit into one packet");
_Static_assert(0 WORLD_FIELDS(COUNT) <= 60, "the world must fit into one packet");
_Static_assert(0 BACK_FIELDS(COUNT) <= 60, "the surroundings must fit into one packet");
_Static_assert(LP_ACTION_COUNT <= 32 && LP_EMOTE_COUNT <= 16 && LP_WEAR_COUNT <= 16 &&
                   LP_VISITOR_COUNT <= 16 && LP_SPECIES_COUNT <= 15 && LP_MARK_COUNT <= 32,
               "the packets have no room for more");

#define PUT(field, bits, shift)                                                                    \
    v |= (uint64_t)((from->field >> (shift)) & ((1u << (bits)) - 1u)) << at;                       \
    at += (bits);
#define GET(field, bits, shift)                                                                    \
    to->field = (uint16_t)(((v >> at) & ((1u << (bits)) - 1u)) << (shift));                        \
    at += (bits);

void lp_scene_pack(const struct lp_scene *scene, int kind, uint32_t *first, uint32_t *second) {
    uint64_t v = 0;
    unsigned at = 0;
    if (kind == LP_PACKET_WORLD) {
        const struct lp_world *from = &scene->world;
        WORLD_FIELDS(PUT)
    } else if (kind == LP_PACKET_BACK) {
        const struct lp_back *from = &scene->back;
        BACK_FIELDS(PUT)
        v |= (uint64_t)1 << 60;
        kind = LP_PACKET_WORLD;
    } else {
        const struct lp_pose *from = &scene->pet[kind];
        PET_FIELDS(PUT)
    }
    *first = LP_PACKET_MARK | ((uint32_t)kind << 29) | (uint32_t)(v & 0x1FFFFFFFu);
    *second = (uint32_t)(v >> 29);
}

_Static_assert(LAND_W <= 512 && TANK_W <= 512, "nine bits for the camera");

/* seven bits for -32..95 */
static int8_t window_x(int raw) { return (int8_t)((raw & 127) > 95 ? (raw & 127) - 128 : raw & 127); }

int lp_packet_kind(uint32_t first, uint32_t second) {
    if (!(first & LP_PACKET_MARK)) {
        return -1;
    }
    int kind = (int)((first >> 29) & 3u);
    return kind == LP_PACKET_WORLD && (second >> 31) ? LP_PACKET_BACK : kind;
}

int lp_scene_unpack(struct lp_scene *scene, uint32_t first, uint32_t second) {
    int kind = lp_packet_kind(first, second);
    if (kind < 0) {
        return -1;
    }
    uint64_t v = (uint64_t)(first & 0x1FFFFFFFu) | ((uint64_t)second << 29);
    unsigned at = 0;
    if (kind == LP_PACKET_WORLD) {
        struct lp_world *to = &scene->world;
        WORLD_FIELDS(GET)
        to->prop_x = window_x(to->prop_x);
    } else if (kind == LP_PACKET_BACK) {
        struct lp_back *to = &scene->back;
        BACK_FIELDS(GET)
    } else {
        struct lp_pose *to = &scene->pet[kind];
        PET_FIELDS(GET)
        to->x = window_x(to->x);
        if (to->species >= LP_SPECIES_COUNT) {
            to->species = LP_CAT;
        }
        if (to->action >= LP_ACTION_COUNT) {
            to->action = LP_IDLE;
        }
    }
    return kind;
}
