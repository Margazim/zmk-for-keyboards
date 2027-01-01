/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * See lily58_pet.h. The file has two halves: the behaviour of the pet
 * (lp_game_*) and the renderer (lp_fx_step / lp_render).
 */

#include <stddef.h>

#include "lily58_pet.h"

struct lp_sprite {
    const char *const *rows;
    uint8_t h;
};

#include "lily58_pet_art.h"

#define Q(v) ((int16_t)((v) * 16))
#define PX(v) ((v) >> 4)

#define PET_HALF 12 /* horizontal room the pet needs on each side */
#define PET_MIN_Y 30
#define PET_MAX_Y 122
#define SLEEP_TICKS 600 /* 60 s without a key press */
#define SNACK_EVERY 150 /* key presses per reward snack */
#define SPECIAL_TICKS 60

/* Why the pet is walking somewhere. */
enum lp_goal { G_IDLE, G_SLEEP, G_BALL, G_CRITTER, G_SNACK, G_SPECIAL, G_TAP };

static int iabs(int v) { return v < 0 ? -v : v; }
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }
static int iclamp(int v, int lo, int hi) { return imax(lo, imin(hi, v)); }

/* =========================================================================
 *  Layout shared by simulation and renderer
 * ========================================================================= */

/* Where the species toy (box, hot spring, wheel, ...) stands: pet feet. */
static void toy_spot(uint8_t side, bool linked, int *x, int *y) {
    *x = linked ? 16 : side * LP_SCREEN_W + 16;
    *y = 56;
}

static void bed_spot(uint8_t side, bool linked, int *x, int *y) {
    *x = linked ? LP_SCREEN_W + 16 : side * LP_SCREEN_W + 16;
    *y = 114;
}

/* =========================================================================
 *  Simulation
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

static void x_range(const struct lp_game *g, int *lo, int *hi) {
    if (g->linked) {
        *lo = PET_HALF;
        *hi = 2 * LP_SCREEN_W - PET_HALF;
    } else {
        *lo = g->side * LP_SCREEN_W + PET_HALF;
        *hi = g->side * LP_SCREEN_W + LP_SCREEN_W - PET_HALF;
    }
}

/* A new resting place: fully on one screen and noticeably higher or lower. */
static void random_spot(struct lp_game *g, int *x, int *y) {
    int screen = g->side;
    if (g->linked) {
        screen = PX(g->x) >= LP_SCREEN_W;
        if (chance(g, 45)) {
            screen ^= 1;
        }
    }
    *x = screen * LP_SCREEN_W + between(g, PET_HALF, LP_SCREEN_W - PET_HALF);
    *y = between(g, PET_MIN_Y, PET_MAX_Y);
    for (int i = 0; i < 4 && iabs(*y - PX(g->y)) < 22; i++) {
        *y = between(g, PET_MIN_Y, PET_MAX_Y);
    }
}

static void start(struct lp_game *g, uint8_t action, uint16_t len) {
    g->action = action;
    g->t = 0;
    g->len = len;
    g->z = 0;
    if (action != LP_WALK && action != LP_RUN && action != LP_SWIPE && action != LP_POUNCE &&
        action != LP_JUMP) {
        g->facing = LP_DOWN; /* face the person at the keyboard */
    }
    if (action == LP_IDLE || action == LP_SIT) {
        g->look = LP_AHEAD;
    }
    if (action == LP_TAP && g->y > Q(PET_MAX_Y - 5)) {
        g->y = Q(PET_MAX_Y - 5); /* room for the keyboard */
    }
}

static void emote(struct lp_game *g, uint8_t what, uint8_t ticks) {
    g->emote = what;
    g->emote_t = ticks;
}

static void walk_to(struct lp_game *g, int x, int y, bool run, uint8_t goal) {
    int lo, hi;
    x_range(g, &lo, &hi);
    g->tx = Q(iclamp(x, lo, hi));
    g->ty = Q(iclamp(y, PET_MIN_Y, PET_MAX_Y));
    g->goal = goal;
    start(g, run ? LP_RUN : LP_WALK, 160);
}

/* Parabolic jump from the current spot towards to_x. */
static void jump(struct lp_game *g, int to_x, uint16_t len, uint8_t goal) {
    int lo, hi;
    x_range(g, &lo, &hi);
    g->from_x = g->x;
    g->to_x = Q(iclamp(to_x, lo, hi));
    g->goal = goal;
    start(g, LP_JUMP, len);
}

static uint8_t arc(int t, int len, int height) {
    if (t <= 0 || t >= len) {
        return 0;
    }
    return (uint8_t)iclamp(4 * height * t * (len - t) / (len * len), 0, 31);
}

static void face_toward(struct lp_game *g, int dx, int dy) {
    int ax = iabs(dx), ay = iabs(dy);
    bool horizontal = g->facing == LP_LEFT || g->facing == LP_RIGHT;
    /* hysteresis so diagonal walks do not flicker between two views */
    if (horizontal ? (ay * 2 > ax * 3) : (ax * 2 > ay * 3)) {
        horizontal = !horizontal;
    }
    if (horizontal) {
        g->facing = dx < 0 ? LP_LEFT : LP_RIGHT;
    } else {
        g->facing = dy < 0 ? LP_UP : LP_DOWN;
    }
}

/* One step towards (tx, ty); returns true on arrival. */
static bool move(struct lp_game *g, int speed) {
    int dx = g->tx - g->x, dy = g->ty - g->y;
    int ax = iabs(dx), ay = iabs(dy);
    int dist = imax(ax, ay) + imin(ax, ay) * 3 / 8;
    if (dist <= speed) {
        g->x = g->tx;
        g->y = g->ty;
        return true;
    }
    face_toward(g, dx, dy);
    g->x = (int16_t)(g->x + dx * speed / dist);
    g->y = (int16_t)(g->y + dy * speed / dist);
    return false;
}

/* ---------- toys ---------- */

static void drop_prop(struct lp_game *g) {
    g->prop = LP_NO_PROP;
    g->perch_t = 0;
}

static void spawn_ball(struct lp_game *g) {
    int x, y;
    random_spot(g, &x, &y);
    g->prop = LP_BALL;
    g->prop_x = Q(x);
    g->prop_y = Q(y);
    g->prop_z = 0;
    g->prop_vx = (int16_t)between(g, -40, 40);
    g->prop_vy = (int16_t)between(g, -48, 48);
    g->prop_life = 300;
    g->hits = 0;
    g->perch_t = 0;
}

static void spawn_critter(struct lp_game *g) {
    int screen = g->linked ? rndn(g, 2) : g->side;
    g->prop = LP_CRITTER;
    g->prop_x = Q(screen * LP_SCREEN_W + between(g, 6, 26));
    g->prop_y = Q(14);
    g->prop_z = Q(8);
    g->prop_vx = (int16_t)between(g, -16, 16);
    g->prop_vy = 20;
    g->prop_life = 220;
    g->perch_t = 0;
}

static void spawn_snack(struct lp_game *g) {
    int screen = g->linked ? PX(g->x) >= LP_SCREEN_W : g->side;
    int y = PX(g->y) > 76 ? PX(g->y) - between(g, 24, 44) : PX(g->y) + between(g, 24, 44);
    g->prop = LP_SNACK;
    g->prop_x = Q(screen * LP_SCREEN_W + between(g, 8, 23));
    g->prop_y = Q(iclamp(y, 36, 120));
    g->prop_z = Q(30);
    g->prop_vx = g->prop_vy = g->prop_vz = 0;
    g->prop_life = 400;
    g->bites = 0;
    g->perch_t = 0;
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
    case LP_BALL: {
        g->prop_x = (int16_t)(g->prop_x + g->prop_vx);
        g->prop_y = (int16_t)(g->prop_y + g->prop_vy);
        bounce_axis(&g->prop_x, &g->prop_vx, lo, hi);
        bounce_axis(&g->prop_y, &g->prop_vy, 12, 124);
        g->roll = (uint16_t)(g->roll + iabs(g->prop_vx) + iabs(g->prop_vy));
        g->prop_vx = (int16_t)(g->prop_vx * 15 / 16);
        g->prop_vy = (int16_t)(g->prop_vy * 15 / 16);
        if (--g->prop_life == 0) {
            drop_prop(g);
        }
        break;
    }
    case LP_CRITTER: {
        if (g->perch_t > 0) { /* sitting on the pet's nose */
            g->prop_x = g->x;
            g->prop_y = (int16_t)(g->y + Q(1));
            g->prop_z = Q(12);
            if (--g->perch_t == 0 || (g->action != LP_IDLE && g->action != LP_SIT)) {
                g->perch_t = 0;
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
    }
    case LP_SNACK:
        if (g->prop_z > 0 || g->prop_vz > 0) {
            g->prop_vz = (int16_t)(g->prop_vz - 10);
            g->prop_z = (int16_t)(g->prop_z + g->prop_vz);
            if (g->prop_z <= 0) {
                g->prop_z = 0;
                g->prop_vz = g->prop_vz < -36 ? (int16_t)(-g->prop_vz / 3) : 0;
            }
        }
        if (--g->prop_life == 0) {
            drop_prop(g);
        }
        break;
    default:
        break;
    }
}

/* ---------- decisions ---------- */

static bool typing_now(const struct lp_game *g) { return g->idle_ticks < 15; }

static void settle(struct lp_game *g) {
    if (typing_now(g)) {
        start(g, LP_TAP, 0);
    } else {
        start(g, LP_IDLE, (uint16_t)between(g, 8, 22));
    }
}

static void choose(struct lp_game *g) {
    if (typing_now(g)) {
        start(g, LP_TAP, 0);
        return;
    }

    int r = rndn(g, 100);
    if (g->energy < 25 && r < 50) {
        start(g, LP_SIT, (uint16_t)between(g, 30, 60));
        return;
    }

    /* finish what is already lying around first */
    if (g->prop == LP_BALL && r < 60) {
        walk_to(g, PX(g->prop_x), PX(g->prop_y), true, G_BALL);
        return;
    }
    if (g->prop == LP_CRITTER && g->prop_life > 0 && r < 45) {
        walk_to(g, PX(g->prop_x), PX(g->prop_y), true, G_CRITTER);
        return;
    }
    if (g->prop == LP_SNACK) {
        walk_to(g, PX(g->prop_x), PX(g->prop_y), true, G_SNACK);
        return;
    }

    r = rndn(g, 100);
    int x, y;
    if (r < 20) {
        random_spot(g, &x, &y);
        walk_to(g, x, y, false, G_IDLE);
    } else if (r < 30) { /* zoomies */
        g->zoom_left = (uint8_t)between(g, 2, 4);
        random_spot(g, &x, &y);
        walk_to(g, x, y, true, G_IDLE);
        emote(g, LP_BANG, 6);
    } else if (r < 40) {
        start(g, LP_IDLE, (uint16_t)between(g, 10, 26));
    } else if (r < 47) {
        start(g, LP_SIT, (uint16_t)between(g, 20, 40));
    } else if (r < 54) {
        start(g, LP_GROOM, (uint16_t)between(g, 18, 32));
    } else if (r < 60) {
        jump(g, PX(g->x), 8, G_IDLE);
    } else if (r < 73) {
        if (g->prop == LP_NO_PROP) {
            spawn_ball(g);
        }
        g->look = LP_LOOK_DOWN;
        start(g, LP_IDLE, 5);
        g->goal = G_BALL;
    } else if (r < 86) {
        if (g->prop == LP_NO_PROP) {
            spawn_critter(g);
        }
        start(g, LP_IDLE, 10);
        g->goal = G_CRITTER;
    } else {
        toy_spot(g->side, g->linked, &x, &y);
        walk_to(g, x, y, chance(g, 40), G_SPECIAL);
    }
}

static void arrive(struct lp_game *g) {
    switch (g->goal) {
    case G_SLEEP:
        drop_prop(g);
        start(g, LP_SLEEP, 0);
        break;
    case G_BALL:
        if (g->prop == LP_BALL) {
            g->facing = g->prop_x < g->x ? LP_LEFT : LP_RIGHT;
            start(g, LP_SWIPE, 6);
        } else {
            settle(g);
        }
        break;
    case G_CRITTER:
        if (g->prop == LP_CRITTER) {
            g->facing = g->prop_x < g->x ? LP_LEFT : LP_RIGHT;
            g->caught = chance(g, 40);
            g->from_x = g->x;
            g->to_x = g->prop_x;
            start(g, LP_POUNCE, 8);
        } else {
            settle(g);
        }
        break;
    case G_SNACK:
        if (g->prop == LP_SNACK) {
            start(g, LP_EAT, 24);
        } else {
            settle(g);
        }
        break;
    case G_SPECIAL:
        start(g, LP_SPECIAL, SPECIAL_TICKS);
        break;
    case G_TAP:
        start(g, LP_TAP, 0);
        break;
    default:
        if (g->zoom_left > 0) {
            int x, y;
            g->zoom_left--;
            random_spot(g, &x, &y);
            walk_to(g, x, y, true, G_IDLE);
        } else {
            settle(g);
        }
        break;
    }
}

/* ---------- actions ---------- */

static void walk_step(struct lp_game *g) {
    bool run = g->action == LP_RUN;
    int lo, hi;
    x_range(g, &lo, &hi);

    /* chase moving things; stop beside them, not on top */
    if (g->goal == G_BALL || g->goal == G_CRITTER || g->goal == G_SNACK) {
        uint8_t want = g->goal == G_BALL ? LP_BALL : g->goal == G_CRITTER ? LP_CRITTER : LP_SNACK;
        if (g->prop != want) {
            settle(g);
            return;
        }
        int px = PX(g->prop_x), py = PX(g->prop_y);
        int off = PX(g->x) < px ? -10 : 10;
        if (px + off < lo || px + off > hi) {
            off = -off;
        }
        if (g->goal == G_SNACK) {
            off = 0; /* stands behind the snack and eats it */
            py -= 4;
        }
        g->tx = Q(iclamp(px + off, lo, hi));
        g->ty = Q(iclamp(py, PET_MIN_Y, PET_MAX_Y));
        int reach = g->goal == G_CRITTER ? 18 : g->goal == G_BALL ? 12 : 3;
        if (iabs(PX(g->x) - px) <= reach && iabs(PX(g->y) - py) <= 6) {
            g->z = 0;
            arrive(g);
            return;
        }
    }

    int speed = run ? 44 : 18;
    if (g->energy < 25) {
        speed = speed * 2 / 3;
    }

    bool done = false;
    if (g->species == LP_FROG) { /* frogs do not walk, they hop */
        int period = run ? 5 : 8;
        int p = g->t % period;
        if (p >= 1 && p <= 4) {
            done = move(g, speed * period / 4);
            g->z = arc(p, 5, run ? 9 : 6);
        } else {
            g->z = 0;
            face_toward(g, g->tx - g->x, g->ty - g->y);
        }
    } else {
        done = move(g, speed);
    }

    if (done || g->t >= g->len) {
        g->z = 0;
        arrive(g);
    }
}

static void special_step(struct lp_game *g) {
    int t = g->t;
    switch (g->species) {
    case LP_CAT: /* hop into the box, duck, peek around, hop out */
        g->z = t < 7 ? arc(t, 7, 12) : t > 50 ? arc(t - 50, 8, 14) : 0;
        g->look = (t > 26 && t < 36) ? LP_LOOK_LEFT
                  : (t >= 36 && t < 46) ? LP_LOOK_RIGHT
                                        : LP_AHEAD;
        break;
    case LP_HAM:
        g->facing = (t > 30 && t < 46) ? LP_LEFT : LP_RIGHT;
        break;
    case LP_BANANA:
        g->z = (uint8_t)((t & 3) == 1 ? 3 : (t & 3) == 2 ? 2 : 0);
        break;
    case LP_TAMA: { /* trampoline: every bounce goes higher */
        int bounce = t / 10;
        g->z = arc(t % 10, 10, imin(30, 10 + bounce * 6));
        break;
    }
    default:
        g->z = 0;
        break;
    }
    if (t >= g->len) {
        g->mood = (uint8_t)imin(100, g->mood + 4);
        emote(g, LP_HEART, 14);
        start(g, LP_HAPPY, 12);
    }
}

static void action_step(struct lp_game *g, const struct lp_input *in) {
    g->t++;

    switch (g->action) {
    case LP_IDLE:
        if (g->prop == LP_NO_PROP && g->t % 8 == 0 && chance(g, 45)) {
            g->look = (uint8_t)between(g, LP_AHEAD, LP_LOOK_DOWN);
        }
        if (g->t >= g->len) {
            if (g->goal == G_BALL && g->prop == LP_BALL) {
                walk_to(g, PX(g->prop_x), PX(g->prop_y), true, G_BALL);
            } else if (g->goal == G_CRITTER && g->prop == LP_CRITTER) {
                walk_to(g, PX(g->prop_x), PX(g->prop_y), true, G_CRITTER);
            } else {
                choose(g);
            }
            if (g->action == LP_IDLE) {
                g->goal = g->goal == G_BALL || g->goal == G_CRITTER ? g->goal : G_IDLE;
            }
        }
        break;
    case LP_SIT:
    case LP_GROOM:
        if (g->t >= g->len) {
            choose(g);
        }
        break;
    case LP_WALK:
    case LP_RUN:
        walk_step(g);
        break;
    case LP_JUMP:
        g->x = (int16_t)(g->from_x + (g->to_x - g->from_x) * (int)imin(g->t, g->len) / g->len);
        g->z = arc(g->t, g->len, 14);
        if (g->t >= g->len) {
            settle(g);
        }
        break;
    case LP_HAPPY:
        g->z = arc(g->t % 6, 6, 6);
        if (g->t >= g->len) {
            settle(g);
        }
        break;
    case LP_EAT:
        if (g->t % 7 == 0 && g->prop == LP_SNACK) {
            if (++g->bites >= 3) {
                drop_prop(g);
            }
        }
        if (g->t >= g->len) {
            drop_prop(g);
            g->energy = (uint8_t)imin(100, g->energy + 10);
            g->mood = (uint8_t)imin(100, g->mood + 6);
            emote(g, LP_HEART, 16);
            start(g, LP_HAPPY, 14);
        }
        break;
    case LP_SWIPE:
        if (g->t == 2 && g->prop == LP_BALL) {
            int dir = g->prop_x < g->x ? -1 : 1;
            g->prop_vx = (int16_t)(dir * between(g, 30, 70));
            g->prop_vy = (int16_t)(between(g, 40, 90) * (chance(g, 50) ? 1 : -1));
            g->prop_life = 300;
            g->hits++;
        }
        if (g->t >= g->len) {
            if (g->hits >= 4 || g->prop != LP_BALL) {
                drop_prop(g);
                emote(g, LP_HEART, 12);
                start(g, LP_HAPPY, 12);
            } else {
                start(g, LP_IDLE, 6); /* watch it roll, then go after it */
                g->goal = G_BALL;
            }
        }
        break;
    case LP_POUNCE: {
        bool frog = g->species == LP_FROG; /* the frog stays put and uses its tongue */
        if (!frog) {
            g->x = (int16_t)(g->from_x + (g->to_x - g->from_x) * (int)imin(g->t, g->len) / g->len);
            g->z = arc(g->t, g->len, 16);
        }
        if (g->t == 4 && g->prop == LP_CRITTER && !g->caught) {
            g->prop_vx = (int16_t)(g->prop_x < g->x ? -40 : 40);
            g->prop_vy = -40;
        }
        if (g->t == 5 && g->caught && g->prop == LP_CRITTER) {
            drop_prop(g);
        }
        if (g->t >= g->len) {
            int lo, hi;
            x_range(g, &lo, &hi);
            g->x = (int16_t)iclamp(g->x, Q(lo), Q(hi));
            if (g->caught) {
                emote(g, LP_HEART, 14);
                start(g, LP_HAPPY, 14);
            } else if (g->prop == LP_CRITTER && chance(g, 60)) {
                start(g, LP_IDLE, 6);
                g->goal = G_CRITTER;
            } else {
                settle(g);
            }
        }
        break;
    }
    case LP_DANCE:
        g->z = (uint8_t)((g->t & 3) == 1 ? 3 : (g->t & 3) == 2 ? 2 : 0);
        if (g->t >= g->len) {
            settle(g);
        }
        break;
    case LP_TAP:
        g->tap_ticks++;
        g->look = g->last_side == 1   ? LP_LOOK_LEFT
                  : g->last_side == 2 ? LP_LOOK_RIGHT
                                      : LP_LOOK_DOWN;
        if (g->idle_ticks > 20) {
            if (g->tap_ticks > 60) {
                emote(g, LP_HEART, 12);
                start(g, LP_HAPPY, 12);
            } else {
                start(g, LP_IDLE, 10);
            }
            g->tap_ticks = 0;
        } else if (g->tap_ticks > 70 && chance(g, 4)) {
            /* every now and then: a little dance, or move the desk elsewhere */
            if (g->hype > 44 && chance(g, 50)) {
                emote(g, LP_NOTE, 24);
                start(g, LP_DANCE, 24);
            } else {
                int x, y;
                random_spot(g, &x, &y);
                walk_to(g, x, y, g->hype > 30, G_TAP);
            }
            g->tap_ticks = 0;
        }
        break;
    case LP_YAWN:
        if (g->t >= g->len) {
            int x, y;
            bed_spot(g->side, g->linked, &x, &y);
            walk_to(g, x, y, false, G_SLEEP);
        }
        break;
    case LP_WAKE:
        if (g->t >= g->len) {
            settle(g);
        }
        break;
    case LP_SPECIAL:
        special_step(g);
        break;
    case LP_SLEEP:
    default:
        break;
    }

    (void)in;
}

/* May a key press pull the pet out of what it is doing right now? */
static bool interruptible(const struct lp_game *g) {
    switch (g->action) {
    case LP_IDLE:
    case LP_SIT:
    case LP_GROOM:
    case LP_HAPPY:
    case LP_YAWN:
        return true;
    case LP_WALK:
    case LP_RUN:
        if (g->goal == G_IDLE || g->goal == G_SLEEP) {
            return true;
        }
        return g->goal == G_TAP ? false : g->hype > 14;
    case LP_SPECIAL:
        return g->hype > 18 && g->t > 8;
    default:
        return false;
    }
}

static void react(struct lp_game *g, const struct lp_input *in) {
    int keys = in->keys_left + in->keys_right;
    bool pressed = keys > 0 || in->enters > 0 || in->backspaces > 0;

    if (pressed) {
        g->idle_ticks = 0;
    } else if (g->idle_ticks < 60000) {
        g->idle_ticks++;
    }

    g->hype = (uint8_t)imin(60, g->hype + keys * 6);
    if (g->hype > 0) {
        g->hype--;
    }
    g->oops = (uint8_t)imin(30, g->oops + in->backspaces * 5);
    if (g->oops > 0) {
        g->oops--;
    }
    if (in->keys_left) {
        g->last_side = 1;
    } else if (in->keys_right) {
        g->last_side = 2;
    }
    g->key_acc = (uint16_t)(g->key_acc + keys);
    if (g->key_acc >= 40) {
        g->key_acc = 0;
        g->mood = (uint8_t)imin(100, g->mood + 1);
    }
    g->snack_keys = (uint16_t)imin(SNACK_EVERY, g->snack_keys + keys);

    if (pressed && g->action == LP_SLEEP) {
        emote(g, LP_BANG, 10);
        start(g, LP_WAKE, 10);
    } else if (keys > 0 && interruptible(g)) {
        if (g->action == LP_SPECIAL) { /* hop out of the toy first */
            g->z = 0;
            g->y = (int16_t)imin(g->y + 28 * 16, (PET_MAX_Y - 5) * 16);
        }
        g->zoom_left = 0;
        g->tap_ticks = 0;
        start(g, LP_TAP, 0);
    }

    if (in->enters > 0 && (g->action == LP_TAP || g->action == LP_IDLE)) {
        jump(g, PX(g->x), 7, G_IDLE);
    }
    if (g->oops > 12 && g->emote_t == 0) {
        emote(g, LP_SWEAT, 14);
    }

    if (g->snack_keys >= SNACK_EVERY && g->prop != LP_SNACK &&
        (g->action == LP_TAP || g->action == LP_IDLE)) {
        g->snack_keys = 0;
        spawn_snack(g);
        emote(g, LP_BANG, 8);
        walk_to(g, PX(g->prop_x), PX(g->prop_y), true, G_SNACK);
    }

    /* long silence: yawn, then off to bed */
    bool heading_to_bed = (g->action == LP_WALK && g->goal == G_SLEEP) || g->action == LP_YAWN ||
                          g->action == LP_SLEEP;
    if (g->idle_ticks >= SLEEP_TICKS && !heading_to_bed &&
        (g->action == LP_IDLE || g->action == LP_SIT || g->action == LP_GROOM ||
         g->action == LP_WALK)) {
        g->zoom_left = 0;
        start(g, LP_YAWN, 14);
    }

    if (in->charging && !g->was_charging && g->action != LP_SLEEP) {
        emote(g, LP_BOLT, 24);
        start(g, LP_HAPPY, 18);
    }
    g->was_charging = in->charging;

    /* gentle reminders */
    if (++g->nag >= 90) {
        g->nag = 0;
        if (g->action == LP_IDLE || g->action == LP_SIT) {
            if (!in->charging && in->battery > 0 && in->battery < 20) {
                emote(g, LP_BATTERY, 24);
            } else if (!in->host_connected) {
                emote(g, LP_QUESTION, 24);
            }
        }
    }
}

static void needs_step(struct lp_game *g) {
    int rate = 0;
    if (g->action == LP_SLEEP) {
        rate = 8; /* +1 every 2 s */
    } else if (g->action == LP_RUN || g->action == LP_DANCE || g->action == LP_SPECIAL) {
        rate = -3;
    } else if (g->action == LP_WALK) {
        rate = -1;
    }
    g->energy_acc = (uint16_t)(g->energy_acc + iabs(rate));
    if (g->energy_acc >= 160) {
        g->energy_acc = 0;
        g->energy = (uint8_t)iclamp(g->energy + (rate > 0 ? 1 : -1), 10, 100);
    }
    if (rndn(g, 3000) == 0 && g->mood > 35) {
        g->mood--;
    }
}

/* Eyes follow whatever is moving around. */
static void watch_prop(struct lp_game *g) {
    if (g->perch_t > 0) {
        g->look = LP_LOOK_CROSS;
        return;
    }
    if (g->prop == LP_NO_PROP || (g->action != LP_IDLE && g->action != LP_SIT)) {
        return;
    }
    int dx = PX(g->prop_x) - PX(g->x);
    int dy = PX(g->prop_y) - PX(g->y);
    if (iabs(dx) > 8) {
        g->look = dx < 0 ? LP_LOOK_LEFT : LP_LOOK_RIGHT;
    } else {
        g->look = dy < -10 ? LP_LOOK_UP : LP_LOOK_DOWN;
    }
    /* a butterfly may settle on a patient pet */
    if (g->prop == LP_CRITTER && g->species != LP_FROG && g->prop_life > 0 && iabs(dx) < 14 &&
        iabs(dy) < 30 && chance(g, 3)) {
        g->perch_t = 30;
        g->len = (uint16_t)(g->t + 34);
        g->goal = G_IDLE;
    }
}

static void publish(struct lp_game *g) {
    struct lp_scene *s = &g->scene;
    bool still = g->action == LP_IDLE || g->action == LP_SIT || g->action == LP_SLEEP ||
                 g->action == LP_TAP;

    s->species = g->species;
    s->action = g->action;
    s->facing = g->facing;
    /* resting poses animate from the screen's own clock: nothing to stream */
    s->t = still ? 0 : (uint8_t)(g->t & 63);
    s->x = (uint8_t)iclamp(PX(g->x), 0, 63);
    s->y = (uint8_t)iclamp(PX(g->y), 0, 127);
    s->z = (uint8_t)iclamp(g->z, 0, 31);
    s->look = g->look;
    s->emote = g->emote_t ? g->emote : LP_NO_EMOTE;
    s->prop = g->prop;
    s->prop_x = s->prop_y = s->prop_z = s->prop_frame = 0;
    if (g->prop != LP_NO_PROP) {
        s->prop_x = (uint8_t)iclamp(PX(g->prop_x), 0, 63);
        s->prop_y = (uint8_t)iclamp(PX(g->prop_y), 0, 127);
        s->prop_z = (uint8_t)(iclamp(PX(g->prop_z), 0, 30) & ~1);
        if (g->prop == LP_BALL) {
            s->prop_frame = (uint8_t)((g->roll >> 6) & 3);
        } else if (g->prop == LP_SNACK) {
            s->prop_frame = (uint8_t)imin(g->bites, 3);
        }
    }
}

void lp_game_init(struct lp_game *g, uint32_t seed, uint8_t side, bool linked) {
    *g = (struct lp_game){0};
    g->rng = seed ? seed : 0x1234ABCDu;
    g->side = side;
    g->linked = linked;
    g->x = Q(side * LP_SCREEN_W + 16);
    g->y = Q(82);
    g->energy = 78;
    g->mood = 72;
    start(g, LP_IDLE, 15);
    publish(g);
}

void lp_game_set_species(struct lp_game *g, uint8_t species) {
    if (species >= LP_SPECIES_COUNT || species == g->species) {
        return;
    }
    g->species = species;
    g->zoom_left = 0;
    g->idle_ticks = 20;
    drop_prop(g);
    emote(g, LP_HEART, 16);
    start(g, LP_HAPPY, 14);
    publish(g);
}

static void set_linked(struct lp_game *g, bool linked) {
    int lo, hi;
    g->linked = linked;
    x_range(g, &lo, &hi);
    drop_prop(g);
    g->zoom_left = 0;
    g->x = (int16_t)iclamp(g->x, Q(lo), Q(hi));
    emote(g, linked ? LP_HEART : LP_QUESTION, 16);
    start(g, linked ? LP_HAPPY : LP_IDLE, 14);
}

void lp_game_step(struct lp_game *g, const struct lp_input *in) {
    if (in->linked != g->linked) {
        set_linked(g, in->linked);
    }
    if (g->emote_t > 0) {
        g->emote_t--;
    }
    react(g, in);
    prop_step(g);
    action_step(g, in);
    needs_step(g);
    watch_prop(g);
    publish(g);
    g->scene.paws = (uint8_t)((in->keys_left ? 1 : 0) | (in->keys_right ? 2 : 0));
}

/* =========================================================================
 *  Scene packet: 63 bits of payload plus the marker bit
 * ========================================================================= */

#define SCENE_FIELDS(F)                                                                            \
    F(species, 3, 0)                                                                               \
    F(action, 4, 0)                                                                                \
    F(facing, 2, 0)                                                                                \
    F(t, 6, 0)                                                                                     \
    F(x, 6, 0)                                                                                     \
    F(y, 7, 0)                                                                                     \
    F(z, 5, 0)                                                                                     \
    F(look, 3, 0)                                                                                  \
    F(paws, 2, 0)                                                                                  \
    F(emote, 3, 0)                                                                                 \
    F(prop, 2, 0)                                                                                  \
    F(prop_x, 6, 0)                                                                                \
    F(prop_y, 7, 0)                                                                                \
    F(prop_z, 4, 1)                                                                                \
    F(prop_frame, 2, 0)

void lp_scene_pack(const struct lp_scene *s, uint32_t *first, uint32_t *second) {
    uint64_t v = 0;
    unsigned at = 0;
#define PUT(field, bits, shift)                                                                    \
    v |= (uint64_t)((s->field >> (shift)) & ((1u << (bits)) - 1u)) << at;                          \
    at += (bits);
    SCENE_FIELDS(PUT)
#undef PUT
    *first = (uint32_t)(v & 0x7FFFFFFFu) | LP_PACKET_SCENE;
    *second = (uint32_t)(v >> 31);
}

void lp_scene_unpack(struct lp_scene *s, uint32_t first, uint32_t second) {
    uint64_t v = (uint64_t)(first & 0x7FFFFFFFu) | ((uint64_t)second << 31);
    unsigned at = 0;
#define GET(field, bits, shift)                                                                    \
    s->field = (uint8_t)(((v >> at) & ((1u << (bits)) - 1u)) << (shift));                          \
    at += (bits);
    SCENE_FIELDS(GET)
#undef GET
}

/* =========================================================================
 *  Renderer
 * ========================================================================= */

struct canvas {
    uint8_t *fb;
    int ox; /* world x of the left screen edge */
};

static void px(struct canvas *c, int x, int y, int on) {
    int lx = x - c->ox;
    if (lx < 0 || lx >= LP_SCREEN_W || y < 0 || y >= LP_SCREEN_H) {
        return;
    }
    c->fb[y * LP_SCREEN_W + lx] = (uint8_t)on;
}

static void hline(struct canvas *c, int x0, int x1, int y, int on) {
    for (int x = x0; x <= x1; x++) {
        px(c, x, y, on);
    }
}

static int width(const struct lp_sprite *s) {
    int w = 0;
    while (s->rows[0][w]) {
        w++;
    }
    return w;
}

static bool solid(const struct lp_sprite *s, int w, int x, int y) {
    return x >= 0 && x < w && y >= 0 && y < s->h && s->rows[y][x] != '.';
}

/* Sprite in world coordinates, top left corner, with a dark 1 px outline. */
static void stamp(struct canvas *c, const struct lp_sprite *s, int x, int y) {
    int w = width(s);
    for (int r = -1; r <= s->h; r++) {
        for (int q = -1; q <= w; q++) {
            if (solid(s, w, q, r)) {
                px(c, x + q, y + r, s->rows[r][q] == '#');
            } else if (solid(s, w, q - 1, r) || solid(s, w, q + 1, r) || solid(s, w, q, r - 1) ||
                       solid(s, w, q, r + 1)) {
                px(c, x + q, y + r, 0);
            }
        }
    }
}

/* Dithered or solid ellipse. */
static void ellipse(struct canvas *c, int cx, int cy, int rx, int ry, int on, bool dither) {
    for (int y = -ry; y <= ry; y++) {
        for (int x = -rx; x <= rx; x++) {
            if (x * x * ry * ry + y * y * rx * rx <= rx * rx * ry * ry) {
                if (!dither || ((cx + x + cy + y) & 1)) {
                    px(c, cx + x, cy + y, on);
                }
            }
        }
    }
}

static void ring(struct canvas *c, int cx, int cy, int rx, int ry, int on) {
    for (int y = -ry; y <= ry; y++) {
        for (int x = -rx; x <= rx; x++) {
            int in = x * x * ry * ry + y * y * rx * rx <= rx * rx * ry * ry;
            int ix = iabs(x) + 1, iy = iabs(y) + 1;
            int edge = ix * ix * ry * ry + y * y * rx * rx > rx * rx * ry * ry ||
                       x * x * ry * ry + iy * iy * rx * rx > rx * rx * ry * ry;
            if (in && edge) {
                px(c, cx + x, cy + y, on);
            }
        }
    }
}

/* ---------- the pet is composed off screen from its parts ---------- */

#define PW 35
#define PH 42
#define AX 17 /* feet anchor inside the composition buffer */
#define AY 39

enum { CLEAR, LIT, DARK };

static uint8_t pet_buf[PH][PW];

static void put(int x, int y, uint8_t v) {
    if (x >= 0 && x < PW && y >= 0 && y < PH) {
        pet_buf[y][x] = v;
    }
}

static uint8_t get(int x, int y) {
    return (x >= 0 && x < PW && y >= 0 && y < PH) ? pet_buf[y][x] : CLEAR;
}

/* Add a part; where it overlaps earlier parts it gets a dark contour. */
static void part(const struct lp_sprite *s, int x, int y, bool flip) {
    int w = width(s);
    for (int r = 0; r < s->h; r++) {
        for (int q = 0; q < w; q++) {
            if (!solid(s, w, q, r)) {
                continue;
            }
            int bx = x + (flip ? w - 1 - q : q), by = y + r;
            static const int8_t n[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (int i = 0; i < 4; i++) {
                int sq = q + (flip ? -n[i][0] : n[i][0]), sr = r + n[i][1];
                if (!solid(s, w, sq, sr) && get(bx + n[i][0], by + n[i][1]) != CLEAR) {
                    put(bx + n[i][0], by + n[i][1], DARK);
                }
            }
        }
    }
    for (int r = 0; r < s->h; r++) {
        for (int q = 0; q < w; q++) {
            char ch = s->rows[r][q];
            if (ch != '.') {
                put(x + (flip ? w - 1 - q : q), y + r, ch == '#' ? LIT : DARK);
            }
        }
    }
}

/* Face details only paint over the head. */
static void decal(const struct lp_sprite *s, int x, int y, bool flip) {
    int w = width(s);
    for (int r = 0; r < s->h; r++) {
        for (int q = 0; q < w; q++) {
            char ch = s->rows[r][q];
            if (ch != '.') {
                put(x + (flip ? w - 1 - q : q), y + r, ch == '#' ? LIT : DARK);
            }
        }
    }
}

/* Lit limb with a dark contour, used for arms and legs. */
static void limb(int x0, int y0, int x1, int y1) {
    int steps = imax(iabs(x1 - x0), iabs(y1 - y0));
    for (int i = 0; i <= steps; i++) {
        int x = x0 + (steps ? (x1 - x0) * i / steps : 0);
        int y = y0 + (steps ? (y1 - y0) * i / steps : 0);
        put(x, y, LIT);
        put(x + 1, y, LIT);
    }
}

struct look_def {
    const struct lp_sprite *head, *head_back, *body, *side, *side_head;
    uint8_t side_eye_x, side_eye2_x, side_eye_y; /* eye2 = 0: true profile */
    uint8_t overlap;             /* rows the head covers the body */
    uint8_t eye_x, eye_y;        /* left eye inside the head */
    bool small_eyes;
    const struct lp_sprite *mouth, *mouth_open;
    uint8_t mouth_y;
};

static const struct look_def LOOKS[LP_SPECIES_COUNT] = {
    [LP_CAT] = {&cat_head, &cat_head_back, &cat_body, &cat_side, &cat_side_head, 5, 10, 5, 3, 5, 6,
                false, &mouth_cat, &mouth_cat_open, 11},
    [LP_CAPY] = {&capy_head, &capy_head_back, &capy_body, &capy_side, &capy_side_head, 6, 0, 3, 3,
                 4, 4, true, &mouth_capy, &mouth_capy_open, 8},
    [LP_FROG] = {&frog_head, &frog_head_back, &frog_body, &frog_side, &frog_side_head, 3, 11, 2, 3,
                 3, 1, false, &mouth_frog, &mouth_frog_open, 8},
    [LP_HAM] = {&ham_head, &ham_head_back, &ham_body, &ham_side, &ham_side_head, 5, 10, 4, 3, 5, 5,
                false, &mouth_ham, &mouth_ham_open, 10},
    [LP_BANANA] = {&ban_body, &ban_body_back, NULL, NULL, NULL, 0, 0, 0, 0, 6, 4, true,
                   &mouth_smile, &mouth_open, 8},
    [LP_TAMA] = {&tama_body, &tama_body, NULL, NULL, NULL, 0, 0, 0, 0, 4, 5, false, &mouth_smile,
                 &mouth_open, 10},
};

enum eyes { E_OPEN, E_BLINK, E_HAPPY, E_SHUT, E_WIDE, E_WORRY };

static enum eyes expression(const struct lp_scene *s, uint32_t clock) {
    switch (s->action) {
    case LP_SLEEP:
    case LP_YAWN:
        return E_SHUT;
    case LP_WAKE:
        return s->t < 5 ? E_SHUT : E_WIDE;
    case LP_HAPPY:
    case LP_DANCE:
        return E_HAPPY;
    case LP_EAT:
        return E_HAPPY;
    case LP_GROOM:
        return E_SHUT;
    case LP_SPECIAL:
        if (s->species == LP_CAPY) {
            return E_SHUT;
        }
        if (s->species == LP_TAMA || s->species == LP_BANANA) {
            return E_HAPPY;
        }
        break;
    case LP_POUNCE:
        return E_WIDE;
    default:
        break;
    }
    if (s->emote == LP_BANG) {
        return E_WIDE;
    }
    if (s->emote == LP_SWEAT || s->emote == LP_BATTERY) {
        return E_WORRY;
    }
    if (s->emote == LP_HEART) {
        return E_HAPPY;
    }
    return (clock % 31 < 2 || clock % 83 < 2) ? E_BLINK : E_OPEN;
}

static bool mouth_is_open(const struct lp_scene *s, uint32_t clock) {
    switch (s->action) {
    case LP_YAWN:
    case LP_POUNCE:
        return true;
    case LP_EAT:
        return (clock & 2) != 0;
    case LP_SPECIAL:
        return s->species == LP_FROG && (s->t % 16) > 9;
    case LP_HAPPY:
    case LP_DANCE:
        return s->species == LP_BANANA || s->species == LP_TAMA || s->species == LP_FROG;
    default:
        return false;
    }
}

static void eye(const struct look_def *d, enum eyes e, int x, int y, bool right_eye) {
    const struct lp_sprite *sp;
    if (d->small_eyes) {
        sp = e == E_HAPPY   ? &eye_small_happy
             : e == E_BLINK ? &eye_small_blink
             : e == E_SHUT  ? &eye_small_lazy
             : e == E_WORRY ? &eye_small_lazy
                            : &eye_small;
    } else {
        sp = e == E_HAPPY   ? &eye_happy
             : e == E_BLINK ? &eye_blink
             : e == E_SHUT  ? &eye_shut
             : e == E_WORRY ? &eye_worry
                            : &eye_open;
        if (e == E_WIDE) {
            decal(&eye_wide, x, y, right_eye);
            return;
        }
    }
    decal(sp, x, y, e == E_WORRY && right_eye);
}

/* Eyes and mouth on a head whose top left corner is (hx, hy). */
static void face(const struct lp_scene *s, const struct look_def *d, uint32_t clock, int hx, int hy,
                 int turn) {
    enum eyes e = expression(s, clock);
    int ew = d->small_eyes ? 3 : 4;
    int w = width(d->head);
    int lx = 0, ly = 0, cross = 0;

    switch (s->look) {
    case LP_LOOK_LEFT:
        lx = -1;
        break;
    case LP_LOOK_RIGHT:
        lx = 1;
        break;
    case LP_LOOK_UP:
        ly = -1;
        break;
    case LP_LOOK_DOWN:
        ly = 1;
        break;
    case LP_LOOK_CROSS:
        cross = 1;
        ly = -1;
        break;
    default:
        break;
    }

    int left = hx + d->eye_x, right = hx + w - d->eye_x - ew;
    eye(d, e, left + lx + cross + turn, hy + d->eye_y + ly, false);
    eye(d, e, right + lx - cross + turn, hy + d->eye_y + ly, true);

    const struct lp_sprite *m = mouth_is_open(s, clock) ? d->mouth_open : d->mouth;
    int mx = hx + (w - width(m)) / 2;
    decal(m, mx + turn, hy + d->mouth_y, false);
}

static const struct lp_sprite *cat_tail(uint32_t clock, int speed) {
    static const struct lp_sprite *const sway[4] = {&cat_tail_a, &cat_tail_b, &cat_tail_c,
                                                    &cat_tail_b};
    return sway[(clock / (uint32_t)speed) & 3];
}

static void tail_behind(const struct lp_scene *s, uint32_t clock) {
    if (s->species != LP_CAT) {
        return;
    }
    int speed = (s->action == LP_IDLE || s->action == LP_SIT) ? 5 : 2;
    part(cat_tail(clock, speed), AX + 6, AY - 9, false);
}

/* Extras sitting on top of the head. */
static void topping(const struct lp_scene *s, uint32_t clock, int cx, int head_y) {
    if (s->species == LP_CAPY) {
        int bob = (s->action == LP_WALK || s->action == LP_RUN) ? (s->t >> 1) & 1 : 0;
        part(&capy_orange, cx - 3, head_y - 3 - bob, false);
    } else if (s->species == LP_TAMA) {
        const struct lp_sprite *sprout = ((clock / 6) & 1) ? &tama_sprout_a : &tama_sprout_b;
        if (sprout == &tama_sprout_a) {
            part(&tama_sprout_a, cx - 4, head_y - 5, false);
            part(&tama_sprout_a, cx, head_y - 5, true);
        } else {
            part(&tama_sprout_b, cx - 4, head_y - 5, false);
        }
    }
}

/* Fruit and blob have no separate body: one shape, stick arms, little feet. */
static void compose_oneshape(const struct lp_scene *s, const struct look_def *d, uint32_t clock,
                             bool back, int turn) {
    bool banana = s->species == LP_BANANA;
    int h = d->head->h, w = width(d->head);
    int hx = AX - w / 2, hy = AY - h - (banana ? 1 : 0);
    int phase = (s->t >> 1) & 3;
    bool moving = s->action == LP_WALK || s->action == LP_RUN;
    int lift_l = moving && phase == 1 ? 2 : 0, lift_r = moving && phase == 3 ? 2 : 0;

    if (banana) {
        limb(AX - 3, AY - 4, AX - 4, AY - lift_l);
        limb(AX + 2, AY - 4, AX + 3, AY - lift_r);
        limb(AX - 6, AY - lift_l, AX - 4, AY - lift_l);
        limb(AX + 3, AY - lift_r, AX + 5, AY - lift_r);
    } else {
        part(&nub, AX - 8, AY - 2 - lift_l, false);
        part(&nub, AX + 5, AY - 2 - lift_r, false);
    }

    bool cheer = s->action == LP_HAPPY || s->action == LP_DANCE || s->action == LP_SPECIAL;
    const struct lp_sprite *shape = back ? d->head_back : d->head;
    if (banana && !back && ((cheer && (s->t & 2)) || s->action == LP_SWIPE)) {
        shape = &ban_body_up; /* waving the peel */
    }
    part(shape, hx, hy, false);
    topping(s, clock, AX, hy);
    if (!banana) {
        if (s->action != LP_TAP) {
            bool groom = s->action == LP_GROOM || s->action == LP_EAT;
            int swing = moving ? (phase == 1 ? -2 : phase == 3 ? 2 : 0) : 0;
            int ly = cheer ? ((s->t & 2) ? -6 : -2) : groom ? 0 : 3 + swing;
            int ry = cheer ? ((s->t & 2) ? -2 : -6) : groom ? -((int)(clock & 2)) : 3 - swing;
            part(&nub, AX - 12, AY - 7 + ly, false);
            part(&nub, AX + 9, AY - 7 + ry, false);
        }
        decal(&tama_shine, hx + 4, hy + 3, false);
        decal(&blush, hx + 2, hy + 10, false);
        decal(&blush, hx + w - 5, hy + 10, false);
    }

    if (!back) {
        face(s, d, clock, hx, hy, turn);
    }
}

static void compose_front(const struct lp_scene *s, const struct look_def *d, uint32_t clock) {
    int body_y = AY - d->body->h + 1;
    int hx = AX - width(d->head) / 2;
    int hy = body_y + d->overlap - d->head->h;
    bool moving = s->action == LP_WALK || s->action == LP_RUN;
    int phase = (s->t >> (s->action == LP_RUN ? 0 : 1)) & 3;
    const struct lp_sprite *foot = s->species == LP_FROG ? &paw_frog : &paw;

    if (s->facing != LP_UP) {
        tail_behind(s, clock);
    }
    part(d->body, AX - width(d->body) / 2, body_y, false);

    int left = AX - (s->species == LP_FROG ? 10 : 8), right = AX + (s->species == LP_FROG ? 5 : 4);
    int ly = AY - 2, ry = AY - 2;
    if (moving && phase == 1) {
        ly -= 2;
    } else if (moving && phase == 3) {
        ry -= 2;
    }
    if (s->species == LP_HAM && !moving && s->action != LP_TAP) { /* paws held up to the chest */
        int nibble = s->action == LP_EAT ? (int)(clock & 2) / 2 + 2 : 0;
        part(&nub, AX - 5, AY - 5 - nibble, false);
        part(&nub, AX + 2, AY - 5 - nibble, false);
    }
    if (s->action != LP_TAP) { /* typing paws are drawn on the keyboard */
        part(foot, left, ly, false);
        part(foot, right, ry, false);
    }

    bool back = s->facing == LP_UP;
    part(back ? d->head_back : d->head, hx, hy, false);
    topping(s, clock, AX, hy);

    if (back) {
        if (s->species == LP_CAT) {
            part(cat_tail(clock, 3), AX + 6, AY - 10, false);
        } else if (s->species == LP_HAM) {
            part(&ham_tail, AX - 2 + (int)((clock / 3) & 1), AY - 4, false);
        }
        return;
    }
    face(s, d, clock, hx, hy, 0);

    if (s->action == LP_GROOM) { /* licking a paw */
        part(foot, AX + 3, AY - 10 + (int)((clock >> 1) & 1) * 2, false);
    } else if (s->action == LP_SWIPE) {
        part(foot, AX + 7, AY - 10, false);
    } else if ((s->action == LP_DANCE) || (s->action == LP_HAPPY && s->species != LP_CAPY)) {
        bool a = (s->t & 4) != 0;
        part(foot, AX - 13, AY - (a ? 13 : 8), false);
        part(foot, AX + 9, AY - (a ? 8 : 13), false);
    }
}

static void small_eye(enum eyes e, int x, int y) {
    const struct lp_sprite *sp = e == E_HAPPY   ? &eye_small_happy
                                 : e == E_BLINK ? &eye_small_blink
                                 : e == E_SHUT  ? &eye_small_lazy
                                 : e == E_WORRY ? &eye_small_lazy
                                                : &eye_small;
    decal(sp, x, y, false);
}

/* Side view, facing right (mirrored while blitting when facing left). */
static void compose_side(const struct lp_scene *s, const struct look_def *d, uint32_t clock) {
    bool moving = s->action == LP_WALK || s->action == LP_RUN || s->action == LP_SPECIAL;
    int phase = moving ? (s->t >> (s->action == LP_WALK ? 1 : 0)) & 3 : 1;
    bool stretched = s->action == LP_POUNCE || s->action == LP_JUMP || s->z > 3;
    int body_x = AX - 13;
    int body_y = AY - 2 - d->side->h;

    if (s->species == LP_CAT) {
        part(cat_tail(clock, 2), body_x - 4, body_y - 5, true);
    } else if (s->species == LP_HAM) {
        part(&ham_tail, body_x - 2, body_y + 3, false);
    }

    static const int8_t step_x[4] = {2, 0, -2, 0};
    static const int8_t step_y[4] = {0, 0, 0, -2};
    static const int8_t leg_x[4] = {1, 4, 9, 12};
    for (int i = 0; i < 4; i++) {
        int p = (phase + (i & 1) * 2) & 3;
        int dx = moving ? step_x[p] : 0, dy = moving ? step_y[p] : 0;
        if (stretched) {
            dx = i < 2 ? -3 : 3;
            dy = -1;
        }
        part(&leg, body_x + leg_x[i] + dx, AY - 3 + dy, false);
    }
    part(d->side, body_x, body_y, false);

    int w = width(d->side_head);
    int hx = AX + 11 - w + (s->species == LP_CAPY ? 2 : 0);
    int hy = AY - 3 - d->side_head->h;
    if (moving) {
        hy += (phase & 1);
    }
    part(d->side_head, hx, hy, false);
    topping(s, clock, hx + w / 2 - (s->species == LP_CAPY ? 2 : 0), hy);

    enum eyes e = expression(s, clock);
    int look = s->look == LP_LOOK_UP ? -1 : s->look == LP_LOOK_DOWN ? 1 : 0;
    small_eye(e, hx + d->side_eye_x, hy + d->side_eye_y + look);
    if (d->side_eye2_x) {
        small_eye(e, hx + d->side_eye2_x, hy + d->side_eye_y + look);
    }

    bool open = mouth_is_open(s, clock);
    switch (s->species) {
    case LP_CAT:
    case LP_HAM: {
        int my = hy + 8;
        put(hx + 9, my, DARK);
        put(hx + 10, my, DARK);
        put(hx + 8, my + 1, DARK);
        put(hx + 11, my + 1, DARK);
        if (open) {
            put(hx + 9, my + 2, DARK);
            put(hx + 10, my + 2, DARK);
        }
        break;
    }
    case LP_FROG:
        for (int i = 4; i <= 15; i++) {
            put(hx + i, hy + 7 - (i == 4 || i == 15), DARK);
            if (open && i > 6 && i < 14) {
                put(hx + i, hy + 8, DARK);
            }
        }
        break;
    case LP_CAPY: /* blunt snout: nostril and a long mouth */
        put(hx + 13, hy + 4, DARK);
        put(hx + 14, hy + 4, DARK);
        put(hx + 13, hy + 5, DARK);
        for (int i = 10; i <= 15; i++) {
            put(hx + i, hy + 8, DARK);
            if (open) {
                put(hx + i, hy + 9, DARK);
            }
        }
        break;
    default:
        break;
    }

    if (s->action == LP_SWIPE) {
        part(s->species == LP_FROG ? &paw_frog : &paw, AX + 9 + (s->t & 1), AY - 7, false);
    }
}

static void compose_sleep(const struct lp_scene *s, const struct look_def *d, uint32_t clock) {
    int breath = (int)((clock / 9) & 1);

    if (s->species == LP_BANANA) { /* tucked back into its peel */
        int hy = AY - ban_sleep.h + 1 - breath;
        part(&ban_sleep, AX - 11, hy, false);
        decal(&eye_shut, AX - 5, hy + 3, false);
        decal(&eye_shut, AX + 2, hy + 3, false);
        return;
    }
    if (s->species == LP_TAMA) { /* a blob melts into a puddle */
        part(&tama_body, AX - 10, AY - tama_body.h + 1, false);
        struct lp_scene shut = *s;
        shut.look = LP_AHEAD;
        face(&shut, d, clock, AX - 10, AY - tama_body.h + 1, 0);
        return;
    }

    part(d->side, AX - 2, AY - d->side->h + 1 - breath, false);
    int hx = AX - width(d->head) / 2 - 4;
    int hy = AY - d->head->h + 1;
    part(d->head, hx, hy, false);
    if (s->species == LP_CAPY) {
        part(&capy_orange, hx + 8, hy - 3, false);
    }
    struct lp_scene shut = *s;
    shut.look = LP_AHEAD;
    face(&shut, d, clock, hx, hy, 0);

    if (s->species == LP_CAT) { /* tail curled around the front */
        limb(AX + 4, AY, AX + 11, AY);
        limb(AX + 11, AY, AX + 13, AY - 3);
    } else {
        part(s->species == LP_FROG ? &paw_frog : &paw, AX + 5, AY - 2, false);
    }
}

static void compose(const struct lp_scene *s, uint32_t clock) {
    for (int y = 0; y < PH; y++) {
        for (int x = 0; x < PW; x++) {
            pet_buf[y][x] = CLEAR;
        }
    }

    const struct look_def *d = &LOOKS[s->species];
    bool side = (s->facing == LP_LEFT || s->facing == LP_RIGHT) &&
                (s->action == LP_WALK || s->action == LP_RUN || s->action == LP_JUMP ||
                 s->action == LP_POUNCE || s->action == LP_SWIPE ||
                 (s->action == LP_SPECIAL && s->species == LP_HAM));

    if (s->action == LP_SLEEP) {
        compose_sleep(s, d, clock);
    } else if (d->body == NULL) {
        bool back = s->facing == LP_UP && !side;
        compose_oneshape(s, d, clock, back, side ? 3 : 0);
    } else if (side) {
        compose_side(s, d, clock);
    } else {
        compose_front(s, d, clock);
    }
}

/*
 * Copy the composed pet to the screen. squash > 0 removes rows near the belly
 * (landing, exhaling), squash < 0 repeats one (take off, stretching).
 */
static void blit_pet(struct canvas *c, int x, int y, bool mirror, int squash, int clip_y) {
    static uint8_t out[PH + 4][PW];
    const int belly = AY - 3;

    for (int oy = 0; oy < PH + 4; oy++) {
        int row = oy - 4; /* four spare rows for stretching upwards */
        int src = row;
        if (row <= belly) {
            if (squash > 0) {
                src = row - squash;
            } else if (row > belly + squash) {
                src = belly;
            } else {
                src = row - squash;
            }
        }
        for (int ox = 0; ox < PW; ox++) {
            out[oy][ox] = get(mirror ? 2 * AX - ox : ox, src);
        }
    }

    for (int oy = -1; oy <= PH + 4; oy++) {
        int wy = y - AY - 4 + oy;
        if (wy >= clip_y) {
            break;
        }
        for (int ox = -1; ox <= PW; ox++) {
#define AT(i, j) (((i) >= 0 && (i) < PW && (j) >= 0 && (j) < PH + 4) ? out[j][i] : CLEAR)
            uint8_t v = AT(ox, oy);
            if (v != CLEAR) {
                px(c, x - AX + ox, wy, v == LIT);
            } else if (AT(ox - 1, oy) || AT(ox + 1, oy) || AT(ox, oy - 1) || AT(ox, oy + 1)) {
                px(c, x - AX + ox, wy, 0);
            }
#undef AT
        }
    }
}

/* ---------- scenery and toys ---------- */

static void scenery(struct canvas *c, uint32_t clock) {
    static const uint8_t tufts[][2] = {{2, 14},  {21, 33}, {5, 78},  {23, 96},  {3, 121},
                                       {38, 22}, {55, 47}, {35, 68}, {53, 88},  {40, 124}};
    static const uint8_t flowers[][2] = {{26, 8}, {10, 102}, {45, 40}, {58, 108}};
    static const uint8_t pebbles[][2] = {{14, 68}, {27, 112}, {36, 92}, {57, 16}};

    for (unsigned i = 0; i < sizeof(tufts) / sizeof(tufts[0]); i++) {
        bool sway = ((clock / 9 + i * 3) % 7) < 2;
        stamp(c, sway ? &tuft_b : &tuft_a, tufts[i][0], tufts[i][1]);
    }
    for (unsigned i = 0; i < sizeof(flowers) / sizeof(flowers[0]); i++) {
        stamp(c, &flower, flowers[i][0], flowers[i][1]);
    }
    for (unsigned i = 0; i < sizeof(pebbles) / sizeof(pebbles[0]); i++) {
        stamp(c, &pebble, pebbles[i][0], pebbles[i][1]);
    }
}

/* Unit circle in 16 steps, scaled by 64. */
static const int8_t COS16[16] = {64, 59, 45, 24, 0, -24, -45, -59, -64, -59, -45, -24, 0, 24, 45, 59};
static int circ_x(int a, int r) { return COS16[a & 15] * r / 64; }
static int circ_y(int a, int r) { return COS16[(a + 12) & 15] * r / 64; }

static void toy_back(struct canvas *c, const struct lp_scene *s, uint32_t clock, int x, int y) {
    bool active = s->action == LP_SPECIAL;
    switch (s->species) {
    case LP_CAT:
        stamp(c, &box_back, x - 11, y - 8);
        break;
    case LP_CAPY:
        ellipse(c, x, y - 5, 13, 4, 1, false); /* rim */
        ellipse(c, x, y - 5, 11, 3, 0, false); /* water */
        break;
    case LP_FROG: {
        ellipse(c, x, y, 14, 6, 1, true);
        ring(c, x, y, 14, 6, 1);
        for (int i = 0; i < 10; i++) { /* the wedge cut out of the leaf */
            hline(c, x + 2 + i, x + 14, y - i * 2 / 3, 0);
            hline(c, x + 2 + i, x + 14, y - 1 - i * 2 / 3, 0);
            px(c, x + 2 + i, y - 1 - i * 2 / 3, 1);
            if (i < 9) {
                px(c, x + 3 + i, y + i / 5, 1);
            }
        }
        static const int8_t ripple[][2] = {{-15, -10}, {9, -12}, {-13, 9}, {6, 10}, {-3, 12}};
        for (int i = 0; i < 5; i++) {
            int drift = (int)(((clock / 5) + (uint32_t)i) & 1) * 2;
            hline(c, x + ripple[i][0] + drift, x + ripple[i][0] + drift + 4, y + ripple[i][1], 1);
        }
        stamp(c, &flower, x - 15, y - 1); /* a water lily */
        if (active) {
            int r = (int)(s->t % 8);
            ring(c, x, y + 1, 10 + r / 2, 4 + r / 2, 1);
        }
        break;
    }
    case LP_HAM: {
        int cy = y - 12;
        int spin = active ? (int)(s->t * (s->facing == LP_LEFT ? -1 : 1)) : 0;
        for (int i = 0; i < 4; i++) {
            int a = spin + i * 4;
            for (int r = 3; r <= 13; r += 2) {
                px(c, x + circ_x(a, r), cy + circ_y(a, r), 1);
            }
        }
        ring(c, x, cy, 15, 15, 1);
        ring(c, x, cy, 14, 14, 1);
        for (int i = 0; i <= 8; i++) {
            px(c, x - i, cy + i * 2, 1);
            px(c, x + i, cy + i * 2, 1);
        }
        hline(c, x - 10, x + 10, y + 5, 1);
        break;
    }
    case LP_BANANA: {
        stamp(c, &disco, x - 4, 0);
        for (int i = 0; i < 5; i++) {
            if (((clock + (uint32_t)i * 3) % 9) < (active ? 6u : 2u)) {
                int a = (int)(clock / 3) + i * 3;
                int sx = x + circ_x(a, 13), sy = 10 + circ_y(a, 8);
                px(c, sx, sy, 1);
                if (active) {
                    px(c, sx - 1, sy, 1);
                    px(c, sx + 1, sy, 1);
                    px(c, sx, sy - 1, 1);
                    px(c, sx, sy + 1, 1);
                }
            }
        }
        int beat = active ? (int)((clock / 3) & 1) : 0;
        for (int row = 0; row < 3; row++) { /* a checkered dance floor in perspective */
            int half = 11 + row * 2, fy = y - 4 + row * 4;
            for (int dx = -half; dx < half; dx++) {
                int tile = (dx + half) * 4 / (half * 2);
                bool lit = ((tile + row + beat) & 1) == 0;
                for (int dy = 0; dy < 4; dy++) {
                    if (lit && ((dx + dy) & 1) == 0) {
                        px(c, x + dx, fy + dy, 1);
                    }
                }
            }
            px(c, x - half - 1, fy, 1);
            px(c, x - half - 1, fy + 2, 1);
            px(c, x + half, fy, 1);
            px(c, x + half, fy + 2, 1);
        }
        hline(c, x - 11, x + 10, y - 5, 1);
        hline(c, x - 16, x + 15, y + 8, 1);
        break;
    }
    case LP_TAMA: {
        bool dip = active && s->z < 2;
        for (int dx = -10; dx <= 10; dx++) { /* the mat sags under the blob */
            int sag = dip ? (10 - iabs(dx)) / 3 : 0;
            px(c, x + dx, y + 1 + sag, 1);
            px(c, x + dx, y + 2 + sag, 1);
        }
        for (int i = 0; i < 4; i++) { /* springs to the frame, then splayed legs */
            px(c, x - 11 - i, y + 1 + (i & 1), 1);
            px(c, x + 11 + i, y + 1 + (i & 1), 1);
        }
        for (int i = 0; i < 7; i++) {
            px(c, x - 12 - i / 3, y + 3 + i, 1);
            px(c, x + 12 + i / 3, y + 3 + i, 1);
            px(c, x - 6 - i / 3, y + 4 + i, i < 5);
            px(c, x + 6 + i / 3, y + 4 + i, i < 5);
        }
        break;
    }
    default:
        break;
    }
}

static void toy_front(struct canvas *c, const struct lp_scene *s, uint32_t clock, int x, int y,
                      bool occupied) {
    switch (s->species) {
    case LP_CAT:
        stamp(c, &box_front, x - 11, y - 6);
        break;
    case LP_CAPY: {
        /* water surface, rocks in front, a rubber duck and steam */
        if (occupied) {
            for (int dx = -12; dx <= 12; dx++) {
                int wave = (int)(((uint32_t)(dx + 16) + clock / 2) % 6);
                px(c, x + dx, y - 5 + (wave < 3 ? 0 : 1), 1);
                px(c, x + dx, y - 3 + (wave < 3 ? 1 : 0), 0);
            }
        }
        for (int dy = -4; dy <= 8; dy++) { /* the staves of a wooden tub */
            int half = dy < 5 ? 13 : 13 - (dy - 4) / 2;
            if (dy >= 0) {
                hline(c, x - half, x + half, y + dy, 0);
                px(c, x - half, y + dy, 1);
                px(c, x + half, y + dy, 1);
                for (int plank = -8; plank <= 8; plank += 5) {
                    px(c, x + plank, y + dy, 1);
                }
            }
        }
        for (int dx = -13; dx <= 13; dx++) {
            int sag = 3 - (dx * dx) / 48; /* rim, upper and lower hoop */
            px(c, x + dx, y - 5 + sag, 1);
            px(c, x + dx, y - 4 + sag, 1);
            px(c, x + dx, y + 1 + sag / 2, 1);
            if (iabs(dx) <= 11) {
                px(c, x + dx, y + 8, 1);
            }
        }
        stamp(c, &duck, x + 6, y - 9 + (int)((clock / 6) & 1));
        for (int i = 0; i < 3; i++) {
            int life = (int)((clock + (uint32_t)i * 9) % 27);
            int sx = x - 13 + i * 12 + (((life / 4) & 1) ? 1 : 0);
            int sy = y - 10 - life;
            if (life < 22) {
                px(c, sx, sy, 1);
                px(c, sx + 1, sy - 1, 1);
                px(c, sx + 1, sy - 2, 1);
                px(c, sx, sy - 3, 1);
            }
        }
        break;
    }
    case LP_FROG:
        if (occupied && (s->t % 16) > 9) { /* croaking: the throat balloons */
            int r = 2 + (int)(s->t % 16) - 10;
            r = imin(r, 5);
            ellipse(c, x, y - 4, r + 3, r, 0, false);
            ellipse(c, x, y - 4, r + 2, r - 1, 1, false);
        }
        break;
    case LP_HAM:
        ellipse(c, x, y - 12, 1, 1, 1, false);
        break;
    default:
        break;
    }
}

static const struct lp_sprite *snack_for(uint8_t species) {
    static const struct lp_sprite *const snacks[LP_SPECIES_COUNT] = {
        &snack_fish, &snack_melon, &snack_worm, &snack_seed, &snack_cherry, &snack_candy};
    return snacks[species];
}

static void draw_prop(struct canvas *c, const struct lp_scene *s, uint32_t clock) {
    int x = s->prop_x, y = s->prop_y, z = s->prop_z;
    switch (s->prop) {
    case LP_BALL: {
        static const struct lp_sprite *const roll[4] = {&ball_a, &ball_b, &ball_c, &ball_b};
        ellipse(c, x, y, 3, 1, 1, true);
        stamp(c, roll[s->prop_frame & 3], x - 3, y - 7);
        break;
    }
    case LP_CRITTER: {
        bool flap = (clock & 1) != 0;
        px(c, x, y, 1); /* its shadow */
        if (s->species == LP_FROG) {
            stamp(c, flap ? &fly_a : &fly_b, x - 2, y - z - 4);
        } else {
            stamp(c, flap ? &butterfly_a : &butterfly_b, x - 4, y - z - 6);
        }
        break;
    }
    case LP_SNACK: {
        const struct lp_sprite *sn = snack_for(s->species);
        int w = width(sn);
        ellipse(c, x, y + 1, imax(2, 5 - z / 8), 1, 1, true);
        stamp(c, sn, x - w / 2, y - sn->h + 1 - z);
        /* every bite takes a chunk off the right side */
        for (int r = -1; r <= sn->h; r++) {
            for (int q = w - (w * s->prop_frame) / 3; q <= w; q++) {
                int notch = (r & 2) ? 1 : 0;
                px(c, x - w / 2 + q - notch, y - sn->h + 1 - z + r, 0);
            }
        }
        break;
    }
    default:
        break;
    }
}

static void bongo_keyboard(struct canvas *c, const struct lp_scene *s, int x, int y) {
    stamp(c, &keyboard, x - 12, y + 1);

    const struct lp_sprite *p = (s->species == LP_BANANA || s->species == LP_TAMA) ? &nub : &paw;
    if (s->species == LP_FROG) {
        p = &paw_frog;
    }
    for (int i = 0; i < 2; i++) {
        bool hit = (s->paws & (1 << i)) != 0;
        int side = i ? 1 : -1;
        int hand_x = x + side * (hit ? 6 : 11) - 2;
        int hand_y = hit ? y + 1 : y - 9;
        /* the arm from the shoulder to the paw */
        for (int k = 0; k <= 6; k++) {
            int ax = x + side * 5 + (hand_x + 2 - x - side * 5) * k / 6;
            int ay = y - 5 + (hand_y + 2 - y + 5) * k / 6;
            px(c, ax, ay - 1, 0);
            px(c, ax, ay, 1);
            px(c, ax + 1, ay, 1);
            px(c, ax, ay + 1, 1);
            px(c, ax, ay + 2, 0);
        }
        stamp(c, p, hand_x, hand_y);
        if (hit) { /* impact sparks */
            int ex = hand_x + 2 + side * 6;
            px(c, ex, y, 1);
            px(c, ex + side, y - 1, 1);
            px(c, ex - side, y - 3, 1);
            px(c, ex - side, y - 4, 1);
            px(c, ex + side, y + 3, 1);
            px(c, ex + side * 2, y + 3, 1);
        }
    }
}

static void zed(struct canvas *c, int x, int y, int n) {
    for (int i = 0; i < n; i++) {
        px(c, x + i, y, 1);
        px(c, x + i, y + n - 1, 1);
        px(c, x + n - 1 - i, y + i, 1);
    }
}

static void sleeping_extras(struct canvas *c, const struct lp_scene *s, uint32_t clock) {
    int x = s->x, y = s->y;
    for (int i = 0; i < 3; i++) {
        int p = (int)((clock / 2 + (uint32_t)i * 8) % 24);
        zed(c, x + 4 + p / 4 + (p / 6 & 1), y - 19 - p, p < 8 ? 3 : p < 16 ? 4 : 5);
    }
    if ((clock % 170) > 100) { /* dreaming of food */
        const struct lp_sprite *sn = snack_for(s->species);
        int bx = x - 7, by = y - 58;
        ellipse(c, bx, by + 6, 9, 9, 1, false);
        ellipse(c, bx, by + 6, 8, 8, 0, false);
        stamp(c, sn, bx - width(sn) / 2, by + 6 - sn->h / 2);
        ellipse(c, bx + 1, by + 19, 2, 2, 1, false);
        ellipse(c, bx + 4, by + 25, 1, 1, 1, false);
    }
}

static void draw_emote(struct canvas *c, const struct lp_scene *s, uint32_t clock) {
    static const struct lp_sprite *const icons[8] = {
        NULL,      &ico_heart, &ico_bang, &ico_quest, &ico_note,
        &ico_sweat, &ico_bolt,  &ico_batt};
    const struct lp_sprite *icon = icons[s->emote & 7];
    if (icon == NULL) {
        return;
    }
    int bob = (int)((clock / 3) & 1);
    int w = width(icon);
    /* top corner on the screen edge side of the head */
    int local = s->x % LP_SCREEN_W;
    int x = local > 16 ? s->x - 9 - w : s->x + 9;
    x = iclamp(x, (s->x / LP_SCREEN_W) * LP_SCREEN_W + 1,
               (s->x / LP_SCREEN_W) * LP_SCREEN_W + LP_SCREEN_W - w - 1);
    int y = s->y - s->z - 29 - bob;
    y = imax(1, y);
    stamp(c, icon, x, y);
}

/* ---------- cosmetic memory ---------- */

enum { P_NONE, P_DUST, P_CRUMB, P_NOTE, P_SPARK };

static void particle(struct lp_fx *fx, uint8_t kind, int x, int y, int vx, int vy, int ttl) {
    struct lp_particle *p = &fx->parts[fx->next_part];
    fx->next_part = (uint8_t)((fx->next_part + 1) % (sizeof(fx->parts) / sizeof(fx->parts[0])));
    p->kind = kind;
    p->x = (int16_t)x;
    p->y = (int16_t)y;
    p->vx = (int8_t)vx;
    p->vy = (int8_t)vy;
    p->ttl = (uint8_t)ttl;
}

void lp_fx_step(struct lp_fx *fx, const struct lp_scene *s) {
    fx->clock++;
    if (!fx->primed) {
        fx->primed = true;
        fx->prev = *s;
        fx->print_x = s->x;
        fx->print_y = s->y;
    }

    for (unsigned i = 0; i < sizeof(fx->prints) / sizeof(fx->prints[0]); i++) {
        if (fx->prints[i].ttl) {
            fx->prints[i].ttl--;
        }
    }
    for (unsigned i = 0; i < sizeof(fx->parts) / sizeof(fx->parts[0]); i++) {
        struct lp_particle *p = &fx->parts[i];
        if (p->ttl) {
            p->ttl--;
            p->x = (int16_t)(p->x + p->vx);
            p->y = (int16_t)(p->y + p->vy);
            if (p->kind == P_CRUMB) {
                p->vy++;
            }
        }
    }
    if (fx->land) {
        fx->land--;
    }

    bool moving = s->action == LP_WALK || s->action == LP_RUN;
    int dx = s->x - fx->print_x, dy = s->y - fx->print_y;
    if (moving && s->z == 0 && dx * dx + dy * dy >= 36) {
        int side = (fx->foot ^= 1) ? 2 : -2;
        bool vertical = iabs(dy) > iabs(dx);
        fx->prints[fx->next_print].x = (uint8_t)iclamp(s->x + (vertical ? side : 0), 0, 63);
        fx->prints[fx->next_print].y = (uint8_t)iclamp(s->y + (vertical ? 0 : side / 2), 0, 127);
        fx->prints[fx->next_print].ttl = 36;
        fx->next_print = (uint8_t)((fx->next_print + 1) %
                                   (sizeof(fx->prints) / sizeof(fx->prints[0])));
        fx->print_x = s->x;
        fx->print_y = s->y;
    }

    if (s->action == LP_RUN && (fx->clock & 1)) { /* dust kicked up behind */
        int bx = s->facing == LP_LEFT ? 9 : s->facing == LP_RIGHT ? -9 : (fx->clock & 2 ? 5 : -5);
        int by = s->facing == LP_UP ? 2 : s->facing == LP_DOWN ? -10 : -1;
        particle(fx, P_DUST, s->x + bx, s->y + by, bx > 0 ? 1 : -1, -1, 4);
    }
    if (fx->prev.z > 2 && s->z == 0) { /* touch down */
        fx->land = 2;
        for (int i = -1; i <= 1; i += 2) {
            particle(fx, P_DUST, s->x + i * 8, s->y, i * 2, 0, 4);
            particle(fx, P_DUST, s->x + i * 11, s->y - 2, i, -1, 3);
        }
    }
    if (s->action == LP_EAT && (fx->clock % 3) == 0) {
        particle(fx, P_CRUMB, s->x + ((fx->clock & 4) ? 6 : -6), s->y - 5,
                 (fx->clock & 4) ? 1 : -1, -2, 6);
    }
    if (s->action == LP_DANCE && (fx->clock % 5) == 0) {
        int left = (s->x / LP_SCREEN_W) * LP_SCREEN_W;
        int x = s->x + ((fx->clock % 10) ? 10 : -15);
        particle(fx, P_NOTE, iclamp(x, left + 1, left + LP_SCREEN_W - 7), s->y - 20, 0, -2, 9);
    }
    bool appeared = s->prop != fx->prev.prop && s->prop == LP_BALL;
    bool vanished = s->prop != fx->prev.prop && fx->prev.prop != LP_NO_PROP;
    if (appeared || vanished || s->species != fx->prev.species) {
        int x = appeared ? s->prop_x : vanished ? fx->prev.prop_x : s->x;
        int y = appeared ? s->prop_y : vanished ? fx->prev.prop_y - fx->prev.prop_z : s->y - 12;
        int r = s->species != fx->prev.species ? 9 : 2;
        for (int i = 0; i < 6; i++) {
            int a = i * 16 / 6;
            particle(fx, P_SPARK, x + circ_x(a, r), y - 3 + circ_y(a, r), circ_x(a, 2),
                     circ_y(a, 2), 5);
        }
    }
    fx->prev = *s;
}

static void draw_fx(struct canvas *c, const struct lp_fx *fx) {
    for (unsigned i = 0; i < sizeof(fx->parts) / sizeof(fx->parts[0]); i++) {
        const struct lp_particle *p = &fx->parts[i];
        if (!p->ttl) {
            continue;
        }
        switch (p->kind) {
        case P_DUST:
            px(c, p->x, p->y, 1);
            px(c, p->x + 1, p->y, 1);
            if (p->ttl > 2) {
                px(c, p->x, p->y - 1, 1);
            }
            break;
        case P_CRUMB:
            px(c, p->x, p->y, 1);
            break;
        case P_NOTE:
            stamp(c, &ico_note, p->x, p->y);
            break;
        case P_SPARK:
            px(c, p->x, p->y, 1);
            if (p->ttl & 1) {
                px(c, p->x - 1, p->y, 1);
                px(c, p->x + 1, p->y, 1);
                px(c, p->x, p->y - 1, 1);
                px(c, p->x, p->y + 1, 1);
            }
            break;
        default:
            break;
        }
    }
}

void lp_render(uint8_t *fb, const struct lp_scene *scene, const struct lp_fx *fx, uint8_t side,
               bool linked, bool low_battery) {
    struct canvas canvas = {fb, side * LP_SCREEN_W};
    struct canvas *c = &canvas;
    struct lp_scene s = *scene;
    uint32_t clock = fx->clock;

    if (s.species >= LP_SPECIES_COUNT) {
        s.species = LP_CAT;
    }
    for (int i = 0; i < LP_FB_SIZE; i++) {
        fb[i] = 0;
    }

    scenery(c, clock);
    for (unsigned i = 0; i < sizeof(fx->prints) / sizeof(fx->prints[0]); i++) {
        if (fx->prints[i].ttl > 9 || (fx->prints[i].ttl & 1)) {
            px(c, fx->prints[i].x, fx->prints[i].y, 1);
            px(c, fx->prints[i].x + 1, fx->prints[i].y, 1);
        }
    }

    int tx, ty, bx, by;
    toy_spot(side, linked, &tx, &ty);
    bed_spot(side, linked, &bx, &by);

    bool in_toy = s.action == LP_SPECIAL;
    stamp(c, &bed, bx - 11, by - 4);
    toy_back(c, &s, clock, tx, ty);

    bool prop_behind = s.prop != LP_NO_PROP && s.prop_y <= s.y;
    if (prop_behind) {
        draw_prop(c, &s, clock);
    }
    if (!in_toy) {
        toy_front(c, &s, clock, tx, ty, false);
    }

    /* shadow: stays on the floor and shrinks while the pet is airborne */
    if (!in_toy && s.action != LP_SLEEP) {
        ellipse(c, s.x, s.y + 1, imax(3, 10 - s.z / 4), 2, 1, true);
    }

    int y = s.y - s.z;
    int clip = LP_SCREEN_H + 8;
    int squash = 0;
    bool mirror = s.facing == LP_LEFT && (s.action == LP_WALK || s.action == LP_RUN ||
                                          s.action == LP_JUMP || s.action == LP_POUNCE ||
                                          s.action == LP_SWIPE || s.action == LP_SPECIAL);

    switch (s.action) {
    case LP_IDLE:
    case LP_SIT:
    case LP_TAP:
        squash = (int)((clock / 7) & 1); /* breathing */
        if (s.paws) {
            squash = 1;
        }
        break;
    case LP_WALK:
        squash = s.species == LP_FROG ? 0 : (s.t & 2) ? 1 : 0;
        break;
    case LP_JUMP:
    case LP_HAPPY:
    case LP_POUNCE:
        squash = s.z > 2 ? -2 : 0;
        break;
    case LP_WAKE:
        squash = s.t > 2 && s.t < 8 ? -3 : 1; /* a big stretch */
        break;
    case LP_YAWN:
        squash = -(int)imin(s.t / 3, 2);
        break;
    case LP_EAT:
        squash = (clock & 2) ? 2 : 0;
        break;
    case LP_SPECIAL:
        if (s.species == LP_TAMA) {
            squash = s.z < 3 ? 3 : -2;
        }
        break;
    default:
        break;
    }
    if (fx->land) {
        squash = fx->land + 1;
    }
    if (s.species == LP_TAMA && s.action == LP_SLEEP) {
        squash = 5 + (int)((clock / 9) & 1);
    }
    if (s.species == LP_TAMA && s.action == LP_WALK) {
        squash = (s.t & 2) ? 3 : -1; /* wobbles like jelly */
    }

    if (s.action == LP_DANCE) {
        mirror = (s.t & 8) != 0;
    }

    if (in_toy) {
        y = ty - s.z;
        s.x = (uint8_t)tx;
        if (s.species == LP_CAT) {
            y -= 1;
            if (s.t >= 5 && s.t <= 52) {
                clip = ty - 6;
                y += s.t < 18 ? 11 : s.t < 22 ? 6 : 0; /* duck, then peek */
            }
        } else if (s.species == LP_CAPY) {
            y += 1;
            clip = ty - 4;
        } else if (s.species == LP_FROG) {
            y -= 1;
        }
    } else if (s.action == LP_SLEEP) {
        y -= 1;
    }

    compose(&s, clock);
    blit_pet(c, s.x, y, mirror, squash, clip);

    if (in_toy) {
        toy_front(c, &s, clock, tx, ty, true);
    }
    if (s.action == LP_TAP) {
        bongo_keyboard(c, &s, s.x, s.y - 1);
    }
    if (s.prop != LP_NO_PROP && !prop_behind) {
        draw_prop(c, &s, clock);
    }

    if (s.action == LP_POUNCE && s.species == LP_FROG && s.t < 7) { /* tongue */
        int mx = s.x, my = s.y - 9;
        int len = s.t < 4 ? s.t + 1 : 7 - s.t;
        int gx = scene->prop == LP_CRITTER ? scene->prop_x : fx->prev.prop_x;
        int gy = (scene->prop == LP_CRITTER ? scene->prop_y - scene->prop_z
                                            : fx->prev.prop_y - fx->prev.prop_z) -
                 2;
        int ex = mx + (gx - mx) * len / 4, ey = my + (gy - my) * len / 4;
        int steps = imax(1, imax(iabs(ex - mx), iabs(ey - my)));
        for (int i = 0; i <= steps; i++) {
            px(c, mx + (ex - mx) * i / steps, my + (ey - my) * i / steps, 1);
            px(c, mx + (ex - mx) * i / steps + 1, my + (ey - my) * i / steps, 1);
        }
        ellipse(c, ex, ey, 2, 2, 1, false);
    }

    draw_fx(c, fx);
    if (s.action == LP_SLEEP) {
        sleeping_extras(c, &s, clock);
    }
    draw_emote(c, &s, clock);

    if (low_battery && (clock % 10) < 5) {
        stamp(c, &ico_batt, c->ox + 2, 2);
    }
}
