/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * Behaviour of the Lily58 OLED pets (see lily58_pet.h). The renderer lives in
 * lily58_pet_render.c. All times are in ticks of LP_TICK_MS (100 ms).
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
    G_FEED, /* making room first, then the command happens */
    G_PARTY,
    G_PAT,
};

/* What two pets can play together. */
enum lp_social { S_NONE, S_GREET, S_TAG, S_LEAP, S_PASS, S_DANCE, S_CUDDLE, S_PARADE };

/* =========================================================================
 *  Helpers
 * ========================================================================= */

static uint32_t rnd(struct lp_game *g) {
    g->rng ^= g->rng << 13;
    g->rng ^= g->rng >> 17;
    g->rng ^= g->rng << 5;
    return g->rng;
}

static int rndn(struct lp_game *g, int n) { return (int)(rnd(g) % (uint32_t)n); }
static int between(struct lp_game *g, int lo, int hi) { return lo + rndn(g, hi - lo + 1); }
static bool chance(struct lp_game *g, int percent) { return rndn(g, 100) < percent; }

static bool has(const struct lp_game *g, int i) { return (g->present >> i) & 1; }
static int slot_of(const struct lp_game *g, const struct lp_pet *p) { return (int)(p - g->pet); }

static int pet_count(const struct lp_game *g) {
    int n = 0;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        n += has(g, i);
    }
    return n;
}

static bool walking(const struct lp_pet *p) { return p->action == LP_WALK || p->action == LP_RUN; }

static bool bedtime(const struct lp_pet *p) {
    return p->action == LP_SLEEP || p->action == LP_YAWN || (walking(p) && p->goal == G_SLEEP);
}

static bool is_typist(const struct lp_game *g, const struct lp_pet *p) {
    return g->session > 0 && g->typist == slot_of(g, p) + 1;
}

static bool typing_now(const struct lp_game *g) { return g->quiet_ticks < 15; }

/* Is the betta here? Then the meadow is its aquarium and it is alone. */
static bool aquarium(const struct lp_game *g) {
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(g, i) && g->pet[i].species == LP_BETTA) {
            return true;
        }
    }
    return false;
}

static void x_range(const struct lp_game *g, int *lo, int *hi) {
    int half = aquarium(g) ? 16 : PET_HALF; /* the fins need room */
    if (g->linked) {
        *lo = half;
        *hi = 2 * LP_SCREEN_W - half;
    } else {
        *lo = g->side * LP_SCREEN_W + half;
        *hi = g->side * LP_SCREEN_W + LP_SCREEN_W - half;
    }
}

/* The x a resting pet has on the given screen, fully visible. */
static int screen_x(const struct lp_game *g, int screen, int x_on_screen) {
    return (g->linked ? screen : g->side) * LP_SCREEN_W + x_on_screen;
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
        action != LP_POUNCE && action != LP_JUMP) { /* fish and bird stay in profile */
        p->facing = LP_DOWN; /* face the person at the keyboard */
    }
    if (action == LP_IDLE || action == LP_SIT) {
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
    start(p, run ? LP_RUN : LP_WALK, 160);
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
    start(p, LP_JUMP, len);
}

static void hop(struct lp_game *g, struct lp_pet *p, uint16_t len, uint8_t height) {
    leap(g, p, PX(p->x), PX(p->y), len, height);
}

/* A pet caught between the two screens steps fully onto one of them. */
static void tidy(struct lp_game *g, struct lp_pet *p) {
    if (g->linked && iabs(PX(p->x) - LP_SCREEN_W) < 10) {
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
    return true;
}

/* A new resting place: fully on one screen, away from where the pet and the
 * others are, preferably on the emptier screen. */
static void random_spot(struct lp_game *g, const struct lp_pet *p, int *x, int *y) {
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
    g->hits = 0;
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
    int lo = g->linked ? 3 : g->side * LP_SCREEN_W + 3;
    int hi = g->linked ? 2 * LP_SCREEN_W - 4 : g->side * LP_SCREEN_W + 28;

    switch (g->prop) {
    case LP_BALL:
        if (g->game == S_PASS) {
            break; /* the players move it */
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

static void end_game(struct lp_game *g, bool happy) {
    if (g->game == S_NONE) {
        return;
    }
    if (g->game == S_PASS && g->prop == LP_BALL) {
        drop_prop(g);
    }
    g->game = S_NONE;
    g->game_cool = (uint16_t)between(g, 30, 90);
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        if (!p->in_game) {
            continue;
        }
        p->in_game = false;
        p->goal = G_IDLE;
        if (!has(g, i)) {
            continue;
        }
        if (happy) {
            emote(p, LP_HEART, 16);
            start(p, LP_HAPPY, 14);
        } else if (p->action == LP_IDLE || p->action == LP_SIT || walking(p)) {
            settle(g, p);
        }
    }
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
        return true;
    case LP_WALK:
    case LP_RUN:
        return p->goal == G_IDLE;
    default:
        return false;
    }
}

/* What to play next: ball rallies are the favourite. */
static uint8_t pick_game(struct lp_game *g) {
    static const uint8_t mix[] = {S_PASS, S_PASS,  S_PASS,   S_GREET,  S_TAG,
                                  S_LEAP, S_DANCE, S_CUDDLE, S_PARADE, S_PARADE};
    return mix[rndn(g, (int)sizeof(mix))];
}

/* a starts a game. Rallies and parades take everybody who has time, the other
 * games one friend. */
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
    if (kind != S_PASS && kind != S_PARADE && n > 1) {
        others[0] = others[rndn(g, n)];
        n = 1;
    }

    g->game = kind;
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
            g->mood = (uint8_t)imin(100, g->mood + 4);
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
        g->mood = (uint8_t)imin(100, g->mood + 4);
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
    default:
        end_game(g, false);
        break;
    }
}

/* =========================================================================
 *  Decisions
 * ========================================================================= */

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
        start(p, LP_IDLE, (uint16_t)between(g, 8, 22));
    }
}

static void chase(struct lp_game *g, struct lp_pet *p, uint8_t goal) {
    walk_to(g, p, PX(g->prop_x), PX(g->prop_y), true, goal);
}

/* The betta's day: gliding, hovering, darting and showing off its fins. */
static void choose_fish(struct lp_game *g, struct lp_pet *p) {
    int r = rndn(g, 100), x, y;
    if (r < 48) {
        random_spot(g, p, &x, &y);
        walk_to(g, p, x, y, false, G_IDLE);
    } else if (r < 54) {
        random_spot(g, p, &x, &y);
        walk_to(g, p, x, y, true, G_IDLE);
    } else if (r < 72) {
        start(p, LP_IDLE, (uint16_t)between(g, 20, 45));
    } else if (r < 90) { /* flaring, then a bubble nest */
        start(p, LP_SPECIAL, SPECIAL_TICKS);
    } else { /* live food */
        if (g->prop == LP_NO_PROP) {
            spawn_critter(g);
        }
        p->goal = G_CRITTER;
        start(p, LP_IDLE, 10);
    }
}

static void choose(struct lp_game *g, struct lp_pet *p) {
    p->goal = G_IDLE;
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
        go_to_bed(g, p);
        return;
    }
    /* do not settle down on the gap between the two screens */
    if (g->linked && iabs(PX(p->x) - LP_SCREEN_W) < 10) {
        walk_to(g, p, PX(p->x) < LP_SCREEN_W ? 18 : 46, PX(p->y), false, G_IDLE);
        return;
    }

    if (p->species == LP_BETTA) {
        if (g->prop == LP_CRITTER && g->prop_life > 0 && chance(g, 50)) {
            chase(g, p, G_CRITTER);
        } else {
            choose_fish(g, p);
        }
        return;
    }

    int r = rndn(g, 100);
    if (g->energy < 25 && r < 45) {
        start(p, LP_SIT, (uint16_t)between(g, 30, 60));
        return;
    }
    /* finish what is already lying around first */
    if (g->prop == LP_BALL && g->game != S_PASS && r < 50) {
        chase(g, p, G_BALL);
        return;
    }
    if (g->prop == LP_CRITTER && g->prop_life > 0 && r < 35) {
        chase(g, p, G_CRITTER);
        return;
    }
    /* company is the most fun */
    if (g->game == S_NONE && g->game_cool == 0 && chance(g, 70) &&
        start_game(g, p, pick_game(g))) {
        return;
    }

    r = rndn(g, 100);
    int x, y;
    if (r < 18) {
        random_spot(g, p, &x, &y);
        walk_to(g, p, x, y, false, G_IDLE);
    } else if (r < 27) { /* zoomies */
        p->zoom_left = (uint8_t)between(g, 2, 4);
        random_spot(g, p, &x, &y);
        walk_to(g, p, x, y, true, G_IDLE);
        emote(p, LP_BANG, 6);
    } else if (r < 36) {
        start(p, LP_IDLE, (uint16_t)between(g, 10, 26));
    } else if (r < 43) {
        start(p, LP_SIT, (uint16_t)between(g, 20, 40));
    } else if (r < 50) {
        start(p, LP_GROOM, (uint16_t)between(g, 18, 32));
    } else if (r < 55) {
        hop(g, p, 8, 14);
    } else if (r < 68) {
        if (g->prop == LP_NO_PROP) {
            random_spot(g, p, &x, &y);
            spawn_ball(g, x, y);
        }
        p->look = LP_LOOK_DOWN;
        p->goal = G_BALL;
        start(p, LP_IDLE, 5);
    } else if (r < 80) {
        if (g->prop == LP_NO_PROP) {
            spawn_critter(g);
        }
        p->goal = G_CRITTER;
        start(p, LP_IDLE, 10);
    } else {
        toy_spot(slot_of(g, p), g->side, g->linked, &x, &y);
        walk_to(g, p, x, y, chance(g, 40), G_SPECIAL);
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
    bool run = p->action == LP_RUN;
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

    int speed = run ? 44 : 18;
    if (p->species == LP_BETTA) { /* glides */
        speed = run ? 30 : 12;
    }
    if (p->in_game && g->game == S_PARADE && slot_of(g, p) != g->player[0]) {
        speed = 24; /* keep up! */
    }
    if (g->energy < 25) {
        speed = speed * 2 / 3;
    }
    if (p->in_game && g->game == S_TAG) { /* the chaser is a bit faster */
        bool it = slot_of(g, p) == g->player[g->game_step & 1];
        speed = it ? 50 : 32;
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
        g->mood = (uint8_t)imin(100, g->mood + 4);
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
    case LP_GROOM:
        if (p->t >= p->len) {
            choose(g, p);
        }
        break;
    case LP_WALK:
    case LP_RUN:
        walk_step(g, p);
        break;
    case LP_JUMP:
        p->x = (int16_t)(p->from_x + (p->to_x - p->from_x) * (int)imin(p->t, p->len) / p->len);
        p->y = (int16_t)(p->from_y + (p->to_y - p->from_y) * (int)imin(p->t, p->len) / p->len);
        p->z = arc(p->t, p->len, p->jump_h);
        if (p->t >= p->len) {
            settle(g, p);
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
        if (p->t >= p->len) {
            g->energy = (uint8_t)imin(100, g->energy + 8);
            g->mood = (uint8_t)imin(100, g->mood + 5);
            emote(p, LP_HEART, 16);
            start(p, LP_HAPPY, 14);
        }
        break;
    case LP_PETTED:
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
            g->hits++;
        }
        if (p->t >= p->len) {
            if (p->in_game || g->prop != LP_BALL) {
                settle(g, p);
            } else if (g->hits >= 6) {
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
            bed_spot(slot_of(g, p), g->side, g->linked, &x, &y);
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
    if (p->in_game || (p->action != LP_IDLE && p->action != LP_SIT)) {
        return;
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
    return p->action == LP_IDLE || p->action == LP_SIT || p->action == LP_GROOM;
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
        return true;
    case LP_WALK:
    case LP_RUN:
        return p->goal != G_LASER && p->goal != G_CALL && p->goal < G_FEED;
    case LP_SPECIAL:
        return p->t > 8;
    default:
        return false;
    }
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
        g->mood = (uint8_t)imin(100, g->mood + 1);
    }
    g->snack_keys = (uint16_t)imin(SNACK_EVERY, g->snack_keys + in->typed);

    if (g->session == 0) {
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
        if (p->in_game) {
            end_game(g, false);
        }
        if (p->action == LP_SPECIAL) { /* hop out of the toy first */
            p->y = (int16_t)imin(p->y + Q(28), Q(PET_MAX_Y - 5));
        }
        p->zoom_left = 0;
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
    if (p->in_game) {
        end_game(g, false);
    }
    p->zoom_left = 0;
    p->goal = G_IDLE;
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
    drop_prop(g);
    g->linked = linked;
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
            bed_spot(i, g->side, linked, &x, &y);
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
    int drain = 0, asleep = 0, n = 0;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (!has(g, i)) {
            continue;
        }
        const struct lp_pet *p = &g->pet[i];
        n++;
        if (p->action == LP_SLEEP) {
            asleep++;
        } else if (p->action == LP_RUN || p->action == LP_DANCE || p->action == LP_SPECIAL) {
            drain += 3;
        } else if (p->action == LP_WALK) {
            drain += 1;
        }
    }
    bool resting = n > 0 && asleep == n;
    g->energy_acc = (uint16_t)(g->energy_acc + (resting ? 8 * n : drain));
    if (g->energy_acc >= 160 * imax(n, 1)) {
        g->energy_acc = 0;
        g->energy = (uint8_t)iclamp(g->energy + (resting ? 1 : -1), 10, 100);
    }
    if (rndn(g, 3000) == 0 && g->mood > 35) {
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
    if (g->pet[slot].in_game) {
        end_game(g, false);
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
    emote(p, LP_HEART, 16);
    start(p, LP_HAPPY, 14);
}

static void publish(struct lp_game *g) {
    struct lp_world *w = &g->scene.world;

    w->present = g->present;
    w->paws = g->paws;
    w->prop = g->prop;
    w->prop_x = w->prop_y = w->prop_z = w->prop_frame = 0;
    if (g->prop != LP_NO_PROP) {
        w->prop_x = (uint8_t)iclamp(PX(g->prop_x), 0, 63);
        w->prop_y = (uint8_t)iclamp(PX(g->prop_y), 0, 127);
        w->prop_z = (uint8_t)(iclamp(PX(g->prop_z), 0, 30) & ~1);
        if (g->prop == LP_BALL) {
            w->prop_frame = (uint8_t)((g->roll >> 6) & 3);
        }
    }
    w->status = g->status;
    w->nap = g->nap;
    w->energy = g->energy;
    w->mood = g->mood;

    for (int i = 0; i < LP_MAX_PETS; i++) {
        const struct lp_pet *p = &g->pet[i];
        struct lp_pose *s = &g->scene.pet[i];
        if (!has(g, i)) {
            *s = (struct lp_pose){0};
            continue;
        }
        bool still = p->action == LP_IDLE || p->action == LP_SIT || p->action == LP_SLEEP ||
                     p->action == LP_TAP;
        s->species = p->species;
        s->action = p->action;
        s->facing = p->facing;
        /* resting poses animate from the screen's own clock: nothing to stream */
        s->t = still ? 0 : (uint8_t)(p->t & 63);
        s->x = (uint8_t)iclamp(PX(p->x), 0, 63);
        s->y = (uint8_t)iclamp(PX(p->y), 0, 127);
        s->z = (uint8_t)iclamp(p->z, 0, 31);
        s->look = p->look;
        s->emote = p->emote_t ? p->emote : LP_NO_EMOTE;
    }
}

void lp_game_restore(struct lp_game *g, const uint8_t *species, int count) {
    end_game(g, false);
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

void lp_game_init(struct lp_game *g, uint32_t seed, uint8_t side, bool linked) {
    *g = (struct lp_game){0};
    g->rng = seed ? seed : 0x1234ABCDu;
    g->side = side;
    g->linked = linked;
    g->energy = 78;
    g->mood = 72;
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

static void laser_move(struct lp_game *g, uint8_t dirs, int step) {
    if (!dirs) {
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
    int dx = ((dirs & 8) ? 1 : 0) - ((dirs & 4) ? 1 : 0);
    int dy = ((dirs & 2) ? 1 : 0) - ((dirs & 1) ? 1 : 0);
    int lo = g->linked ? 3 : g->side * LP_SCREEN_W + 3;
    int hi = g->linked ? 2 * LP_SCREEN_W - 4 : g->side * LP_SCREEN_W + 28;
    g->prop_x = Q(iclamp(PX(g->prop_x) + dx * step, lo, hi));
    g->prop_y = Q(iclamp(PX(g->prop_y) + dy * step, 20, 122));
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

    int species = species_of(command);
    if (species >= 0) {
        toggle_pet(g, (uint8_t)species);
        g->status = false;
        publish(g);
        return;
    }

    g->status = false;
    g->calm_ticks = 0;
    if (command == LP_CMD_SLEEP) {
        g->nap = !g->nap;
        end_game(g, false);
        for (int i = 0; i < LP_MAX_PETS; i++) {
            if (!has(g, i)) {
                continue;
            }
            if (g->nap) {
                drop_prop(g);
                go_to_bed(g, &g->pet[i]);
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
            g->mood = (uint8_t)imin(100, g->mood + 3);
            if (p->action == LP_SLEEP) {
                emote(p, LP_HEART, 20); /* smiles without waking */
            } else {
                if (p->in_game) {
                    end_game(g, false);
                }
                p->zoom_left = 0;
                make_way_then(g, p, G_PAT, true);
            }
            break;
        }
        publish(g);
        return;
    }

    end_game(g, false);
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (has(g, i)) {
            g->pet[i].zoom_left = 0;
            wake(&g->pet[i]);
        }
    }

    switch (command) {
    case LP_CMD_UP:
    case LP_CMD_DOWN:
    case LP_CMD_LEFT:
    case LP_CMD_RIGHT:
        /* a tap nudges the dot; holding the key is handled by input.steer */
        laser_move(g, (uint8_t)(1u << (command - LP_CMD_UP)), 5);
        for (int i = 0; i < LP_MAX_PETS; i++) {
            struct lp_pet *p = &g->pet[i];
            if (has(g, i) && p->action != LP_POUNCE && !(walking(p) && p->goal == G_LASER)) {
                chase(g, p, G_LASER);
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
                playing = start_game(g, &g->pet[i], pick_game(g));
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
            walk_to(g, &g->pet[i], x, y, true, G_CALL);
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
    laser_move(g, in->steer, 4);
    typing(g, in);
    prop_step(g);
    game_step(g);

    bool sleepy = g->nap || g->calm_ticks >= SLEEP_TICKS;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        struct lp_pet *p = &g->pet[i];
        if (!has(g, i)) {
            continue;
        }
        if (sleepy && (p->action == LP_IDLE || p->action == LP_SIT || p->action == LP_GROOM ||
                       p->action == LP_WALK) &&
            !bedtime(p)) {
            if (p->in_game) {
                end_game(g, false);
            }
            go_to_bed(g, p);
        }
        action_step(g, p);
        watch(g, p);
    }
    if (g->clock % 11 == 0 && !sleepy) {
        make_room(g);
    }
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
    F(x, 6, 0)                                                                                     \
    F(y, 7, 0)                                                                                     \
    F(z, 5, 0)                                                                                     \
    F(look, 3, 0)                                                                                  \
    F(emote, 3, 0)

#define WORLD_FIELDS(F)                                                                            \
    F(present, 3, 0)                                                                               \
    F(paws, 2, 0)                                                                                  \
    F(prop, 2, 0)                                                                                  \
    F(prop_x, 6, 0)                                                                                \
    F(prop_y, 7, 0)                                                                                \
    F(prop_z, 4, 1)                                                                                \
    F(prop_frame, 2, 0)                                                                            \
    F(status, 1, 0)                                                                                \
    F(nap, 1, 0)                                                                                   \
    F(energy, 7, 0)                                                                                \
    F(mood, 7, 0)

#define PUT(field, bits, shift)                                                                    \
    v |= (uint64_t)((from->field >> (shift)) & ((1u << (bits)) - 1u)) << at;                       \
    at += (bits);
#define GET(field, bits, shift)                                                                    \
    to->field = (uint8_t)(((v >> at) & ((1u << (bits)) - 1u)) << (shift));                         \
    at += (bits);

void lp_scene_pack(const struct lp_scene *scene, int kind, uint32_t *first, uint32_t *second) {
    uint64_t v = 0;
    unsigned at = 0;
    if (kind == LP_PACKET_WORLD) {
        const struct lp_world *from = &scene->world;
        WORLD_FIELDS(PUT)
    } else {
        const struct lp_pose *from = &scene->pet[kind];
        PET_FIELDS(PUT)
    }
    *first = LP_PACKET_MARK | ((uint32_t)kind << 29) | (uint32_t)(v & 0x1FFFFFFFu);
    *second = (uint32_t)(v >> 29);
}

int lp_scene_unpack(struct lp_scene *scene, uint32_t first, uint32_t second) {
    if (!(first & LP_PACKET_MARK)) {
        return -1;
    }
    int kind = (int)((first >> 29) & 3u);
    uint64_t v = (uint64_t)(first & 0x1FFFFFFFu) | ((uint64_t)second << 29);
    unsigned at = 0;
    if (kind == LP_PACKET_WORLD) {
        struct lp_world *to = &scene->world;
        WORLD_FIELDS(GET)
    } else {
        struct lp_pose *to = &scene->pet[kind];
        PET_FIELDS(GET)
        if (to->species >= LP_SPECIES_COUNT) {
            to->species = LP_CAT;
        }
        if (to->action >= LP_ACTION_COUNT) {
            to->action = LP_IDLE;
        }
    }
    return kind;
}
