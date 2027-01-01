/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * Sprites and the few drawing primitives of the Lily58 OLED pets. All
 * coordinates are world coordinates; the canvas is one of the two screens.
 */

#pragma once

#include <stddef.h>

#include "lily58_pet_internal.h"

struct lp_sprite {
    const char *const *rows;
    uint8_t h;
};

#define LP_SPRITE(name, ...)                                                                       \
    static const char *const name##_rows[] = {__VA_ARGS__};                                        \
    static const struct lp_sprite name = {name##_rows,                                             \
                                          (uint8_t)(sizeof(name##_rows) / sizeof(name##_rows[0]))}

struct canvas {
    uint8_t *fb;
    int ox; /* world x of the left screen edge */
    /* dissolving: with fade 1..15 only that share of the pixels is drawn, or
     * the others if rest is set */
    uint8_t fade;
    bool rest;
};

static inline void px(struct canvas *c, int x, int y, int on) {
    int lx = x - c->ox;
    if (lx < 0 || lx >= LP_SCREEN_W || y < 0 || y >= LP_SCREEN_H) {
        return;
    }
    if (c->fade && ((((x * 7 + y * 13 + x * y / 3) & 15) < c->fade) == c->rest)) {
        return;
    }
    c->fb[y * LP_SCREEN_W + lx] = (uint8_t)on;
}

static inline void hline(struct canvas *c, int x0, int x1, int y, int on) {
    for (int x = x0; x <= x1; x++) {
        px(c, x, y, on);
    }
}

static inline int width(const struct lp_sprite *s) {
    int w = 0;
    while (s->rows[0][w]) {
        w++;
    }
    return w;
}

static inline bool solid(const struct lp_sprite *s, int w, int x, int y) {
    return x >= 0 && x < w && y >= 0 && y < s->h && s->rows[y][x] != '.';
}

/* Sprite in world coordinates, top left corner, with a dark 1 px outline. */
static inline void stamp(struct canvas *c, const struct lp_sprite *s, int x, int y) {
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
static inline void ellipse(struct canvas *c, int cx, int cy, int rx, int ry, int on, bool dither) {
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

static inline void ring(struct canvas *c, int cx, int cy, int rx, int ry, int on) {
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

/* Unit circle in 16 steps, scaled by 64. */
static const int8_t COS16[16] = {64, 59, 45, 24, 0, -24, -45, -59, -64, -59, -45, -24, 0, 24, 45, 59};
static inline int circ_x(int a, int r) { return COS16[a & 15] * r / 64; }
static inline int circ_y(int a, int r) { return COS16[(a + 12) & 15] * r / 64; }

/* ---------- lily58_pet_scenery.c ---------- */

void lp_draw_backdrop(struct canvas *c, const struct lp_scene *scene, const struct lp_fx *fx,
                      bool wet);
void lp_draw_weather(struct canvas *c, const struct lp_back *back, uint32_t clock, bool wet);
void lp_draw_mark(struct canvas *c, const struct lp_back *back, uint32_t clock);
void lp_draw_visitor(struct canvas *c, const struct lp_back *back, const struct lp_fx *fx);
void lp_draw_bush(struct canvas *c, int x, int y, uint32_t clock);
static inline bool lp_mark_is_flat(uint8_t mark) { return mark == LP_PUDDLE || mark == LP_PEEL; }
