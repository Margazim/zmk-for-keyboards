/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * Renderer of the Lily58 OLED pets: draws one portrait screen of a scene.
 */

#include <stddef.h>

#include "lily58_pet_internal.h"

struct lp_sprite {
    const char *const *rows;
    uint8_t h;
};

#include "lily58_pet_art.h"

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
    [LP_DOG] = {&dog_head, &dog_head_back, &dog_body, &dog_side, &dog_side_head, 9, 0, 3, 3, 6, 4,
                true, &mouth_dog, &mouth_dog_open, 8},
    [LP_BUNNY] = {&bunny_head, &bunny_head_back, &bunny_body, &bunny_side, &bunny_side_head, 9, 0, 7,
                  3, 5, 8, false, &mouth_bunny, &mouth_bunny_open, 12},
    [LP_PENGUIN] = {&pen_body, &pen_back, NULL, NULL, NULL, 0, 0, 0, 0, 6, 4, true, &mouth_pen,
                    &mouth_pen_open, 7},
    [LP_AXOLOTL] = {&axo_head, &axo_head_back, &axo_body, &axo_side, &axo_side_head, 10, 0, 3, 2, 6,
                    4, true, &mouth_axo, &mouth_axo_open, 8},
    [LP_PARROT] = {&par_side, &par_side, NULL, NULL, NULL, 0, 0, 0, 0, 0, 0, true, &mouth_smile,
                   &mouth_open, 0},
};

enum eyes { E_OPEN, E_BLINK, E_HAPPY, E_SHUT, E_WIDE, E_WORRY };

static enum eyes expression(const struct lp_pose *s, uint32_t clock) {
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
    case LP_PETTED:
        return E_HAPPY;
    case LP_GROOM:
        return E_SHUT;
    case LP_SPECIAL:
        if (s->species == LP_CAPY) {
            return E_SHUT;
        }
        if (s->species == LP_TAMA || s->species == LP_BANANA || s->species == LP_DOG ||
            s->species == LP_PENGUIN || s->species == LP_AXOLOTL || s->species == LP_BETTA) {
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

static bool mouth_is_open(const struct lp_pose *s, uint32_t clock) {
    switch (s->action) {
    case LP_YAWN:
    case LP_POUNCE:
        return true;
    case LP_EAT:
        return (clock & 2) != 0;
    case LP_SPECIAL:
        if (s->species == LP_FROG) {
            return (s->t % 16) > 9;
        }
        return s->species == LP_DOG || (s->species == LP_BUNNY && (clock & 2)) ||
               (s->species == LP_PARROT && (clock % 8) < 4) ||
               (s->species == LP_AXOLOTL && (s->t % 20) > 12);
    case LP_HAPPY:
    case LP_DANCE:
    case LP_PETTED:
        return s->species == LP_BANANA || s->species == LP_TAMA || s->species == LP_FROG ||
               s->species == LP_DOG || s->species == LP_AXOLOTL || s->species == LP_PARROT;
    case LP_IDLE:
    case LP_SIT:
        return s->species == LP_DOG && (clock % 60) < 25; /* panting */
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
static void face(const struct lp_pose *s, const struct look_def *d, uint32_t clock, int hx, int hy,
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

static const struct lp_sprite *dog_tail(const struct lp_pose *s, uint32_t clock) {
    bool glad = s->action != LP_SIT && s->action != LP_SLEEP;
    return ((clock / (glad ? 2u : 7u)) & 1) ? &dog_tail_a : &dog_tail_b;
}

static void tail_behind(const struct lp_pose *s, uint32_t clock) {
    if (s->species == LP_CAT) {
        int speed = (s->action == LP_IDLE || s->action == LP_SIT) ? 5 : 2;
        part(cat_tail(clock, speed), AX + 6, AY - 9, false);
    } else if (s->species == LP_DOG) {
        part(dog_tail(s, clock), AX + 6, AY - 9, false);
    } else if (s->species == LP_AXOLOTL) {
        part(&axo_tail, AX + 5, AY - 8 + (int)((clock / 5) & 1), false);
    }
}

/* Extras sitting on top of the head. */
static void topping(const struct lp_pose *s, uint32_t clock, int cx, int head_y) {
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

/* The penguin is one shape too, with flippers at its sides. */
static void compose_penguin(const struct lp_pose *s, const struct look_def *d, uint32_t clock,
                            bool back, int turn) {
    int w = width(d->head), h = d->head->h;
    int hx = AX - w / 2, hy = AY - h - 1;
    int phase = (s->t >> 1) & 3;
    bool moving = s->action == LP_WALK || s->action == LP_RUN;
    bool cheer = s->action == LP_HAPPY || s->action == LP_DANCE;

    part(&nub, AX - 7, AY - 2 - (moving && phase == 1 ? 2 : 0), false);
    part(&nub, AX + 4, AY - 2 - (moving && phase == 3 ? 2 : 0), false);
    part(back ? d->head_back : d->head, hx, hy, false);
    if (s->action != LP_TAP) {
        int flap = cheer ? ((s->t & 2) ? -5 : -2) : moving ? ((phase & 1) ? -1 : 0) : 0;
        part(&pen_flipper, hx - 1, hy + 10 + flap, false);
        part(&pen_flipper, hx + w - 4, hy + 10 + flap, true);
    }
    if (!back) {
        face(s, d, clock, hx, hy, turn);
    }
}

static void small_eye(enum eyes e, int x, int y);

/* The parrot is seen from the side too, and it flies instead of walking. */
static void compose_parrot(const struct lp_pose *s, uint32_t clock) {
    bool flapping = s->action == LP_WALK || s->action == LP_RUN || s->action == LP_JUMP ||
                    s->action == LP_POUNCE || s->action == LP_DANCE || s->action == LP_HAPPY;
    int x = AX - 9, top = AY - 22;

    part(&par_side, x, top, false);
    if (flapping && (clock & 2)) {
        part(&par_wing_up, x + 2, top + 7, false);
    }
    enum eyes e = expression(s, clock);
    int look = s->look == LP_LOOK_UP ? -1 : s->look == LP_LOOK_DOWN ? 1 : 0;
    small_eye(e, x + 9, top + 6 + look);
    if (mouth_is_open(s, clock)) { /* squawk */
        for (int i = 14; i <= 17; i++) {
            put(x + i, top + 11, DARK);
        }
        put(x + 14, top + 13, LIT);
        put(x + 15, top + 13, LIT);
    }
}

/* Fruit and blob have no separate body: one shape, stick arms, little feet. */
static void compose_oneshape(const struct lp_pose *s, const struct look_def *d, uint32_t clock,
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

static void compose_front(const struct lp_pose *s, const struct look_def *d, uint32_t clock) {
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
        } else if (s->species == LP_BUNNY) {
            part(&bunny_tail, AX - 2, AY - 5, false);
        } else if (s->species == LP_DOG) {
            part(dog_tail(s, clock), AX + 3, AY - 8, false);
        } else if (s->species == LP_AXOLOTL) {
            part(&axo_tail, AX + 2, AY - 7 + (int)((clock / 5) & 1), false);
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
static void compose_side(const struct lp_pose *s, const struct look_def *d, uint32_t clock) {
    bool moving = s->action == LP_WALK || s->action == LP_RUN || s->action == LP_SPECIAL;
    int phase = moving ? (s->t >> (s->action == LP_WALK ? 1 : 0)) & 3 : 1;
    bool stretched = s->action == LP_POUNCE || s->action == LP_JUMP || s->z > 3;
    int body_x = AX - 13;
    int body_y = AY - 2 - d->side->h;

    if (s->species == LP_CAT) {
        part(cat_tail(clock, 2), body_x - 4, body_y - 5, true);
    } else if (s->species == LP_HAM) {
        part(&ham_tail, body_x - 2, body_y + 3, false);
    } else if (s->species == LP_DOG) {
        part(dog_tail(s, clock), body_x - 4, body_y - 4, true);
    } else if (s->species == LP_BUNNY) {
        part(&bunny_tail, body_x - 3, body_y + 1, false);
    } else if (s->species == LP_AXOLOTL) {
        part(&axo_tail, body_x - 6, body_y + (int)((clock >> 1) & 1), true);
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
    int hx = AX + 11 - w +
             (s->species == LP_CAPY ? 2 : s->species == LP_DOG || s->species == LP_AXOLOTL ? 1 : 0);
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
    case LP_DOG:
        for (int i = 11; i <= 14; i++) {
            put(hx + i, hy + 8, DARK);
        }
        if (open) { /* tongue */
            put(hx + 12, hy + 9, DARK);
            put(hx + 13, hy + 9, LIT);
            put(hx + 14, hy + 9, DARK);
            put(hx + 13, hy + 10, LIT);
        }
        break;
    case LP_BUNNY:
        put(hx + 14, hy + 9, DARK);
        put(hx + 15, hy + 9, DARK);
        put(hx + 13, hy + 11, DARK);
        put(hx + 12, hy + 11, DARK);
        if (open) {
            put(hx + 13, hy + 12, DARK);
        }
        break;
    case LP_AXOLOTL:
        put(hx + 10, hy + 6, DARK);
        for (int i = 11; i <= 14; i++) {
            put(hx + i, hy + 7, DARK);
            if (open) {
                put(hx + i, hy + 8, DARK);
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

static void compose_sleep(const struct lp_pose *s, const struct look_def *d, uint32_t clock) {
    int breath = (int)((clock / 9) & 1);

    if (s->species == LP_BANANA) { /* tucked back into its peel */
        int hy = AY - ban_sleep.h + 1 - breath;
        part(&ban_sleep, AX - 11, hy, false);
        decal(&eye_shut, AX - 5, hy + 3, false);
        decal(&eye_shut, AX + 2, hy + 3, false);
        return;
    }
    if (s->species == LP_PENGUIN) { /* dozes standing up */
        int hy = AY - pen_body.h + breath;
        part(&nub, AX - 7, AY - 2, false);
        part(&nub, AX + 4, AY - 2, false);
        part(&pen_body, AX - 10, hy, false);
        struct lp_pose shut = *s;
        shut.look = LP_AHEAD;
        face(&shut, d, clock, AX - 10, hy, 0);
        return;
    }
    if (s->species == LP_TAMA) { /* a blob melts into a puddle */
        part(&tama_body, AX - 10, AY - tama_body.h + 1, false);
        struct lp_pose shut = *s;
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
    struct lp_pose shut = *s;
    shut.look = LP_AHEAD;
    face(&shut, d, clock, hx, hy, 0);

    if (s->species == LP_CAT) { /* tail curled around the front */
        limb(AX + 4, AY, AX + 11, AY);
        limb(AX + 11, AY, AX + 13, AY - 3);
    } else {
        part(s->species == LP_FROG ? &paw_frog : &paw, AX + 5, AY - 2, false);
    }
}

static void compose(const struct lp_pose *s, uint32_t clock) {
    for (int y = 0; y < PH; y++) {
        for (int x = 0; x < PW; x++) {
            pet_buf[y][x] = CLEAR;
        }
    }

    const struct look_def *d = &LOOKS[s->species];
    bool side = (s->facing == LP_LEFT || s->facing == LP_RIGHT) &&
                (s->action == LP_WALK || s->action == LP_RUN || s->action == LP_JUMP ||
                 s->action == LP_POUNCE || s->action == LP_SWIPE ||
                 (s->action == LP_SPECIAL && (s->species == LP_HAM || s->species == LP_DOG)));
    if (s->species == LP_PARROT) {
        compose_parrot(s, clock);
    } else if (s->action == LP_SLEEP) {
        compose_sleep(s, d, clock);
    } else if (s->species == LP_PENGUIN) {
        if (s->action == LP_SPECIAL) {
            part(&pen_slide, AX - width(&pen_slide) / 2, AY - pen_slide.h + 1, false);
        } else {
            compose_penguin(s, d, clock, s->facing == LP_UP && !side, side ? 2 : 0);
        }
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

/* Height of a parabola at step t of len. */
static int arc_px(int t, int len, int height) { return 4 * height * t * (len - t) / (len * len); }

/* Unit circle in 16 steps, scaled by 64. */
static const int8_t COS16[16] = {64, 59, 45, 24, 0, -24, -45, -59, -64, -59, -45, -24, 0, 24, 45, 59};
static int circ_x(int a, int r) { return COS16[a & 15] * r / 64; }
static int circ_y(int a, int r) { return COS16[(a + 12) & 15] * r / 64; }

static void toy_back(struct canvas *c, const struct lp_pose *s, uint32_t clock, int x, int y) {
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
    case LP_DOG: { /* a hole, a heap of earth and the treasure */
        ellipse(c, x + 8, y, 7, 3, 1, false);
        ellipse(c, x + 8, y, 5, 2, 0, false);
        for (int dx = -7; dx <= 7; dx++) {
            int h = 7 - (dx * dx) / 8;
            for (int dy = 0; dy < h; dy++) {
                if (dy == h - 1 || ((dx + dy) & 1)) {
                    px(c, x - 8 + dx, y + 1 - dy, 1);
                }
            }
        }
        if (!active) {
            stamp(c, &snack_bone, x - 13, y - 9);
        }
        break;
    }
    case LP_BUNNY: /* a carrot patch */
        ellipse(c, x, y + 1, 14, 4, 1, true);
        stamp(c, &carrot_top, x - 14, y - 6);
        stamp(c, &carrot_top, x + 8, y - 7);
        stamp(c, &carrot_top, x - 2, y - 9);
        break;
    case LP_PENGUIN: { /* an ice floe with a fishing hole */
        ring(c, x, y - 1, 15, 8, 1);
        hline(c, x - 9, x + 9, y + 8, 1);
        ellipse(c, x + 8, y - 4, 4, 2, 1, false);
        ellipse(c, x + 8, y - 4, 3, 1, 0, false);
        static const int8_t glint[][2] = {{-9, -5}, {-6, -6}, {-11, -1}, {3, 4}, {7, 3}};
        for (int i = 0; i < 5; i++) {
            px(c, x + glint[i][0], y + glint[i][1], ((clock / 8) + (uint32_t)i) % 5 != 0);
        }
        if (!active && (clock % 90) < 20) { /* a fish peeks out */
            stamp(c, &snack_icefish, x + 3, y - 10 + (int)((clock / 4) & 1));
        }
        break;
    }
    case LP_PARROT: /* a perch with a little bell */
        hline(c, x - 10, x + 10, y - 13, 1);
        hline(c, x - 10, x + 10, y - 12, 1);
        for (int dy = -11; dy <= 5; dy++) {
            px(c, x, y + dy, 1);
            px(c, x + 1, y + dy, 1);
        }
        hline(c, x - 7, x + 8, y + 6, 1);
        hline(c, x - 5, x + 6, y + 5, 1);
        px(c, x + 9, y - 11, 1);
        ellipse(c, x + 9 + (active ? (int)((clock / 3) & 1) : 0), y - 8, 2, 2, 1, false);
        break;
    case LP_AXOLOTL: { /* a little pond */
        ellipse(c, x, y - 2, 15, 7, 1, false);
        ellipse(c, x, y - 2, 13, 5, 0, false);
        for (int i = 0; i < 4; i++) { /* water weeds */
            int sway = (int)(((clock / 6) + (uint32_t)i) & 1);
            px(c, x - 14 + sway, y - 8 - i * 2, 1);
            px(c, x - 14 + sway, y - 9 - i * 2, 1);
            if (i < 3) {
                px(c, x + 13 - sway, y - 7 - i * 2, 1);
                px(c, x + 13 - sway, y - 8 - i * 2, 1);
            }
        }
        break;
    }
    default:
        break;
    }
}

static void toy_front(struct canvas *c, const struct lp_pose *s, uint32_t clock, int x, int y,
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
    case LP_DOG:
        if (occupied && s->t < 42) { /* earth flies */
            for (int i = 0; i < 4; i++) {
                int k = (int)((s->t * 3u + (uint32_t)i * 4) % 14);
                px(c, x + 8 - k, y - 2 - arc_px(k, 14, 9 + i * 2), 1);
                px(c, x + 7 - k, y - 2 - arc_px(k, 14, 9 + i * 2), 1);
            }
        } else if (occupied) { /* found it */
            stamp(c, &snack_bone, x + 4, y - 9);
        }
        break;
    case LP_BUNNY:
        stamp(c, &carrot_top, x - 13, y);
        stamp(c, &carrot_top, x + 9, y);
        if (occupied) {
            stamp(c, &snack_carrot, x - 4 + (int)((clock >> 1) & 1), y - 5);
        }
        break;
    case LP_PARROT:
        if (occupied) { /* the claws grip the bar */
            hline(c, x - 10, x + 10, y - 12, 1);
        }
        break;
    case LP_AXOLOTL:
        if (occupied) { /* water line and bubbles */
            for (int dx = -12; dx <= 12; dx++) {
                int wave = (int)(((uint32_t)(dx + 16) + clock / 2) % 6);
                px(c, x + dx, y - 3 + (wave < 3 ? 0 : 1), 1);
                px(c, x + dx, y - 1 + (wave < 3 ? 1 : 0), 0);
            }
            for (int i = 0; i < 3; i++) {
                int life = (int)((clock + (uint32_t)i * 8) % 24);
                ring(c, x + 6 + i * 2 + ((life / 5) & 1), y - 14 - life, 1 + (i & 1), 1 + (i & 1),
                     1);
            }
        }
        break;
    default:
        break;
    }
}

static const struct lp_sprite *snack_for(uint8_t species) {
    static const struct lp_sprite *const snacks[LP_SPECIES_COUNT] = {
        &snack_fish,   &snack_melon,  &snack_worm,    &snack_seed,  &snack_cherry,
        &snack_candy,  &snack_bone,   &snack_carrot,  &snack_icefish, &snack_shrimp,
        &snack_cracker, &snack_flakes};
    return snacks[species];
}

/* The ball or the butterfly. */
static void draw_prop(struct canvas *c, const struct lp_world *w, bool fly, bool wet,
                      uint32_t clock) {
    int x = w->prop_x, y = w->prop_y, z = w->prop_z;
    if (wet && w->prop == LP_BALL) { /* a big bubble to nudge around */
        ring(c, x, y - 4 - z, 4, 4, 1);
        px(c, x - 2, y - 6 - z, 1);
        px(c, x - 1, y - 6 - z, 1);
        px(c, x - 2, y - 5 - z, 1);
    } else if (wet && w->prop == LP_CRITTER) { /* a tiny shrimp */
        int kick = (int)(clock & 2) / 2;
        hline(c, x - 2, x + 2, y - z, 1);
        hline(c, x - 1, x + 1, y - z - 1, 1);
        px(c, x + 3, y - z - 2, 1);
        px(c, x - 3, y - z + 1 - kick * 2, 1);
        px(c, x, y - z + 1 + kick, 1);
    } else if (w->prop == LP_BALL) {
        static const struct lp_sprite *const roll[4] = {&ball_a, &ball_b, &ball_c, &ball_b};
        ellipse(c, x, y, 3, 1, 1, true);
        stamp(c, roll[w->prop_frame & 3], x - 3, y - 7 - z);
    } else if (w->prop == LP_CRITTER) {
        bool flap = (clock & 1) != 0;
        px(c, x, y, 1); /* its shadow */
        if (fly) {
            stamp(c, flap ? &fly_a : &fly_b, x - 2, y - z - 4);
        } else {
            stamp(c, flap ? &butterfly_a : &butterfly_b, x - 4, y - z - 6);
        }
    }
}

/* The red dot, as far as a one colour screen can have one. */
static void draw_laser(struct canvas *c, const struct lp_world *w, uint32_t clock) {
    int x = w->prop_x, y = w->prop_y;
    int jitter = (int)(clock & 1);
    ellipse(c, x, y, 4, 4, 0, false);
    ellipse(c, x, y, 2, 2, 1, false);
    for (int i = 4; i <= 5; i++) {
        px(c, x - i - jitter, y, 1);
        px(c, x + i + jitter, y, 1);
        px(c, x, y - i - jitter, 1);
        px(c, x, y + i + jitter, 1);
    }
}

/* Food drops in front of the pet and disappears bite by bite. */
static void draw_food(struct canvas *c, const struct lp_pose *s) {
    const struct lp_sprite *sn = snack_for(s->species);
    int z = s->t < 8 ? (8 - s->t) * 4 : 0;
    int bites = s->t < 8 ? 0 : (s->t - 8) / 9;
    if (bites >= 3) {
        return;
    }
    int w = width(sn), x = s->x, y = s->y + 3;
    if (s->species == LP_PARROT) { /* the cracker lies by its beak side */
        x = iclamp(x + (s->facing == LP_LEFT ? -8 : 8), (s->x / LP_SCREEN_W) * LP_SCREEN_W + 4,
                   (s->x / LP_SCREEN_W) * LP_SCREEN_W + LP_SCREEN_W - 5);
        ellipse(c, x, y + 1, imax(2, 5 - z / 8), 1, 1, true);
    } else if (s->species == LP_BETTA) { /* flakes float right by its mouth */
        x += s->facing == LP_LEFT ? -14 : 14;
        x = iclamp(x, (s->x / LP_SCREEN_W) * LP_SCREEN_W + 4,
                   (s->x / LP_SCREEN_W) * LP_SCREEN_W + LP_SCREEN_W - 5);
        y = s->y - 14;
    } else {
        ellipse(c, x, y + 1, imax(2, 5 - z / 8), 1, 1, true);
    }
    stamp(c, sn, x - w / 2, y - sn->h + 1 - z);
    for (int r = -1; r <= sn->h; r++) { /* every bite takes a chunk off the right side */
        for (int q = w - (w * bites) / 3; q <= w && bites; q++) {
            int notch = (r & 2) ? 1 : 0;
            px(c, x - w / 2 + q - notch, y - sn->h + 1 - z + r, 0);
        }
    }
}

/* Your hand, stroking. */
static void draw_hand(struct canvas *c, const struct lp_pose *s, uint32_t clock) {
    const struct look_def *d = &LOOKS[s->species];
    int tall = s->species == LP_BETTA ? 27 : d->head->h + (d->body ? d->body->h - d->overlap : 0);
    int k = (int)(clock % 12);
    int swing = (k < 6 ? k : 12 - k) - 3;
    int y = imax(0, s->y - tall - 7 + (swing * swing) / 4);
    stamp(c, &hand, s->x - 4 + swing * 2, y);
}

static void bongo_keyboard(struct canvas *c, const struct lp_pose *s, uint8_t paws, int x, int y) {
    stamp(c, &keyboard, x - 12, y + 1);

    const struct lp_sprite *p = &paw;
    if (s->species == LP_BANANA || s->species == LP_TAMA || s->species == LP_PENGUIN ||
        s->species == LP_AXOLOTL || s->species == LP_BETTA) {
        p = &nub;
    } else if (s->species == LP_FROG || s->species == LP_PARROT) {
        p = &paw_frog;
    }
    for (int i = 0; i < 2; i++) {
        bool hit = (paws & (1 << i)) != 0;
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

static void sleeping_extras(struct canvas *c, const struct lp_pose *s, uint32_t clock, int slot,
                            bool dreaming) {
    int x = s->x, y = s->y;
    for (int i = 0; i < 3; i++) {
        int p = (int)((clock / 2 + (uint32_t)(i * 8 + slot * 3)) % 24);
        zed(c, x + 4 + p / 4 + (p / 6 & 1), y - 19 - p, p < 8 ? 3 : p < 16 ? 4 : 5);
    }
    if (dreaming) { /* of food */
        const struct lp_sprite *sn = snack_for(s->species);
        int bx = x - 7, by = y - 58;
        ellipse(c, bx, by + 6, 9, 9, 1, false);
        ellipse(c, bx, by + 6, 8, 8, 0, false);
        stamp(c, sn, bx - width(sn) / 2, by + 6 - sn->h / 2);
        ellipse(c, bx + 1, by + 19, 2, 2, 1, false);
        ellipse(c, bx + 4, by + 25, 1, 1, 1, false);
    }
}

static void draw_emote(struct canvas *c, const struct lp_pose *s, uint32_t clock) {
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
    int y = s->y - s->z - (s->species == LP_BETTA ? 40 : 29) - bob;
    y = imax(1, y);

    /* news about the keyboard get a thought bubble so they do not drown */
    if (s->emote == LP_BOLT || s->emote == LP_BATTERY || s->emote == LP_QUESTION) {
        int left = (s->x / LP_SCREEN_W) * LP_SCREEN_W;
        x = iclamp(x, left + 3, left + LP_SCREEN_W - w - 3);
        y = imax(3, y - 2);
        int bw = w + 4, bh = icon->h + 4, bx = x - 2, by = y - 2;
        for (int r = -1; r <= bh; r++) {
            for (int q = -1; q <= bw; q++) {
                bool outside = r < 0 || r >= bh || q < 0 || q >= bw;
                bool edge = !outside && (r == 0 || r == bh - 1 || q == 0 || q == bw - 1);
                bool corner = (r == 0 || r == bh - 1) && (q == 0 || q == bw - 1);
                px(c, bx + q, by + r, edge && !corner);
            }
        }
        int tail = x < s->x ? bx + bw - 2 : bx + 1; /* towards the head */
        px(c, tail, by + bh + 1, 1);
        px(c, tail + (x < s->x ? 2 : -2), by + bh + 3, 1);
    }
    stamp(c, icon, x, y);
}

/* ---------- cosmetic memory ---------- */

enum { P_NONE, P_DUST, P_CRUMB, P_NOTE, P_SPARK, P_HEART, P_BUBBLE };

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

static void sparkle(struct lp_fx *fx, int x, int y, int r) {
    for (int i = 0; i < 6; i++) {
        int a = i * 16 / 6;
        particle(fx, P_SPARK, x + circ_x(a, r), y + circ_y(a, r), circ_x(a, 2), circ_y(a, 2), 5);
    }
}

static void pet_fx(struct lp_fx *fx, const struct lp_pose *s, int slot) {
    uint32_t clock = fx->clock + (uint32_t)slot * 2;
    bool moving = s->action == LP_WALK || s->action == LP_RUN;
    bool airborne = s->species == LP_BETTA || s->species == LP_PARROT;

    if (s->species == LP_BETTA) {
        bool nest = s->action == LP_SPECIAL && s->t >= 36;
        if ((clock % (nest ? 2u : moving ? 6u : 19u)) == 0) {
            particle(fx, P_BUBBLE,
                     s->x + (s->facing == LP_LEFT ? -15 : 15) + (nest ? (int)(clock % 5) - 2 : 0),
                     s->y - 18, 0, nest ? -2 : -1, nest ? 24 : 12);
        }
    }
    if (airborne) { /* swims or flies: leaves no trace */
        moving = false;
        fx->pet[slot].z = 0;
    }

    if (fx->pet[slot].land) {
        fx->pet[slot].land--;
    }

    int dx = s->x - fx->pet[slot].print_x, dy = s->y - fx->pet[slot].print_y;
    if (moving && s->z == 0 && dx * dx + dy * dy >= 36) {
        int side = (fx->pet[slot].foot ^= 1) ? 2 : -2;
        bool vertical = iabs(dy) > iabs(dx);
        fx->prints[fx->next_print].x = (uint8_t)iclamp(s->x + (vertical ? side : 0), 0, 63);
        fx->prints[fx->next_print].y = (uint8_t)iclamp(s->y + (vertical ? 0 : side / 2), 0, 127);
        fx->prints[fx->next_print].ttl = 36;
        fx->next_print =
            (uint8_t)((fx->next_print + 1) % (sizeof(fx->prints) / sizeof(fx->prints[0])));
        fx->pet[slot].print_x = s->x;
        fx->pet[slot].print_y = s->y;
    }

    if (s->action == LP_RUN && !airborne && (clock & 1)) { /* dust kicked up behind */
        int bx = s->facing == LP_LEFT ? 9 : s->facing == LP_RIGHT ? -9 : (clock & 2 ? 5 : -5);
        int by = s->facing == LP_UP ? 2 : s->facing == LP_DOWN ? -10 : -1;
        particle(fx, P_DUST, s->x + bx, s->y + by, bx > 0 ? 1 : -1, -1, 4);
    }
    if (fx->pet[slot].z > 2 && s->z == 0 && s->action != LP_SPECIAL) { /* touch down */
        fx->pet[slot].land = 2;
        for (int i = -1; i <= 1; i += 2) {
            particle(fx, P_DUST, s->x + i * 8, s->y, i * 2, 0, 4);
            particle(fx, P_DUST, s->x + i * 11, s->y - 2, i, -1, 3);
        }
    }
    if (s->action == LP_EAT && s->t >= 8 && (clock % 3) == 0) {
        particle(fx, P_CRUMB, s->x + ((clock & 4) ? 6 : -6), s->y - 2, (clock & 4) ? 1 : -1, -2, 6);
    }
    if (s->action == LP_DANCE && (clock % 6) == 0) {
        int left = (s->x / LP_SCREEN_W) * LP_SCREEN_W;
        int x = s->x + ((clock % 12) ? 10 : -15);
        particle(fx, P_NOTE, iclamp(x, left + 1, left + LP_SCREEN_W - 7), s->y - 20, 0, -2, 9);
    }
    if (s->action == LP_PETTED && (clock % 7) == 0) {
        particle(fx, P_HEART, s->x + ((clock % 14) ? 7 : -11), s->y - 14, 0, -1, 10);
    }
    fx->pet[slot].z = airborne ? 0 : s->z;
}

void lp_fx_step(struct lp_fx *fx, const struct lp_scene *scene) {
    const struct lp_world *w = &scene->world;
    fx->clock++;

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

    for (int i = 0; i < LP_MAX_PETS; i++) {
        const struct lp_pose *s = &scene->pet[i];
        bool here = (w->present >> i) & 1, was = (fx->present >> i) & 1;
        if (here && (!was || fx->pet[i].species != s->species)) {
            if (fx->primed) { /* somebody new: a little magic */
                sparkle(fx, s->x, s->y - 14, 10);
            }
            fx->pet[i].species = s->species;
            fx->pet[i].print_x = s->x;
            fx->pet[i].print_y = s->y;
            fx->pet[i].z = 0;
            fx->pet[i].land = 0;
        }
        if (here) {
            if (s->emote == LP_BOLT && fx->clock % 6 == 0) { /* charging! */
                sparkle(fx, s->x, s->y - 11, 11);
            }
            pet_fx(fx, s, i);
        }
    }

    if (fx->primed && w->prop != fx->prop) {
        if (w->prop == LP_BALL) {
            sparkle(fx, w->prop_x, w->prop_y - 3, 2);
        } else if (fx->prop == LP_BALL || fx->prop == LP_CRITTER) {
            sparkle(fx, fx->prop_x, fx->prop_y - fx->prop_z - 3, 2);
        }
    }
    fx->present = w->present;
    fx->prop = w->prop;
    if (w->prop != LP_NO_PROP) { /* remembered for the frog's tongue */
        fx->prop_x = w->prop_x;
        fx->prop_y = w->prop_y;
        fx->prop_z = w->prop_z;
    }
    fx->primed = true;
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
        case P_BUBBLE:
            ring(c, p->x, p->y, 1, 1, 1);
            break;
        case P_HEART:
            stamp(c, &ico_heart_small, p->x, p->y);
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

/* ---------- a whole frame ---------- */

/* =========================================================================
 *  The betta: a male with flowing fins, drawn point by point so that they can
 *  ripple. It lives alone in its own water landscape.
 * ========================================================================= */

#define FW 32
#define FH 40
#define FX0 19 /* body centre inside the buffer; the fish faces right */
#define FY0 20

static uint8_t fish[FH][FW];

static void fput(int x, int y, uint8_t v) {
    x += FX0;
    y += FY0;
    if (x >= 0 && x < FW && y >= 0 && y < FH) {
        fish[y][x] = v;
    }
}

static uint8_t fget(int x, int y) {
    x += FX0;
    y += FY0;
    return (x >= 0 && x < FW && y >= 0 && y < FH) ? fish[y][x] : CLEAR;
}

/* the body, column by column from x = -6 to the upturned mouth at x = 11 */
static const int8_t body_top[18] = {-1, -2, -2, -3, -4, -4, -5, -5, -5,
                                    -5, -5, -5, -4, -4, -3, -3, -2, -1};
static const int8_t body_bot[18] = {1, 2, 2, 3, 3, 4, 4, 4, 5, 5, 5, 4, 4, 3, 3, 2, 1, 0};

static bool in_body(int x, int y) {
    return x >= -6 && x <= 11 && y >= body_top[x + 6] && y <= body_bot[x + 6];
}

static const int8_t next4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

/* One fin is collected here first: 0 outside, DARK or LIT inside. */
static uint8_t web[FH][FW];

static void wput(int x, int y, bool lit) {
    x += FX0;
    y += FY0;
    if (x >= 0 && x < FW && y >= 0 && y < FH) {
        web[y][x] = lit ? LIT : DARK;
    }
}

static bool in_web(int x, int y) {
    return x >= 0 && x < FW && y >= 0 && y < FH && web[y][x] != CLEAR;
}

/* Add the collected fin to the fish: a bright rim, and a dark seam where it
 * lies over what is already there. */
static void add_fin(void) {
    for (int y = 0; y < FH; y++) {
        for (int x = 0; x < FW; x++) {
            if (web[y][x] == CLEAR) {
                continue;
            }
            bool rim = false;
            for (int i = 0; i < 4; i++) {
                int nx = x + next4[i][0], ny = y + next4[i][1];
                if (!in_web(nx, ny)) {
                    rim = true;
                    if (nx >= 0 && nx < FW && ny >= 0 && ny < FH && fish[ny][nx] != CLEAR) {
                        fish[ny][nx] = DARK;
                    }
                }
            }
            fish[y][x] = rim ? LIT : web[y][x];
        }
    }
    for (int y = 0; y < FH; y++) {
        for (int x = 0; x < FW; x++) {
            web[y][x] = CLEAR;
        }
    }
}

/* spread: how far the fins are opened, in percent */
static void betta_fins(uint32_t phase, int spread, bool wave) {
    /* tail: a rounded half moon on a narrow stem, ribbed like a fan */
    static const uint8_t tail[13] = {2, 3, 4, 6, 7, 8, 9, 10, 11, 11, 10, 8, 5};
    for (int d = 0; d < 13; d++) {
        int x = -6 - d, h = tail[d] * spread / 100;
        int w = wave ? circ_x((int)phase - d, 3) * d / 12 : 0;
        for (int y = -h; y <= h; y++) {
            bool rib = d < 2;
            for (int k = -3; k <= 3; k++) {
                rib |= y == k * h / 3;
            }
            wput(x, y + w, rib);
        }
    }
    add_fin();

    /* back fin: a flag swept up and back */
    static const int8_t flag_top[17] = {-13, -15, -17, -17, -17, -16, -15, -14, -13,
                                        -12, -11, -10, -9,  -8,  -7,  -6,  -5};
    static const int8_t flag_low[17] = {-12, -12, -12, -12, -11, -10, -9, -8, -7,
                                        -6,  -5,  -4,  -4,  -4,  -4,  -4, -4};
    for (int i = 0; i < 17; i++) {
        int x = i - 13;
        int w = wave && x < -4 ? circ_x((int)phase - x, 3) * (-4 - x) / 11 : 0;
        for (int y = flag_top[i] * spread / 100; y <= flag_low[i] * spread / 100; y++) {
            wput(x, y + w, (x - y + 60) % 3 == 0);
        }
    }
    add_fin();

    /* belly fin: long and deep */
    static const int8_t veil_end[17] = {14, 16, 17, 18, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 5};
    static const int8_t veil_top[17] = {13, 13, 13, 12, 11, 10, 8, 6, 4, 3, 3, 3, 3, 3, 3, 3, 4};
    for (int i = 0; i < 17; i++) {
        int x = i - 12;
        int w = wave && x < -3 ? circ_x((int)phase - x + 5, 3) * (-3 - x) / 11 : 0;
        for (int y = veil_top[i] * spread / 100; y <= veil_end[i] * spread / 100; y++) {
            wput(x, y + w, (x + y + 60) % 3 == 0);
        }
    }
    add_fin();

    /* two long ribbons under the chin */
    for (int r = 0; r < 2; r++) {
        for (int k = 0; k < 11 * spread / 100; k++) {
            int x = 8 - 3 * r - k / 3 + (wave ? circ_x((int)phase - k + r * 5, 3) * k / 11 : 0);
            fput(x + 1, 4 + k, DARK);
            fput(x - 1, 4 + k, DARK);
            fput(x, 4 + k, LIT);
        }
    }
}

static void draw_betta(struct canvas *c, const struct lp_pose *s, uint32_t clock) {
    bool asleep = s->action == LP_SLEEP;
    bool flare = s->action == LP_SPECIAL && s->t < 36; /* showing off */
    bool swimming = s->action == LP_WALK || s->action == LP_RUN || s->action == LP_DANCE;

    for (int y = 0; y < FH; y++) {
        for (int x = 0; x < FW; x++) {
            fish[y][x] = CLEAR;
        }
    }
    betta_fins(swimming ? clock * 2 : clock, asleep ? 70 : flare ? 115 : 100, !asleep && !flare);

    if (flare) { /* the gill "beard" stands out */
        static const uint8_t beard[7] = {2, 4, 5, 5, 4, 3, 2};
        for (int i = 0; i < 7; i++) {
            int x = 1 + i, y0 = body_bot[x + 6] + 1;
            for (int y = y0; y < y0 + beard[i]; y++) {
                fput(x, y, y == y0 + beard[i] - 1 || ((x + y) & 1) ? LIT : DARK);
            }
            fput(x, y0 + beard[i], DARK);
        }
    }

    /* body, with a dark seam against the fins */
    for (int x = -6; x <= 11; x++) {
        for (int y = body_top[x + 6]; y <= body_bot[x + 6]; y++) {
            for (int i = 0; i < 4; i++) {
                int nx = x + next4[i][0], ny = y + next4[i][1];
                if (x > -5 && !in_body(nx, ny) && fget(nx, ny) != CLEAR) {
                    fput(nx, ny, DARK);
                }
            }
        }
    }
    for (int x = -6; x <= 11; x++) {
        for (int y = body_top[x + 6]; y <= body_bot[x + 6]; y++) {
            fput(x, y, LIT);
        }
    }

    static const int8_t marks[][2] = {/* gill line */ {4, -3}, {3, -2}, {3, -1}, {3, 0},
                                      {3, 1}, {4, 2},
                                      /* scales */ {-3, 0}, {-1, -1}, {-1, 2}, {1, 0},
                                      /* mouth, turned up */ {10, -1}, {9, 0}};
    for (unsigned i = 0; i < sizeof(marks) / sizeof(marks[0]); i++) {
        fput(marks[i][0], marks[i][1], DARK);
    }
    if (mouth_is_open(s, clock) || (clock % 40) < 6) { /* blub */
        fput(10, 0, DARK);
    }

    /* the little side fin flutters */
    int flap = asleep ? 0 : (int)((clock / 3) & 1);
    for (int k = 0; k < 4; k++) {
        for (int x = 1 - k; x <= 2 - k / 2; x++) {
            fput(x, 2 + k + flap, LIT);
        }
        fput(-k, 2 + k + flap, DARK);
        fput(3 - k / 2, 2 + k + flap, DARK);
    }

    enum eyes e = expression(s, clock);
    if (e == E_SHUT || e == E_BLINK || e == E_HAPPY) {
        for (int x = 6; x <= 8; x++) {
            fput(x, e == E_HAPPY && x == 7 ? -2 : -1, DARK);
        }
    } else {
        int look = s->look == LP_LOOK_UP ? -1 : s->look == LP_LOOK_DOWN ? 1 : 0;
        for (int y = -2; y <= 0; y++) {
            for (int x = 6; x <= 8; x++) {
                fput(x, y + look, DARK);
            }
        }
        fput(7, -2 + look, LIT);
    }

    int dir = s->facing == LP_LEFT ? -1 : 1;
    int bob = asleep ? 0 : (int)((clock / 8) & 1);
    int cx = s->x + 3 * dir;
    int cy = iclamp(s->y - s->z - (asleep ? 13 : 16) - bob, 20, 106);
    for (int y = 0; y < FH; y++) {
        for (int x = 0; x < FW; x++) {
            int lx = x - FX0, ly = y - FY0, sx = cx + dir * lx;
            uint8_t v = fish[y][x];
            if (v != CLEAR) {
                px(c, sx, cy + ly, v == LIT);
                continue;
            }
            for (int i = 0; i < 4; i++) { /* a halo keeps the plants apart */
                if (fget(lx + next4[i][0], ly + next4[i][1]) != CLEAR) {
                    px(c, sx, cy + ly, 0);
                    break;
                }
            }
        }
    }
}

/* The meadow turns into water while the betta is there. */
static void water(struct canvas *c, uint32_t clock) {
    static const uint8_t surface[8] = {0, 0, 1, 1, 2, 2, 1, 1};
    static const uint8_t weeds[][2] = {{2, 46}, {6, 24}, {27, 16}, {35, 30}, {57, 54}, {61, 24}};
    static const uint8_t bubbles[][2] = {{12, 0}, {22, 61}, {41, 30}, {50, 92}, {9, 47}};

    for (int x = 0; x < 2 * LP_SCREEN_W; x++) {
        px(c, x, 2 + surface[(x + (int)(clock / 3)) & 7], 1);
        px(c, x, 127, 1); /* sand and gravel */
        px(c, x, 126, (x * 5 + x / 7) % 3 == 0);
        px(c, x, 125, (x * 11) % 13 == 0);
    }

    for (unsigned i = 0; i < sizeof(weeds) / sizeof(weeds[0]); i++) {
        int root = weeds[i][0], h = weeds[i][1];
        for (int k = 0; k < h; k++) {
            int x = root + circ_x((int)(clock / 4) - k / 6 + (int)i * 3, 4) * k / h;
            px(c, x, 125 - k, 1);
            if (k < h / 2) {
                px(c, x + 1, 125 - k, 1);
            }
            if (k % 7 == 4) { /* leaves, left and right in turn */
                int side = (k % 14 == 4) ? -1 : 1;
                for (int q = 1; q <= 3; q++) {
                    px(c, x + side * q, 125 - k - q + (q == 3), 1);
                    px(c, x + side * q, 125 - k - q + 1 + (q == 3), 1);
                }
            }
        }
    }

    for (unsigned i = 0; i < sizeof(bubbles) / sizeof(bubbles[0]); i++) {
        int y = 120 - (int)((clock * (2 + (i & 1)) / 4 + bubbles[i][1]) % 110);
        int x = bubbles[i][0] + ((y >> 3) & 1);
        if (i & 1) {
            ring(c, x, y, 1, 1, 1);
        } else {
            px(c, x, y, 1);
        }
    }
    stamp(c, &pebble, 18, 121);
    stamp(c, &pebble, 44, 122);
    stamp(c, &pebble, 51, 121);
}

/* a broad leaf to sleep on */
static void leaf_bed(struct canvas *c, int x, int y) {
    static const uint8_t half[27] = {0, 1, 2, 3, 3, 4, 4, 4, 5, 5, 5, 5, 5, 5,
                                     5, 5, 4, 4, 4, 3, 3, 3, 2, 2, 1, 1, 0};
    for (int i = 0; i < 27; i++) {
        int q = x - 13 + i;
        for (int r = -half[i] + 1; r < half[i]; r++) {
            px(c, q, y + r, 0);
        }
        px(c, q, y - half[i], 1);
        px(c, q, y + half[i], 1);
        px(c, q, y, i % 2 == 0 || i < 14); /* midrib */
        if (i % 5 == 3) {                  /* veins */
            for (int k = 1; k < half[i]; k++) {
                px(c, q + k, y - k, 1);
                px(c, q + k, y + k, 1);
            }
        }
    }
    for (int k = 0; y + k < 126; k++) { /* its stalk */
        px(c, x - 14 + ((k / 5) & 1), y + k, 1);
    }
}

/* Draws one pet with whatever it holds or plays with. s is adjusted to where it
 * really ends up on screen. */
static void draw_pet(struct canvas *c, struct lp_pose *s, const struct lp_world *w,
                     const struct lp_fx *fx, int slot, int tx, int ty) {
    uint32_t clock = fx->clock + (uint32_t)slot * 13; /* nobody blinks in unison */
    bool in_toy = s->action == LP_SPECIAL;

    if (s->species == LP_BETTA) { /* swims: no floor, no shadow, no toy */
        draw_betta(c, s, clock);
        if (s->action == LP_TAP) {
            bongo_keyboard(c, s, w->paws, s->x, s->y - 1);
        }
        if (s->action == LP_EAT) {
            draw_food(c, s);
        }
        if (s->action == LP_PETTED) {
            draw_hand(c, s, fx->clock);
        }
        return;
    }

    /* how high the bird flies, on its own clock */
    int hover = 0;
    if (s->species == LP_PARROT && (s->action == LP_WALK || s->action == LP_RUN)) {
        hover = 8 + (int)((clock & 2) / 2);
    }

    /* shadow: stays on the floor and shrinks while the pet is airborne */
    if (!in_toy && s->action != LP_SLEEP) {
        ellipse(c, s->x, s->y + 1, imax(3, 10 - (s->z + hover) / 4), 2, 1, true);
    }

    int x = s->x, y = s->y - s->z - hover;
    int clip = LP_SCREEN_H + 8;
    int squash = 0;
    bool mirror = s->facing == LP_LEFT &&
                  (lp_in_profile(s->species) || s->action == LP_WALK || s->action == LP_RUN ||
                   s->action == LP_JUMP || s->action == LP_POUNCE || s->action == LP_SWIPE ||
                   s->action == LP_SPECIAL);

    switch (s->action) {
    case LP_IDLE:
    case LP_SIT:
    case LP_TAP:
        squash = (int)((clock / 7) & 1); /* breathing */
        if (s->action == LP_TAP && w->paws) {
            squash = 1;
        }
        break;
    case LP_WALK:
        squash = s->species == LP_FROG ? 0 : (s->t & 2) ? 1 : 0;
        break;
    case LP_JUMP:
    case LP_HAPPY:
    case LP_POUNCE:
        squash = s->z > 2 ? -2 : 0;
        break;
    case LP_WAKE:
        squash = s->t > 2 && s->t < 8 ? -3 : 1; /* a big stretch */
        break;
    case LP_YAWN:
        squash = -(int)imin(s->t / 3, 2);
        break;
    case LP_EAT:
        squash = s->t >= 8 && (clock & 2) ? 2 : 0;
        break;
    case LP_PETTED:
        squash = (clock % 12) < 6 ? 2 : 0; /* leans into the hand */
        break;
    case LP_SPECIAL:
        if (s->species == LP_TAMA) {
            squash = s->z < 3 ? 3 : -2;
        }
        break;
    default:
        break;
    }
    if (fx->pet[slot].land) {
        squash = fx->pet[slot].land + 1;
    }
    if (s->species == LP_TAMA && s->action == LP_SLEEP) {
        squash = 5 + (int)((clock / 9) & 1);
    }
    if (s->species == LP_TAMA && s->action == LP_WALK) {
        squash = (s->t & 2) ? 3 : -1; /* wobbles like jelly */
    }
    if (s->species == LP_PENGUIN && (s->action == LP_WALK || s->action == LP_RUN)) {
        x += (s->t & 4) ? 1 : -1; /* waddles */
    }
    if (s->action == LP_DANCE) {
        mirror = (s->t & 8) != 0;
    }

    if (in_toy) {
        x = tx;
        y = ty - s->z;
        switch (s->species) {
        case LP_CAT:
            y -= 1;
            if (s->t >= 5 && s->t <= 52) {
                clip = ty - 6;
                y += s->t < 18 ? 11 : s->t < 22 ? 6 : 0; /* duck, then peek */
            }
            break;
        case LP_CAPY:
            y += 1;
            clip = ty - 4;
            break;
        case LP_DOG:
            x = tx - 3;
            y += (int)((s->t >> 1) & 1); /* scrabbling */
            break;
        case LP_PENGUIN: {
            int k = s->t % 20;
            x = tx + (k < 10 ? k - 5 : 15 - k);
            break;
        }
        case LP_AXOLOTL:
            y += 1;
            clip = ty - 2;
            break;
        case LP_BUNNY:
        case LP_FROG:
            y -= 1;
            break;
        case LP_PARROT: /* up on the perch, swaying */
            y = ty - 12;
            x = tx + (int)((s->t / 6) & 1);
            mirror = false;
            break;
        default:
            break;
        }
    } else if (s->action == LP_SLEEP) {
        y -= 1;
    }
    s->x = (uint8_t)iclamp(x, 0, 63);

    compose(s, clock);
    blit_pet(c, s->x, y, mirror, squash, clip);

    if (in_toy) {
        toy_front(c, s, clock, tx, ty, true);
    }
    if (s->action == LP_TAP) {
        bongo_keyboard(c, s, w->paws, s->x, s->y - 1);
    }
    if (s->action == LP_EAT) {
        draw_food(c, s);
    }
    if (s->action == LP_PETTED) {
        draw_hand(c, s, fx->clock);
    }
    if (s->action == LP_POUNCE && s->species == LP_FROG && s->t < 7) { /* tongue */
        int mx = s->x, my = s->y - 9;
        int len = s->t < 4 ? s->t + 1 : 7 - s->t;
        int gx = fx->prop_x, gy = fx->prop_y - fx->prop_z - 2;
        int ex = mx + (gx - mx) * len / 4, ey = my + (gy - my) * len / 4;
        int steps = imax(1, imax(iabs(ex - mx), iabs(ey - my)));
        for (int i = 0; i <= steps; i++) {
            px(c, mx + (ex - mx) * i / steps, my + (ey - my) * i / steps, 1);
            px(c, mx + (ex - mx) * i / steps + 1, my + (ey - my) * i / steps, 1);
        }
        ellipse(c, ex, ey, 2, 2, 1, false);
    }
}

void lp_render(uint8_t *fb, const struct lp_scene *scene, const struct lp_fx *fx, uint8_t side,
               bool linked) {
    struct canvas canvas = {fb, side * LP_SCREEN_W};
    struct canvas *c = &canvas;
    const struct lp_world *w = &scene->world;
    uint32_t clock = fx->clock;

    for (int i = 0; i < LP_FB_SIZE; i++) {
        fb[i] = 0;
    }

    bool wet = false; /* the betta's aquarium? */
    for (int i = 0; i < LP_MAX_PETS; i++) {
        wet |= ((w->present >> i) & 1) && scene->pet[i].species == LP_BETTA;
    }
    if (wet) {
        water(c, clock);
    } else {
        scenery(c, clock);
    }
    for (unsigned i = 0; i < sizeof(fx->prints) / sizeof(fx->prints[0]); i++) {
        if (fx->prints[i].ttl > 9 || (fx->prints[i].ttl & 1)) {
            px(c, fx->prints[i].x, fx->prints[i].y, 1);
            px(c, fx->prints[i].x + 1, fx->prints[i].y, 1);
        }
    }

    /* what lies flat on the ground: beds and toys */
    struct lp_pose pose[LP_MAX_PETS];
    bool here[LP_MAX_PETS], toy[LP_MAX_PETS];
    int tx[LP_MAX_PETS], ty[LP_MAX_PETS];
    for (int i = 0; i < LP_MAX_PETS; i++) {
        pose[i] = scene->pet[i];
        here[i] = (w->present >> i) & 1;
        if (pose[i].species >= LP_SPECIES_COUNT) {
            pose[i].species = LP_CAT;
        }
        toy_spot(i, side, linked, &tx[i], &ty[i]);
        toy[i] = !wet && here[i] && (i < toys_on_show(linked) || pose[i].action == LP_SPECIAL);

        int bx, by;
        bed_spot(i, side, linked, &bx, &by);
        if (i == 0 || (here[i] && pose[i].action == LP_SLEEP)) {
            if (wet) {
                leaf_bed(c, bx, by);
            } else {
                stamp(c, &bed, bx - 11, by - 4);
            }
        }
    }
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (toy[i]) {
            toy_back(c, &pose[i], clock, tx[i], ty[i]);
        }
    }

    /* everything that stands up, back to front */
    enum { D_TOY, D_PROP, D_PET };
    struct {
        int16_t order;
        uint8_t kind, slot;
    } draw[2 * LP_MAX_PETS + 1];
    int n = 0;
#define QUEUE(y_, kind_, slot_)                                                                    \
    do {                                                                                           \
        int16_t order_ = (int16_t)((y_)*4 + (kind_));                                              \
        int at_ = n++;                                                                             \
        for (; at_ > 0 && draw[at_ - 1].order > order_; at_--) {                                   \
            draw[at_] = draw[at_ - 1];                                                             \
        }                                                                                          \
        draw[at_].order = order_;                                                                  \
        draw[at_].kind = (kind_);                                                                  \
        draw[at_].slot = (uint8_t)(slot_);                                                         \
    } while (0)
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (toy[i] && pose[i].action != LP_SPECIAL) {
            QUEUE(ty[i], D_TOY, i);
        }
        if (here[i]) {
            QUEUE(pose[i].action == LP_SPECIAL ? ty[i] : pose[i].y, D_PET, i);
        }
    }
    if (w->prop == LP_BALL || w->prop == LP_CRITTER) {
        QUEUE(w->prop_y, D_PROP, 0);
    }
#undef QUEUE

    bool fly = true; /* frogs dream of flies, everybody else of butterflies */
    for (int i = 0; i < LP_MAX_PETS; i++) {
        fly &= !here[i] || pose[i].species == LP_FROG;
    }

    for (int k = 0; k < n; k++) {
        int i = draw[k].slot;
        if (draw[k].kind == D_TOY) {
            toy_front(c, &pose[i], clock, tx[i], ty[i], false);
        } else if (draw[k].kind == D_PROP) {
            draw_prop(c, w, fly, wet, clock);
        } else {
            draw_pet(c, &pose[i], w, fx, i, tx[i], ty[i]);
        }
    }
    if (w->prop == LP_LASER) {
        draw_laser(c, w, clock);
    }

    draw_fx(c, fx);

    int sleepers = 0;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        sleepers += here[i] && pose[i].action == LP_SLEEP;
    }
    int turn = sleepers ? (int)((clock / 170) % (uint32_t)sleepers) : 0; /* one dream at a time */
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (here[i] && pose[i].action == LP_SLEEP) {
            sleeping_extras(c, &pose[i], clock, i, turn-- == 0 && (clock % 170) > 100);
        }
    }
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (here[i]) {
            draw_emote(c, &pose[i], clock);
        }
    }
}
