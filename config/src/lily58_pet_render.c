/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * Renderer of the Lily58 OLED pets: draws one portrait screen of a scene. The
 * world behind the animals comes from lily58_pet_scenery.c.
 */

#include <stddef.h>

#include "lily58_pet_canvas.h"
#include "lily58_pet_art.h"

/* =========================================================================
 *  Renderer
 * ========================================================================= */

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
    case LP_DOZE:
    case LP_YAWN:
    case LP_STRETCH:
    case LP_SHAKE:
        return E_SHUT;
    case LP_LOAF: /* half asleep */
        return (clock % 70) < 40 ? E_BLINK : E_OPEN;
    case LP_COVER:
        return s->emote == LP_MUTE ? E_OPEN : E_SHUT;
    case LP_WAVE:
    case LP_PHOTO:
        return E_HAPPY;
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
    if (s->emote == LP_SWEAT || s->emote == LP_BATTERY || s->emote == LP_ANGRY) {
        return E_WORRY;
    }
    if (s->emote == LP_HEART || s->emote == LP_STAR) {
        return E_HAPPY;
    }
    return (clock % 31 < 2 || clock % 83 < 2) ? E_BLINK : E_OPEN;
}

static bool mouth_is_open(const struct lp_pose *s, uint32_t clock) {
    switch (s->action) {
    case LP_YAWN:
    case LP_POUNCE:
    case LP_STRETCH:
    case LP_GAPE:
    case LP_BLOW:
        return true;
    case LP_SHOUT:
        return (clock & 3) != 0;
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
    case LP_PHOTO:
    case LP_WAVE:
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

/* Is there something on top of the head, where others have hair? */
static bool has_hat(const struct lp_pose *s) {
    switch (s->wear) {
    case LP_CAP:
    case LP_PARTY_HAT:
    case LP_BEANIE:
    case LP_TOP_HAT:
    case LP_WIZARD:
    case LP_CROWN:
        return true;
    default:
        return false;
    }
}

/* Hats, bows and the like on a head whose top edge is head_y. */
static void clothes(const struct lp_pose *s, int cx, int head_y, int chin_y, bool front) {
    /* the skull begins below the ears */
    static const uint8_t skull[LP_SPECIES_COUNT] = {
        [LP_CAT] = 5,   [LP_CAPY] = 3,    [LP_FROG] = 3,   [LP_HAM] = 3,
        [LP_BANANA] = 2, [LP_TAMA] = 2,   [LP_DOG] = 2,    [LP_BUNNY] = 7,
        [LP_PENGUIN] = 2, [LP_AXOLOTL] = 2, [LP_PARROT] = 5,
    };
    static const struct lp_sprite *const hats[LP_WEAR_COUNT] = {
        [LP_CAP] = &w_cap,       [LP_PARTY_HAT] = &w_party, [LP_BEANIE] = &w_beanie,
        [LP_TOP_HAT] = &w_top_hat, [LP_WIZARD] = &w_wizard, [LP_HALO] = &w_halo,
        [LP_CROWN] = &w_crown,
    };
    int top = head_y + skull[s->species];
    const struct lp_sprite *hat = s->wear < LP_WEAR_COUNT ? hats[s->wear] : NULL;
    if (hat != NULL) {
        part(hat, cx - width(hat) / 2, top - hat->h, false);
    } else if (s->wear == LP_BOW) {
        part(&w_bow, cx + 2, top - 3, false);
    } else if (s->wear == LP_BLOSSOM) {
        part(&w_blossom, cx + 3, top - 3, false);
    } else if (s->wear == LP_SCARF) {
        part(&w_scarf, cx - 7, chin_y - 1, !front);
    } else if (s->wear == LP_PHONES) {
        part(&w_phones, cx - 8, top - 3, false);
    }
}

/* Sunglasses: one lens over each eye of a head at (hx, hy). */
static void shades(const struct lp_pose *s, const struct look_def *d, int hx, int hy) {
    if (s->wear != LP_GLASSES) {
        return;
    }
    int ew = d->small_eyes ? 3 : 4, w = width(d->head);
    int left = hx + d->eye_x - 1, right = hx + w - d->eye_x - ew - 1, y = hy + d->eye_y;
    for (int q = 0; q < ew + 2; q++) {
        for (int r = 0; r < 4; r++) {
            if (r < 3 || (q > 0 && q < ew + 1)) {
                put(left + q, y + r, q == 1 && r == 1 ? LIT : DARK);
                put(right + q, y + r, q == 1 && r == 1 ? LIT : DARK);
            }
        }
    }
    for (int x = left + ew + 2; x < right; x++) {
        put(x, y, DARK);
    }
}

/* What it has in its mouth or paws, next to (x, y). */
static void held(const struct lp_pose *s, int x, int y) {
    static const struct lp_sprite *const things[] = {NULL, &snack_bone, &h_flower, &h_coin,
                                                     &h_stick, &h_lens, &h_cup, &h_bucket};
    if (s->carry > 0 && s->carry < sizeof(things) / sizeof(things[0])) {
        const struct lp_sprite *t = things[s->carry];
        part(t, x - width(t) / 2, y, false);
    }
}

/* Extras sitting on top of the head. */
static void topping(const struct lp_pose *s, uint32_t clock, int cx, int head_y) {
    if (has_hat(s)) {
        return;
    }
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
    bool cheer = s->action == LP_HAPPY || s->action == LP_DANCE || s->action == LP_PHOTO ||
                 s->action == LP_WAVE || s->action == LP_STRETCH;
    bool digs = s->action == LP_DIG;
    int beat = s->action == LP_STRETCH || s->action == LP_PHOTO ? 2 : s->t & 2;

    part(&nub, AX - 7, AY - 2 - (moving && phase == 1 ? 2 : 0), false);
    part(&nub, AX + 4, AY - 2 - (moving && phase == 3 ? 2 : 0), false);
    part(back ? d->head_back : d->head, hx, hy, false);
    if (s->action != LP_TAP) {
        int flap = cheer  ? (beat ? -5 : -2)
                   : digs ? (int)(s->t & 3)
                   : moving ? ((phase & 1) ? -1 : 0)
                   : s->action == LP_COVER ? -6
                                           : 0;
        part(&pen_flipper, hx - 1, hy + 10 + (s->action == LP_WAVE ? 0 : flap), false);
        part(&pen_flipper, hx + w - 4, hy + 10 + flap, true);
    }
    if (!back) {
        face(s, d, clock, hx, hy, turn);
        shades(s, d, hx + turn, hy);
        held(s, AX + 7, hy + 9);
        if (s->action == LP_SHOUT) {
            part(&h_megaphone, AX + 5, hy + d->mouth_y - 2, false);
        }
    }
    clothes(s, AX, hy, hy + 10, true);
}

static void small_eye(enum eyes e, int x, int y);

/* The parrot is seen from the side too, and it flies instead of walking. */
static void compose_parrot(const struct lp_pose *s, uint32_t clock) {
    bool flapping = s->action == LP_WALK || s->action == LP_RUN || s->action == LP_JUMP ||
                    s->action == LP_POUNCE || s->action == LP_DANCE || s->action == LP_HAPPY ||
                    s->action == LP_WAVE || s->action == LP_PHOTO || s->action == LP_STRETCH ||
                    s->action == LP_COVER || s->action == LP_DIG;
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
    if (s->wear == LP_GLASSES) {
        for (int i = 0; i < 12; i++) {
            put(x + 7 + i % 6, top + 6 + i / 6, i == 2 ? LIT : DARK);
        }
    }
    clothes(s, x + 9, top, top + 12, true);
    held(s, x + 17, top + 11);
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

    bool pose = s->action == LP_PHOTO || s->action == LP_STRETCH || s->action == LP_COVER;
    bool cheer = s->action == LP_HAPPY || s->action == LP_DANCE || s->action == LP_SPECIAL || pose ||
                 s->action == LP_WAVE || s->action == LP_DIG;
    const struct lp_sprite *shape = back ? d->head_back : d->head;
    if (banana && !back && ((cheer && (pose || (s->t & 2))) || s->action == LP_SWIPE)) {
        shape = &ban_body_up; /* waving the peel */
    }
    part(shape, hx, hy, false);
    topping(s, clock, AX, hy);
    if (!banana) {
        if (s->action != LP_TAP) {
            bool groom = s->action == LP_GROOM || s->action == LP_EAT;
            int swing = moving ? (phase == 1 ? -2 : phase == 3 ? 2 : 0) : 0;
            int ly = pose ? -6 : s->action == LP_WAVE ? 3 : cheer ? ((s->t & 2) ? -6 : -2) : groom ? 0 : 3 + swing;
            int ry = pose ? -6 : cheer ? ((s->t & 2) ? -2 : -6) : groom ? -((int)(clock & 2)) : 3 - swing;
            part(&nub, AX - 12, AY - 7 + ly, false);
            part(&nub, AX + 9, AY - 7 + ry, false);
        }
        decal(&tama_shine, hx + 4, hy + 3, false);
        decal(&blush, hx + 2, hy + 10, false);
        decal(&blush, hx + w - 5, hy + 10, false);
    }

    if (!back) {
        face(s, d, clock, hx, hy, turn);
        shades(s, d, hx + turn, hy);
        held(s, AX + 9, AY - 9);
        if (s->action == LP_SHOUT) {
            part(&h_megaphone, AX + 5, hy + d->mouth_y - 2, false);
        }
    }
    clothes(s, AX, hy, hy + d->mouth_y + 4, true);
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
    if (s->species == LP_HAM && s->extra > 0) { /* stuffed cheeks */
        part(&cheek, hx + 2 - s->extra, hy + 8, false);
        part(&cheek, hx + width(d->head) - 6 + s->extra, hy + 8, true);
    }
    part(back ? d->head_back : d->head, hx, hy, false);
    topping(s, clock, AX, hy);
    clothes(s, AX, hy, hy + d->head->h - 1, true);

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
    shades(s, d, hx, hy);
    held(s, AX + (s->action == LP_WAVE ? 12 : 7), hy + d->mouth_y - (s->action == LP_WAVE ? 5 : 1));

    if (s->action == LP_WAVE) { /* hello! */
        part(foot, AX + 9 + (int)((clock >> 1) & 1), AY - 12 - (int)((clock >> 1) & 1) * 2, false);
    } else if (s->action == LP_PHOTO || s->action == LP_STRETCH) {
        int up = s->action == LP_STRETCH ? 16 : 11;
        part(foot, AX - 13, AY - up, false);
        part(foot, AX + 9, AY - up, false);
    } else if (s->action == LP_COVER && s->emote == LP_MUTE) { /* a paw on the lips */
        part(foot, AX - 2, hy + d->mouth_y, false);
    } else if (s->action == LP_COVER) { /* both on the ears */
        part(foot, hx + 1, hy + 3, false);
        part(foot, hx + width(d->head) - 6, hy + 3, false);
    } else if (s->action == LP_SHOUT) {
        part(&h_megaphone, AX + 6, hy + d->mouth_y - 3, false);
    } else if (s->action == LP_GROOM) { /* licking a paw */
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
    bool moving = s->action == LP_WALK || s->action == LP_RUN || s->action == LP_SPECIAL ||
                  s->action == LP_DIG;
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
    if (s->species == LP_HAM && s->extra > 0) {
        part(&cheek, hx + w - 9 + s->extra, hy + 7, true);
    }
    part(d->side_head, hx, hy, false);
    topping(s, clock, hx + w / 2 - (s->species == LP_CAPY ? 2 : 0), hy);
    clothes(s, hx + w / 2 - (s->species == LP_CAPY ? 2 : 0), hy, hy + d->side_head->h - 1, false);

    enum eyes e = expression(s, clock);
    int look = s->look == LP_LOOK_UP ? -1 : s->look == LP_LOOK_DOWN ? 1 : 0;
    small_eye(e, hx + d->side_eye_x, hy + d->side_eye_y + look);
    if (d->side_eye2_x) {
        small_eye(e, hx + d->side_eye2_x, hy + d->side_eye_y + look);
    }

    if (s->wear == LP_GLASSES) {
        int from = hx + d->side_eye_x - 1, to = from + (d->side_eye2_x ? 9 : 5);
        for (int x = from; x <= to; x++) {
            put(x, hy + d->side_eye_y, x == from + 1 ? LIT : DARK);
            put(x, hy + d->side_eye_y + 1, DARK);
        }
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

    held(s, hx + w, hy + d->side_head->h - 5);
    if (s->action == LP_SWIPE) {
        part(s->species == LP_FROG ? &paw_frog : &paw, AX + 9 + (s->t & 1), AY - 7, false);
    }
}

static void compose_sleep(const struct lp_pose *s, const struct look_def *d, uint32_t clock) {
    int breath = (int)((clock / 9) & 1);

    if (s->species == LP_BANANA && s->action != LP_LOAF) { /* tucked back into its peel */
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
        shut.look = s->action == LP_LOAF ? s->look : LP_AHEAD;
        face(&shut, d, clock, AX - 10, hy, 0);
        clothes(s, AX, hy, hy + 10, true);
        return;
    }
    if (s->species == LP_TAMA) { /* a blob melts into a puddle */
        part(&tama_body, AX - 10, AY - tama_body.h + 1, false);
        struct lp_pose shut = *s;
        shut.look = s->action == LP_LOAF ? s->look : LP_AHEAD;
        face(&shut, d, clock, AX - 10, AY - tama_body.h + 1, 0);
        clothes(s, AX, AY - tama_body.h + 1, AY - 4, true);
        return;
    }

    part(d->side, AX - 2, AY - d->side->h + 1 - breath, false);
    int hx = AX - width(d->head) / 2 - 4;
    int hy = AY - d->head->h + 1;
    part(d->head, hx, hy, false);
    if (s->species == LP_CAPY && !has_hat(s)) {
        part(&capy_orange, hx + 8, hy - 3, false);
    }
    clothes(s, hx + width(d->head) / 2, hy, hy + d->head->h - 1, true);
    struct lp_pose shut = *s;
    shut.look = s->action == LP_LOAF ? s->look : LP_AHEAD;
    face(&shut, d, clock, hx, hy, 0);
    shades(s, d, hx, hy);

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
                 s->action == LP_POUNCE || s->action == LP_SWIPE || s->action == LP_DIG ||
                 (s->action == LP_SPECIAL && (s->species == LP_HAM || s->species == LP_DOG)));
    if (s->species == LP_PARROT) {
        compose_parrot(s, clock);
    } else if (s->action == LP_SLEEP || s->action == LP_DOZE ||
               (s->action == LP_LOAF && s->species != LP_BANANA)) {
        compose_sleep(s, d, clock);
    } else if (s->species == LP_PENGUIN) {
        if (s->action == LP_SPECIAL || s->action == LP_SLIDE) {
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
    const int belly = AY - 4; /* plain fur, just above the paws */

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

/* ---------- toys ---------- */

/* Height of a parabola at step t of len. */
static int arc_px(int t, int len, int height) { return 4 * height * t * (len - t) / (len * len); }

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

/* The ball or whatever there is to chase: it depends on place and weather. */
static void draw_prop(struct canvas *c, const struct lp_world *w, const struct lp_back *b, bool fly,
                      bool wet, uint32_t clock) {
    int x = w->prop_x, y = w->prop_y, z = w->prop_z;
    bool windy = b->weather == LP_WIND && b->place != LP_ROOM;
    if (w->prop == LP_ROPE) { /* tug of war: taut between the two, a knot in the middle */
        for (int k = 23; k <= 41; k++) {
            if (k != LP_SCREEN_W) {
                px(c, k, y - 7 + ((k + (int)clock) % 9 == 0), 1);
                px(c, k, y - 6, (k & 1) != 0);
            }
        }
        ellipse(c, x, y - 7, 2, 3, 1, false);
        px(c, x, y - 3, 1);
        px(c, x, y - 2, 1);
    } else if (wet && w->prop == LP_BALL) { /* a big bubble to nudge around */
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
        if (b->weather == LP_SNOW && b->place != LP_ROOM) { /* a snowball */
            ellipse(c, x, y - 3 - z, 4, 4, 0, false);
            ellipse(c, x, y - 3 - z, 3, 3, 1, false);
            px(c, x + 1 - (w->prop_frame & 1), y - 2 - z, 0);
        } else if (b->place == LP_BEACH || b->place == LP_ROOM) { /* beach ball, ball of wool */
            ellipse(c, x, y - 4 - z, 5, 5, 0, false);
            ring(c, x, y - 4 - z, 4, 4, 1);
            for (int k = -3; k <= 3; k++) {
                int bend = (k * k) / 4 - 2;
                px(c, x + ((w->prop_frame & 1) ? k : bend), y - 4 - z + ((w->prop_frame & 1) ? bend : k), 1);
                px(c, x + ((w->prop_frame & 1) ? k : -bend), y - 4 - z + ((w->prop_frame & 1) ? -bend : k), 1);
            }
            for (int k = 0; k < 10 && b->place == LP_ROOM; k++) { /* it unwinds */
                px(c, x - 5 - k, y - ((k / 2) & 1), 1);
            }
        } else {
            stamp(c, roll[w->prop_frame & 3], x - 3, y - 7 - z);
        }
    } else if (w->prop == LP_CRITTER) {
        bool flap = (clock & 1) != 0;
        px(c, x, y, 1); /* its shadow */
        if (windy) { /* a leaf */
            int k = (int)(clock / 2) & 1;
            ellipse(c, x, y - z - 2, 3 - k, 1 + k, 0, false);
            hline(c, x - 2 + k, x + 2 - k, y - z - 2, 1);
            hline(c, x - 1, x + 1, y - z - 3 + k * 2, 1);
            px(c, x + 3 - k, y - z - 1 - k * 3, 1);
        } else if (b->place == LP_BEACH) { /* a crab, scuttling sideways */
            int cy = y - 2;
            ellipse(c, x, cy, 5, 3, 0, false);
            ellipse(c, x, cy, 3, 1, 1, false);
            px(c, x - 1, cy - 2, 1);
            px(c, x + 1, cy - 2, 1);
            px(c, x - 4, cy - 2 + flap, 1);
            px(c, x - 5, cy - 3 + flap, 1);
            px(c, x + 4, cy - 1 - flap, 1);
            px(c, x + 5, cy - 2 - flap, 1);
            px(c, x - 3 + flap, cy + 2, 1);
            px(c, x + 3 - flap, cy + 2, 1);
        } else if (b->place == LP_ROOM) { /* a wind-up mouse */
            ellipse(c, x, y - 2, 4, 2, 1, false);
            px(c, x + 3, y - 4, 1);
            px(c, x + 2, y - 3, 0);
            for (int k = 0; k < 5; k++) {
                px(c, x - 5 - k, y - 1 - ((k + flap) / 2 & 1), 1);
            }
        } else if (lp_is_night(b->hour) && !fly) { /* a firefly */
            ellipse(c, x, y - z - 2, 1, 1, 1, false);
            if (clock % 8 < 5) {
                ring(c, x, y - z - 2, 4, 4, 1);
            }
        } else if (fly) {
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
    int bites = s->t < 12 ? 0 : (s->t - 12) / 8;
    if (bites >= 3) {
        return;
    }
    if (s->t < 12 && s->species != LP_BETTA) { /* thrown in a high arc, caught in mid-air */
        int left = 12 - s->t, from = s->x % LP_SCREEN_W < 16 ? 24 : -24;
        int fx = s->x + from * left / 12, fy = s->y - 14 - s->z - (s->t * left * 3) / 4 + left * 2;
        stamp(c, sn, fx - width(sn) / 2, fy - sn->h / 2);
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
    static const struct lp_sprite *const icons[LP_EMOTE_COUNT] = {
        NULL,      &ico_heart, &ico_bang, &ico_quest, &ico_note,
        &ico_sweat, &ico_bolt,  &ico_batt,  &ico_mute, &ico_angry, &ico_star};
    const struct lp_sprite *icon = s->emote < LP_EMOTE_COUNT ? icons[s->emote] : NULL;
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
    if (s->emote == LP_BOLT || s->emote == LP_BATTERY || s->emote == LP_QUESTION ||
        s->emote == LP_MUTE) {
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

/* drops and crumbs fly up and fall down again */
static void spray(struct lp_fx *fx, int x, int y, int n);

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

static void spray(struct lp_fx *fx, int x, int y, int n) {
    for (int i = 0; i < n; i++) {
        int dx = i * 5 / imax(1, n - 1) - 2;
        particle(fx, P_CRUMB, x + dx * 3, y, dx, -3 - (i & 1), 7);
    }
}

static void sparkle(struct lp_fx *fx, int x, int y, int r) {
    for (int i = 0; i < 6; i++) {
        int a = i * 16 / 6;
        particle(fx, P_SPARK, x + circ_x(a, r), y + circ_y(a, r), circ_x(a, 2), circ_y(a, 2), 5);
    }
}

static void pet_fx(struct lp_fx *fx, const struct lp_scene *scene, const struct lp_pose *s,
                   int slot) {
    uint32_t clock = fx->clock + (uint32_t)slot * 2;
    bool moving = s->action == LP_WALK || s->action == LP_RUN || s->action == LP_SLIDE;
    const struct lp_back *b = &scene->back;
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
    if (b->place == LP_ROOM) { /* no muddy paws in here */
        dx = dy = 0;
    }
    if (moving && s->z == 0 && dx * dx + dy * dy >= 36) {
        int side = (fx->pet[slot].foot ^= 1) ? 2 : -2;
        bool vertical = iabs(dy) > iabs(dx);
        fx->prints[fx->next_print].x = (int16_t)(s->x + (vertical ? side : 0));
        fx->prints[fx->next_print].y = (uint8_t)iclamp(s->y + (vertical ? 0 : side / 2), 0, 127);
        fx->prints[fx->next_print].ttl = 36;
        fx->next_print =
            (uint8_t)((fx->next_print + 1) % (sizeof(fx->prints) / sizeof(fx->prints[0])));
        fx->pet[slot].print_x = s->x;
        fx->pet[slot].print_y = s->y;
    }

    if ((s->action == LP_RUN || s->action == LP_SLIDE) && !airborne && (clock & 1)) { /* dust kicked up behind */
        int bx = s->facing == LP_LEFT ? 9 : s->facing == LP_RIGHT ? -9 : (clock & 2 ? 5 : -5);
        int by = s->facing == LP_UP ? 2 : s->facing == LP_DOWN ? -10 : -1;
        particle(fx, P_DUST, s->x + bx, s->y + by, bx > 0 ? 1 : -1, -1, 4);
    }
    if (fx->pet[slot].z > 2 && s->z == 0 && s->action != LP_SPECIAL) { /* touch down */
        fx->pet[slot].land = 2;
        if (b->mark == LP_PUDDLE && iabs(s->x + scene->world.cam - b->mark_x) < 12 && iabs(s->y - b->mark_y) < 9) {
            spray(fx, s->x, s->y - 2, 7); /* splash! */
        }
        for (int i = -1; i <= 1; i += 2) {
            particle(fx, P_DUST, s->x + i * 8, s->y, i * 2, 0, 4);
            particle(fx, P_DUST, s->x + i * 11, s->y - 2, i, -1, 3);
        }
    }
    if (s->action == LP_DIG && (clock % 3) == 0) { /* earth, sand, snow - or just dust */
        int ahead = s->facing == LP_LEFT ? -9 : 9;
        if (scene->world.prop == LP_ROPE) {
            particle(fx, P_DUST, s->x - ahead, s->y, ahead > 0 ? -1 : 1, 0, 4);
        } else {
            particle(fx, P_CRUMB, s->x + ahead, s->y - 2, (clock & 4) ? 1 : -1, -4, 8);
            particle(fx, P_CRUMB, s->x + ahead, s->y - 1, (clock & 2) ? 2 : -2, -3, 7);
        }
    }
    if (s->action == LP_SHAKE && (clock & 1) && (b->weather == LP_RAIN || b->weather == LP_STORM)) {
        spray(fx, s->x, s->y - 14, 3);
    }
    if (s->action == LP_BLOW && (clock % 5) == 0) {
        int side = s->species == LP_BETTA ? (s->facing == LP_LEFT ? -15 : 15) : ((clock % 10) ? 8 : -8);
        particle(fx, P_BUBBLE, s->x + side, s->y - 14, (clock % 15) ? 0 : 1, -1, 22);
    }
    if (s->action == LP_WAVE && s->carry == LP_BUCKET && s->t >= 3) { /* a good splash */
        int ahead = b->mark_x - scene->world.cam > s->x ? 1 : -1;
        for (int i = 0; i < 3; i++) {
            particle(fx, P_CRUMB, s->x + ahead * 9, s->y - 9 - i * 2, ahead * (2 + (i & 1)), -2, 6);
        }
    }
    if (s->action == LP_SHOUT && (clock % 4) == 0) {
        particle(fx, P_SPARK, s->x + 15, s->y - 15, 2, (int)(clock % 3) - 1, 4);
    }
    if (s->action == LP_DIG && s->emote == LP_STAR) {
        sparkle(fx, s->x, s->y - 14, 8);
    }
    if (s->action == LP_EAT && s->t >= 12 && (clock % 3) == 0) {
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

    int by = fx->primed ? w->cam - fx->cam : 0; /* footprints stay where they are */
    fx->cam = w->cam;
    for (unsigned i = 0; i < sizeof(fx->prints) / sizeof(fx->prints[0]) && by; i++) {
        fx->prints[i].x = (int16_t)(fx->prints[i].x - by);
        fx->prints[i].ttl = iabs(by) > 24 ? 0 : fx->prints[i].ttl; /* somewhere else */
    }
    for (unsigned i = 0; i < sizeof(fx->parts) / sizeof(fx->parts[0]) && by; i++) {
        fx->parts[i].x = (int16_t)(fx->parts[i].x - by);
    }
    for (int i = 0; i < LP_MAX_PETS && by; i++) {
        fx->pet[i].x = (int16_t)(fx->pet[i].x - by);
        fx->pet[i].print_x = (int16_t)(fx->pet[i].print_x - by);
    }
    fx->prop_x = (int16_t)(fx->prop_x - by);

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
            fx->pet[i].extra = s->extra;
        } else if (here && s->action != LP_HIDE &&
                   (iabs(s->x - fx->pet[i].x) > 14 || iabs(s->y - fx->pet[i].y) > 20)) {
            sparkle(fx, fx->pet[i].x, fx->pet[i].y - 12, 8); /* gone here, back there */
            sparkle(fx, s->x, s->y - 12, 10);
        }
        if (here && s->species == LP_TAMA && fx->pet[i].extra != s->extra) { /* abracadabra */
            sparkle(fx, s->x, s->y - 12, 10);
            sparkle(fx, s->x, s->y - 12, 5);
        }
        fx->pet[i].extra = s->extra;
        fx->pet[i].x = s->x;
        fx->pet[i].y = s->y;
        if (here) {
            if (s->emote == LP_BOLT && fx->clock % 6 == 0) { /* charging! */
                sparkle(fx, s->x, s->y - 11, 11);
            }
            pet_fx(fx, scene, s, i);
        }
    }

    if (fx->primed && w->prop != fx->prop) {
        if (w->prop == LP_BALL) {
            sparkle(fx, w->prop_x, w->prop_y - 3, 2);
        } else if ((fx->prop == LP_BALL || fx->prop == LP_CRITTER) && w->prop != LP_ROPE) {
            sparkle(fx, fx->prop_x, fx->prop_y - fx->prop_z - 3, 2);
        }
    }
    /* the visitor's clock runs here and is only set right when it is far off */
    const struct lp_back *b = &scene->back;
    int coarse = b->visit_t * 32;
    if (b->visitor != fx->visitor) {
        fx->visitor = b->visitor;
        fx->visit_t = (uint16_t)coarse;
    } else if (++fx->visit_t < coarse || fx->visit_t >= coarse + 64) {
        fx->visit_t = (uint16_t)coarse;
    }
    if (fx->primed && b->mark != fx->mark &&
        (b->mark == LP_CHEST || b->mark == LP_GIFT || b->mark == LP_GIFT_OPEN ||
         b->mark == LP_SNOWMAN || b->mark == LP_CASTLE || b->mark == LP_BUSH)) {
        sparkle(fx, b->mark_x - w->cam, b->mark_y - 6, 8);
    }
    if (fx->primed && b->mark == LP_BLAZE_3 && fx->mark != LP_BLAZE_3) {
        fx->strike = 7; /* lightning */
    } else if (b->mark < fx->mark && fx->mark >= LP_BLAZE_1 && fx->mark <= LP_BLAZE_3) {
        spray(fx, b->mark_x - w->cam, b->mark_y - 8, 9); /* hiss */
    }
    fx->strike -= fx->strike > 0;
    fx->close_t = w->close ? (uint8_t)imin(fx->close_t + 1, 200) : 0;
    fx->mark = b->mark;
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
 *  The betta: a halfmoon male. Its fins are fans of rays that fork towards a
 *  ruffled rim, drawn point by point so that they can open, close and ripple.
 *  It lives alone in its own water landscape.
 * ========================================================================= */

#define FW 32
#define FH 44
#define FX0 19 /* body centre inside the buffer; the fish faces right */
#define FY0 22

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

/* Sine of 0..90 degrees in 32 steps, times 127. A full turn has 128 steps,
 * counted from straight ahead (the mouth) over the back to the tail. */
static const int8_t SINE[33] = {0,  6,  12, 19,  25,  31,  37,  43,  49,  54,  60,
                                65, 71, 76, 81,  85,  90,  94,  98,  102, 106, 109,
                                112, 115, 117, 120, 122, 123, 125, 126, 126, 127, 127};

static int sine(int a) {
    a &= 127;
    int k = a & 63;
    int v = SINE[k <= 32 ? k : 64 - k];
    return a < 64 ? v : -v;
}

/* A fan of rays. It is rooted on the line from (x0, y0) to (x1, y1), its first
 * ray points in direction from, the last one in direction to. */
struct fan {
    int8_t x0, y0, x1, y1;
    int16_t from, to;
    uint8_t length[5]; /* of the rays, evenly spaced from first to last */
    uint8_t rays;
};

#define FAN_STEPS 64

static void fan(const struct fan *f, int length, uint32_t phase, int sway, bool ruffled) {
    for (int pass = 0; pass < 2; pass++) { /* the skin first, then the rays on top */
        for (int i = 0; i <= FAN_STEPS; i++) {
            int ray = i * (f->rays - 1) * 2; /* every other one only begins half way */
            int near = (ray + FAN_STEPS / 2) / FAN_STEPS;
            int off = ray - near * FAN_STEPS;
            bool on_ray = off >= 1 - f->rays && off < f->rays - 1; /* one step wide */
            if (pass == 1 && !on_ray) {
                continue;
            }
            int k = i * 4 / FAN_STEPS, part_ = i * 4 - k * FAN_STEPS;
            int tip = f->length[k] * 16;
            if (k < 4) {
                tip += (f->length[k + 1] - f->length[k]) * 16 * part_ / FAN_STEPS;
            }
            tip = tip * length / 100;
            if (ruffled) { /* the rim rises at every ray and runs along the fin */
                tip += circ_x(near * 8 + (int)phase, 14);
            }
            int a = f->from + (f->to - f->from) * i / FAN_STEPS;
            int dx = sine(a + 32), dy = -sine(a);
            int rx = f->x0 * 16 + (f->x1 - f->x0) * 16 * i / FAN_STEPS;
            int ry = f->y0 * 16 + (f->y1 - f->y0) * 16 * i / FAN_STEPS;
            for (int r = pass == 0 ? 0 : (near & 1) ? tip * 5 / 8 : 48; r <= tip; r += 8) {
                int bend = circ_x((int)phase - r / 32, sway) * r / 16; /* more at the rim */
                int x = rx + r * dx / 127 + (dy * bend) / 2032;
                int y = ry + r * dy / 127 + (dx * bend) / 2032;
                wput((x + 8 + 1024) / 16 - 64, (y + 8 + 1024) / 16 - 64, pass == 1);
            }
        }
    }
    add_fin();
}

enum fins { FINS_OPEN, FINS_FLARED, FINS_TRAILING, FINS_FOLDED };

static void betta_fins(uint32_t phase, enum fins how) {
    /* how far the tail opens to either side, in steps of a 128th turn */
    static const uint8_t half_moon[] = {
        [FINS_OPEN] = 32, [FINS_FLARED] = 36, [FINS_TRAILING] = 26, [FINS_FOLDED] = 17};
    static const uint8_t length[] = {
        [FINS_OPEN] = 100, [FINS_FLARED] = 104, [FINS_TRAILING] = 100, [FINS_FOLDED] = 82};
    bool moving = how == FINS_OPEN || how == FINS_TRAILING;
    int sway = how == FINS_FOLDED ? 0 : moving ? 24 : 8;
    int lean = how == FINS_TRAILING ? 6 : how == FINS_FOLDED ? 12 : 0; /* towards the tail */

    struct fan tail = {-5, -2, -5, 2, (int16_t)(64 - half_moon[how]), (int16_t)(64 + half_moon[how]),
                       {16, 15, 12, 15, 16}, 7};
    struct fan back = {4, -4, -6, -3, (int16_t)(29 + lean), (int16_t)(38 + lean), {7, 12, 15, 17, 15}, 4};
    struct fan belly = {5, 4, -6, 2, (int16_t)(99 - lean), (int16_t)(90 - lean), {6, 12, 15, 16, 15}, 4};
    fan(&tail, length[how], phase, sway, true);
    fan(&back, length[how], phase + 5, sway / 2, true);
    fan(&belly, length[how], phase + 9, sway / 2, true);

    /* two long ribbons under the chin */
    int ribbon = how == FINS_FOLDED ? 7 : how == FINS_FLARED ? 12 : 11;
    for (int r = 0; r < 2; r++) {
        for (int k = 0; k < ribbon; k++) {
            int x = 8 - 2 * r - k / 4 + (moving ? circ_x((int)phase - k + r * 5, 2) * k / 11 : 0);
            fput(x + 1, 4 + k, DARK);
            fput(x - 1, 4 + k, DARK);
            fput(x, 4 + k, LIT);
        }
    }
}

static void draw_betta(struct canvas *c, const struct lp_pose *s, uint32_t clock) {
    bool asleep = s->action == LP_SLEEP || s->action == LP_DOZE;
    bool flare = (s->action == LP_SPECIAL && s->t < 36) || s->action == LP_PHOTO; /* showing off */
    bool swimming = s->action == LP_WALK || s->action == LP_RUN || s->action == LP_DANCE;

    for (int y = 0; y < FH; y++) {
        for (int x = 0; x < FW; x++) {
            fish[y][x] = CLEAR;
        }
    }
    betta_fins(swimming ? clock * 2 : clock, asleep               ? FINS_FOLDED
                                             : flare                ? FINS_FLARED
                                             : s->action == LP_RUN ? FINS_TRAILING
                                                                   : FINS_OPEN);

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

    static const struct lp_sprite *const hats[LP_WEAR_COUNT] = { /* even the fish dresses up */
        [LP_BOW] = &w_bow,         [LP_CAP] = &w_cap,       [LP_BLOSSOM] = &w_blossom,
        [LP_PARTY_HAT] = &w_party, [LP_BEANIE] = &w_beanie, [LP_TOP_HAT] = &w_top_hat,
        [LP_WIZARD] = &w_wizard,   [LP_HALO] = &w_halo,     [LP_CROWN] = &w_crown,
    };
    const struct lp_sprite *hat = s->wear < LP_WEAR_COUNT ? hats[s->wear] : NULL;
    for (int r = 0; hat != NULL && r < hat->h; r++) {
        for (int q = 0; hat->rows[r][q]; q++) {
            if (hat->rows[r][q] != '.') {
                fput(5 - width(hat) / 2 + q, r - hat->h - 2, hat->rows[r][q] == '#' ? LIT : DARK);
            }
        }
    }

    int dir = s->facing == LP_LEFT ? -1 : 1;
    int bob = asleep ? 0 : (int)((clock / 8) & 1);
    int cx = s->x + 3 * dir;
    int cy = iclamp(s->y - s->z - (asleep ? 13 : 16) - bob, 22, 104);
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

/* Half as big: two by two pixels become one. Dark ones win, that saves the eyes. */
static bool half_size;

static void shrink(void) {
    static uint8_t small[PH][PW];
    for (int y = 0; y < PH; y++) {
        for (int x = 0; x < PW; x++) {
            int lit = 0, dark = 0;
            for (int k = 0; k < 4; k++) {
                uint8_t v = get(AX + (x - AX) * 2 + (k & 1), AY + (y - AY) * 2 - (k >> 1));
                lit += v == LIT;
                dark += v == DARK;
            }
            small[y][x] = lit + dark < 2 ? CLEAR : lit >= 2 && dark < 3 ? LIT : DARK;
        }
    }
    for (int y = 0; y < PH; y++) {
        for (int x = 0; x < PW; x++) {
            pet_buf[y][x] = small[y][x];
        }
    }
}

/* Nose to the glass: twice as big, only the middle fits. */
static void close_up(struct canvas *c, const struct lp_pose *pose, int middle, int up, uint32_t clock) {
    struct lp_pose s = *pose;
    s.action = LP_SIT;
    s.facing = lp_in_profile(s.species) ? LP_RIGHT : LP_DOWN;
    s.carry = LP_NO_CARRY;
    s.look = (clock / 9) % 4 == 1 ? LP_LOOK_LEFT : (clock / 9) % 4 == 3 ? LP_LOOK_RIGHT : LP_AHEAD;
    if (s.species == LP_TAMA && s.extra > 0) {
        s.species = (uint8_t)(s.extra - 1);
    }
    compose(&s, clock);
    int top = LP_SCREEN_H - 2 * (AY + 1) + up, left = middle - 2 * AX + (s.species == LP_PARROT ? -2 : 0);
    for (int y = 0; y < 2 * PH; y++) {
        for (int x = -1; x <= 2 * PW; x++) {
            uint8_t v = x < 0 || x >= 2 * PW ? CLEAR : get(x / 2, y / 2);
            if (v != CLEAR) {
                px(c, left + x, top + y, v == LIT);
            } else if (get((x + 2) / 2 - 0, y / 2) != CLEAR || (x > 1 && get((x - 2) / 2, y / 2) != CLEAR) ||
                       get(x / 2, (y + 2) / 2) != CLEAR) {
                px(c, left + x, top + y, 0);
            }
        }
    }
    for (int i = 0; i < 5; i++) { /* its breath on the glass */
        int a = (int)(clock / 6) + i * 3;
        px(c, middle + circ_x(a, 5 + i), 118 + circ_y(a, 3), (clock % 20) < 12);
    }
}

static bool moving_pose(const struct lp_pose *s) {
    return s->action == LP_WALK || s->action == LP_RUN;
}

/* Draws one pet with whatever it holds or plays with. s is adjusted to where it
 * really ends up on screen. */
static void draw_pet(struct canvas *c, struct lp_pose *s, const struct lp_world *w,
                     const struct lp_fx *fx, int slot, int tx, int ty) {
    uint32_t clock = fx->clock + (uint32_t)slot * 13; /* nobody blinks in unison */
    bool in_toy = s->action == LP_SPECIAL;

    if (s->species == LP_TAMA && s->extra > 0 && s->extra <= LP_SPECIES_COUNT && !in_toy) {
        s->species = (uint8_t)(s->extra - 1); /* in disguise */
        s->extra = 0;
    }
    if (s->action == LP_GAPE) {
        s->look = LP_LOOK_UP;
    }
    if (s->action == LP_HIDE && s->species != LP_BETTA) { /* only the tips of its ears, if anything */
        if (s->look == LP_LOOK_UP || (!w->hold && clock % 50 < 7)) {
            s->look = LP_AHEAD;
            compose(s, clock);
            blit_pet(c, s->x, s->y - 5, false, 0, s->y - 14);
        }
        lp_draw_bush(c, s->x, s->y, fx->clock);
        return;
    }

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
    bool lying = s->action == LP_SLEEP || s->action == LP_DOZE || s->action == LP_LOAF;
    bool on_back = s->z > 9 && (s->action == LP_SIT || s->action == LP_LOAF);
    if (!in_toy && !lying && !on_back) {
        ellipse(c, s->x, s->y + 1, imax(3, 10 - (s->z + hover) / 4), 2, 1, true);
    }

    int x = s->x, y = s->y - s->z - hover;
    int clip = LP_SCREEN_H + 8;
    int squash = 0;
    bool mirror = s->facing == LP_LEFT &&
                  (lp_in_profile(s->species) || s->action == LP_WALK || s->action == LP_RUN ||
                   s->action == LP_JUMP || s->action == LP_POUNCE || s->action == LP_SWIPE ||
                   s->action == LP_SPECIAL || s->action == LP_DIG || s->action == LP_SLIDE);

    switch (s->action) {
    case LP_SHAKE:
        x += (clock & 1) ? 1 : -1;
        break;
    case LP_STRETCH:
        squash = (clock % 16) < 11 ? -3 : 1;
        break;
    case LP_IDLE:
    case LP_SIT:
    case LP_LOAF:
    case LP_GAPE:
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
        x += s->emote == LP_HEART && (clock & 1); /* and purrs */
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
    if (s->species == LP_TAMA && lying) {
        squash = (s->action == LP_LOAF ? 2 : 5) + (int)((clock / 9) & 1);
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
    s->x = (int8_t)iclamp(x, -32, 95);

    compose(s, clock);
    if (half_size && !in_toy && s->action != LP_TAP) {
        shrink();
    }
    blit_pet(c, s->x, y, mirror, squash, clip);

    if (s->wear == LP_UMBRELLA && !lying) { /* held high, tipping with every step */
        const struct look_def *d = &LOOKS[s->species];
        int tall = s->species == LP_PARROT
                       ? 24
                       : d->head->h + (d->body ? d->body->h - d->overlap : 0);
        int tip = moving_pose(s) ? (int)((s->t >> 1) & 1) : 0, top = y - tall - 6 + tip;
        for (int k = top + 5; k < y - 6; k++) {
            px(c, s->x + 9, k, 1);
            px(c, s->x + 10, k, 0);
        }
        stamp(c, &w_umbrella, s->x - 8, top);
    }
    if (in_toy) {
        toy_front(c, s, clock, tx, ty, true);
    }
    if (s->action == LP_TAP) {
        bongo_keyboard(c, s, w->paws, s->x, s->y - 1);
    }
    if (s->carry == LP_CUP) { /* steam */
        for (int i = 0; i < 3; i++) {
            int k = (int)((clock + (uint32_t)i * 5) % 15);
            px(c, s->x + 5 + i * 2 + ((k / 3) & 1), y - 14 - k, 1);
        }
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
    struct canvas canvas = {.fb = fb, .ox = side * LP_SCREEN_W, .left = -1000};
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
    const struct lp_back *b = &scene->back;
    const int cam = w->cam, mark_x = b->mark_x - cam;
    const bool rests = !wet && cam == lp_place_origin(b->place); /* or are they on their way? */
    if (w->quake) { /* the whole world shakes */
        c->ox += (clock & 1) ? 1 : -1;
    }
    half_size = w->tiny;
    lp_draw_backdrop(c, scene, clock, wet);
    if (lp_mark_is_flat(b->mark)) {
        lp_draw_mark(c, b->mark, mark_x, b->mark_y, rests, clock);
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
        toy[i] = rests && here[i] && (i < toys_on_show(linked) || pose[i].action == LP_SPECIAL);

        if (!rests) {
            continue;
        }
        int bx, by;
        bed_spot(i, side, linked, &bx, &by);
        bool used = b->place == LP_ROOM && here[i]; /* everybody has one, at home */
        for (int k = 0; k < LP_MAX_PETS; k++) {
            const struct lp_pose *o = &scene->pet[k];
            used |= b->place == LP_ROOM && ((w->present >> k) & 1) && iabs(o->x - bx) < 5 && iabs(o->y - by) < 5 &&
                    (o->action == LP_SLEEP || o->action == LP_DOZE);
        }
        if (used) {
            stamp(c, &bed, bx - 11, by - 4);
        }
    }
    for (int i = 0; i < TANK_LEAVES && wet; i++) {
        leaf_bed(c, lp_tank_leaf(i) - cam, 114);
    }
    for (int k = 0; k < LP_PLACE_COUNT && !wet && !rests; k++) {
        int from = lp_place_origin((uint8_t)k) - cam; /* toys and bed wait in every place */
        if (from <= -2 * LP_SCREEN_W || from >= 2 * LP_SCREEN_W) {
            continue;
        }
        for (int i = 0; i < LP_MAX_PETS && k == LP_ROOM; i++) {
            int bx, by;
            bed_spot(i, side, linked, &bx, &by);
            if (here[i]) {
                stamp(c, &bed, bx - 11 + from, by - 4);
            }
        }
        for (int i = 0; i < toys_on_show(linked); i++) {
            if (here[i]) {
                struct lp_pose idle = {.species = pose[i].species};
                toy_back(c, &idle, clock, tx[i] + from, ty[i]);
                toy_front(c, &idle, clock, tx[i] + from, ty[i], false);
            }
        }
    }
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (toy[i]) {
            toy_back(c, &pose[i], clock, tx[i], ty[i]);
        }
    }

    /* everything that stands up, back to front */
    enum { D_TOY, D_PROP, D_PET, D_MARK, D_VISITOR, D_TWIN };
    struct {
        int16_t order;
        uint8_t kind, slot;
    } draw[2 * LP_MAX_PETS + 4];
    int n = 0;
#define QUEUE(y_, kind_, slot_)                                                                    \
    do {                                                                                           \
        int16_t order_ = (int16_t)((y_)*8 + (kind_));                                              \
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
    if (w->prop == LP_BALL || w->prop == LP_CRITTER || w->prop == LP_ROPE) {
        QUEUE(w->prop_y + (w->prop == LP_ROPE), D_PROP, 0);
    }
    if (b->mark != LP_NO_MARK && !lp_mark_is_flat(b->mark)) {
        QUEUE(b->mark_y, D_MARK, 0);
    }
    if (b->visitor != LP_NOBODY) {
        int vx, vy;
        lp_visit_spot(b->visitor, fx->visit_t, b->aim, &vx, &vy);
        QUEUE(b->visitor == LP_GHOST ? LP_SCREEN_H : vy, D_VISITOR, 0); /* ghosts float in front */
    }
    struct lp_pose twin = {0};
    if (w->twin > 0 && w->twin <= LP_MAX_PETS && here[w->twin - 1]) { /* a double next door */
        twin = pose[w->twin - 1];
        if (linked) {
            twin.x = (int8_t)(twin.x < LP_SCREEN_W ? twin.x + LP_SCREEN_W : twin.x - LP_SCREEN_W);
        } else {
            twin.y = (uint8_t)(twin.y > 76 ? twin.y - 34 : twin.y + 34);
        }
        twin.emote = LP_NO_EMOTE;
        if (twin.action != LP_SPECIAL) {
            QUEUE(twin.y, D_TWIN, w->twin - 1);
        }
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
            draw_prop(c, w, b, fly, wet, clock);
        } else if (draw[k].kind == D_MARK) {
            lp_draw_mark(c, b->mark, mark_x, b->mark_y, rests, clock);
        } else if (draw[k].kind == D_VISITOR) {
            c->ox += cam - w->anchor; /* it passes by there, wherever the camera is now */
            lp_draw_visitor(c, b, fx);
            c->ox -= cam - w->anchor;
        } else if (draw[k].kind == D_TWIN) {
            draw_pet(c, &twin, w, fx, i, tx[i], ty[i]);
        } else if (w->close != i + 1) {
            draw_pet(c, &pose[i], w, fx, i, tx[i], ty[i]);
        }
    }
    if (w->prop == LP_LASER) {
        draw_laser(c, w, clock);
    }

    for (int i = 0; i < LP_MAX_PETS && w->marked; i++) { /* selected: marching ants */
        if (!here[i]) {
            continue;
        }
        int x0 = pose[i].x - 14, x1 = pose[i].x + 14, y1 = pose[i].y + 3, y0 = y1 - 32;
        for (int k = 0; k < 29 + 33; k++) {
            bool lit = ((k + (int)clock) & 3) < 2;
            if (k < 29) {
                px(c, x0 + k, y0, lit);
                px(c, x1 - k, y1, lit);
            } else {
                px(c, x1, y0 + k - 29, lit);
                px(c, x0, y1 - k + 29, lit);
            }
        }
    }
    if (fx->strike > 1) { /* straight into the bush */
        int x = mark_x + 10, y = 6;
        for (int i = 0; y < b->mark_y - 6; i++) {
            int nx = mark_x + ((i & 1) ? 7 : -6) * (b->mark_y - y) / imax(1, b->mark_y), ny = y + 9;
            for (int k = 0; k <= 9; k++) {
                int at = x + (nx - x) * k / 9;
                hline(c, at - 1, at + 2, y + k, 0);
                hline(c, at, at + 1, y + k, 1);
            }
            x = nx;
            y = ny;
        }
        ring(c, mark_x, b->mark_y - 6, 16 - fx->strike * 2, 10 - fx->strike, 1);
    }
    lp_draw_weather(c, scene, clock, wet);
    draw_fx(c, fx);
    /* the fish is drawn in a way of its own, it has no close-up */
    if (w->close > 0 && w->close <= LP_MAX_PETS && here[w->close - 1] &&
        scene->pet[w->close - 1].species != LP_BETTA) {
        const struct lp_pose *s = &scene->pet[w->close - 1];
        close_up(c, s, (s->x < LP_SCREEN_W ? 0 : LP_SCREEN_W) + 16, imax(0, 70 - fx->close_t * 14), clock);
    }
    if (w->flash) { /* through the viewfinder */
        int left = side * LP_SCREEN_W, right = left + LP_SCREEN_W - 1;
        for (int k = 0; k < 8; k++) {
            px(c, left + k, 0, 1);
            px(c, right - k, 0, 1);
            px(c, left + k, LP_SCREEN_H - 1, 1);
            px(c, right - k, LP_SCREEN_H - 1, 1);
            px(c, left, k, 1);
            px(c, right, k, 1);
            px(c, left, LP_SCREEN_H - 1 - k, 1);
            px(c, right, LP_SCREEN_H - 1 - k, 1);
        }
        if (clock & 4) {
            ellipse(c, right - 4, 4, 1, 1, 1, false); /* REC */
        }
    }

    int sleepers = 0;
    for (int i = 0; i < LP_MAX_PETS; i++) {
        sleepers += here[i] && pose[i].action == LP_SLEEP;
    }
    int turn = sleepers ? (int)((clock / 170) % (uint32_t)sleepers) : 0; /* one dream at a time */
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (here[i] && pose[i].action == LP_SLEEP) {
            sleeping_extras(c, &pose[i], clock, i, turn-- == 0 && (clock % 170) > 100);
        } else if (here[i] && pose[i].action == LP_DOZE) {
            sleeping_extras(c, &pose[i], clock, i, false);
        }
    }
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (here[i]) {
            draw_emote(c, &pose[i], clock);
        }
    }
}
