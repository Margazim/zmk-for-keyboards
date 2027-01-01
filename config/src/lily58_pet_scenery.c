/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * Draws the world of the Lily58 OLED pets: places, sky, weather, the growing
 * garden, things on the ground and visitors. Both halves get the same few
 * numbers (struct lp_back) and work out the details by themselves.
 */

#include <stddef.h>

#include "lily58_pet_canvas.h"
#include "lily58_pet_scenery_art.h"

#define ENTRIES(a) ((int)(sizeof(a) / sizeof((a)[0])))

static void dots(struct canvas *c, const uint8_t (*at)[2], int n) {
    for (int i = 0; i < n; i++) {
        px(c, at[i][0], at[i][1], 1);
    }
}

static void line(struct canvas *c, int x0, int y0, int x1, int y1) {
    int steps = imax(1, imax(iabs(x1 - x0), iabs(y1 - y0)));
    for (int i = 0; i <= steps; i++) {
        px(c, x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps, 1);
    }
}

/* =========================================================================
 *  The sky
 * ========================================================================= */

static void sun(struct canvas *c, int x, int y, uint32_t clock) {
    for (int i = 0; i < 8; i++) { /* rays, turning slowly */
        int a = i * 2 + (int)((clock / 12) & 1);
        px(c, x + circ_x(a, 7), y + circ_y(a, 7), 1);
        px(c, x + circ_x(a, 6), y + circ_y(a, 6), 1);
    }
    ellipse(c, x, y, 4, 4, 0, false);
    ellipse(c, x, y, 3, 3, 1, false);
}

static void moon(struct canvas *c, int x, int y) {
    ellipse(c, x, y, 5, 5, 1, false);
    ellipse(c, x + 3, y - 1, 4, 4, 0, false);
}

static void stars(struct canvas *c, uint32_t clock, int lowest) {
    static const uint8_t at[][2] = {{3, 3},  {9, 10}, {14, 2}, {20, 7}, {27, 3}, {30, 11}, {35, 5},
                                    {40, 1}, {44, 9}, {50, 4}, {55, 12}, {60, 6}, {62, 1}};
    for (int i = 0; i < ENTRIES(at); i++) {
        int x = at[i][0], y = at[i][1];
        uint32_t k = (clock + (uint32_t)i * 17) % 60;
        if (y > lowest || k < 4) {
            continue;
        }
        px(c, x, y, 1);
        if (k < 9) { /* twinkle */
            px(c, x - 1, y, 1);
            px(c, x + 1, y, 1);
            px(c, x, y - 1, 1);
            px(c, x, y + 1, 1);
        }
    }
}

static bool cloudy(uint8_t weather) {
    return weather == LP_RAIN || weather == LP_SNOW || weather == LP_STORM;
}

static void sky(struct canvas *c, const struct lp_back *b, uint32_t clock) {
    int hour = b->hour;
    if (cloudy(b->weather)) {
        for (int i = 0; i < 4; i++) {
            int x = (int)((clock / 14 + (uint32_t)i * 21) % 84) - 16;
            stamp(c, &s_cloud, x, (i & 1) ? 1 : 4);
        }
        return;
    }
    if (lp_is_night((uint8_t)hour)) {
        stars(c, clock, 13);
        moon(c, 2 + (hour - 42) * 60 / 21, 7);
    } else if (lp_is_dusk((uint8_t)hour)) { /* low above the horizon */
        int x = hour < 4 ? 8 : 55, sink = hour < 4 ? 3 - hour : hour - 38;
        for (int dy = -5; dy <= 0; dy++) {
            for (int dx = -5; dx <= 5; dx++) {
                if (dx * dx + dy * dy <= 27 && (dy > -2 ? (dy & 1) == 0 : true)) {
                    px(c, x + dx, 13 + dy + sink, 1);
                }
            }
        }
        stars(c, clock, 5);
    } else {
        int k = hour - 4;
        sun(c, 2 + k * 60 / 33, 8 - (k > 8 && k < 26), clock);
        stamp(c, &s_cloud, (int)((clock / 25) % 110) - 20, 5);
    }
    if (b->weather == LP_RAINBOW) {
        for (int band = 0; band < 3; band++) {
            int r = 29 - band * 4;
            for (int x = 32 - r; x <= 32 + r; x++) {
                int y = 0;
                while (y * y + (x - 32) * (x - 32) < r * r) {
                    y++;
                }
                px(c, x, 32 - y, 1);
                if (band != 1) {
                    px(c, x, 33 - y, 1);
                }
            }
        }
    }
}

/* =========================================================================
 *  Places
 * ========================================================================= */

static void meadow(struct canvas *c, const struct lp_back *b, uint32_t clock) {
    static const uint8_t tufts[][2] = {{2, 24},  {21, 33}, {5, 78},  {23, 96},  {3, 121},
                                       {38, 26}, {55, 47}, {35, 68}, {53, 88},  {40, 124}};
    static const uint8_t flowers[][2] = {{26, 24}, {10, 102}, {45, 40}, {52, 108}};
    static const uint8_t pebbles[][2] = {{14, 68}, {27, 112}, {36, 92}, {57, 27}};
    static const uint8_t hills[32] = {3, 3, 3, 2, 2, 2, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1,
                                      1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5, 4, 4, 4};
    uint32_t pace = b->weather == LP_WIND || b->weather == LP_STORM ? 2 : 9;

    for (int x = 0; x < 2 * LP_SCREEN_W; x++) {
        int y = 15 + hills[(x + 5) & 31];
        for (int up = 0; up < y; up++) { /* the sun sets behind the hills */
            if (up >= 13) {
                px(c, x, y + up - 12, 0);
            }
        }
        px(c, x, y, 1);
        px(c, x, y + 2, (x & 3) == 0);
    }
    for (int i = 0; i < ENTRIES(tufts); i++) {
        bool sway = ((clock / pace + (uint32_t)i * 3) % 7) < (pace == 2 ? 4u : 2u);
        int x = tufts[i][0], y = tufts[i][1]; /* three blades and a base */
        for (int k = -3; k <= 3; k += 3) {
            px(c, x + 3 + k + (sway && k > -3), y, 1);
            px(c, x + 3 + k * 2 / 3, y + 1, 1);
        }
        hline(c, x + 2, x + 4, y + 2, 1);
    }
    for (int i = 0; i < ENTRIES(flowers); i++) {
        ring(c, flowers[i][0] + 1, flowers[i][1] + 1, 1, 1, 1);
    }
    for (int i = 0; i < ENTRIES(pebbles); i++) {
        hline(c, pebbles[i][0] + 1, pebbles[i][0] + 2, pebbles[i][1], 1);
        hline(c, pebbles[i][0], pebbles[i][0] + 3, pebbles[i][1] + 1, 1);
    }
}

static void beach(struct canvas *c, uint32_t clock) {
    static const uint8_t sand[][2] = {{4, 34},  {12, 41}, {23, 37}, {29, 66}, {7, 70},  {18, 83},
                                      {3, 99},  {26, 92}, {13, 124}, {38, 33}, {47, 39}, {58, 46},
                                      {36, 79}, {52, 72}, {60, 97}, {41, 95}, {34, 120}, {56, 125}};
    static const uint8_t wave[8] = {0, 1, 1, 2, 2, 1, 1, 0};

    hline(c, 0, 2 * LP_SCREEN_W - 1, 11, 1); /* the horizon */
    stamp(c, &s_boat, 6 + (int)((clock / 90) % 50), 4);
    for (int row = 0; row < 3; row++) {
        for (int x = 0; x < 2 * LP_SCREEN_W; x++) {
            int k = (x + (int)(clock / 6) * ((row & 1) ? 1 : -1) + row * 5) & 15;
            if (k < 6) {
                px(c, x, 14 + row * 3 + (k == 0 || k == 5), 1);
            }
        }
    }
    int tide = (int)((clock / 8) % 8); /* foam licking up the sand */
    for (int x = 0; x < 2 * LP_SCREEN_W; x++) {
        int y = 24 + wave[tide] + wave[(x / 3) & 7] / 2;
        px(c, x, y, 1);
        px(c, x, y + 1, (x & 3) == (tide & 3));
    }
    dots(c, sand, ENTRIES(sand));
    stamp(c, &s_shell, 25, 46);
    stamp(c, &s_starfish, 2, 104);
    stamp(c, &s_shell, 36, 106);
    stamp(c, &s_starfish, 55, 30);
}

static void forest(struct canvas *c, const struct lp_back *b, uint32_t clock) {
    static const int8_t firs[][2] = {{-4, 5}, {18, 7}, {28, 4}, {50, 5}, {7, 9}, {39, 9}};
    static const uint8_t ferns[][2] = {{2, 34}, {22, 72}, {4, 88}, {56, 46}, {35, 62}, {54, 100}};
    static const uint8_t needles[][2] = {{12, 32}, {28, 40}, {8, 66}, {25, 100}, {15, 125},
                                         {40, 36}, {60, 68}, {38, 84}, {45, 125}, {33, 104}};
    bool windy = b->weather == LP_WIND || b->weather == LP_STORM;
    for (int i = 0; i < ENTRIES(firs); i++) {
        int lean = windy ? (int)((clock / 3 + (uint32_t)i) & 1) : 0;
        stamp(c, &s_fir, firs[i][0] + lean, firs[i][1]);
    }
    for (int i = 0; i < ENTRIES(ferns); i++) {
        stamp(c, &s_fern, ferns[i][0], ferns[i][1]);
    }
    for (int i = 0; i < ENTRIES(needles); i++) {
        px(c, needles[i][0], needles[i][1], 1);
        px(c, needles[i][0] + 1, needles[i][1] - 1, 1);
    }
    stamp(c, &s_mushroom, 26, 82);
    stamp(c, &s_mushroom, 36, 46);
}

/* The weather stays outside, behind the window on the left screen. */
static void room(struct canvas *c, const struct lp_back *b, uint32_t clock) {
    struct lp_back view = *b;
    sky(c, &view, clock);
    for (int y = 0; y < 23; y++) { /* the wall covers all but the window */
        for (int x = 0; x < 2 * LP_SCREEN_W; x++) {
            if (x < 5 || x > 27 || y < 1 || y > 17) {
                px(c, x, y, 0);
            }
        }
    }
    for (int i = 0; i < 9 && cloudy(b->weather); i++) { /* rain or snow on the pane */
        int fall = b->weather == LP_SNOW ? 1 : 3;
        int x = 6 + (i * 13) % 21, y = 2 + (int)((clock * (uint32_t)fall / 2 + (uint32_t)i * 7) % 15);
        px(c, x, y, 1);
        px(c, x, y + (fall > 1), 1);
    }
    for (int y = 1; y <= 17; y++) {
        px(c, 5, y, 1);
        px(c, 16, y, 1);
        px(c, 27, y, 1);
    }
    hline(c, 5, 27, 1, 1);
    hline(c, 5, 27, 9, 1);
    hline(c, 3, 29, 17, 1);
    hline(c, 3, 29, 18, 1);
    stamp(c, &s_frame, 35, 4);
    stamp(c, &s_clock, 53, 3);
    hline(c, 52, 60, 14, 1); /* a shelf with books */
    for (int i = 0; i < 4; i++) {
        for (int y = 10 + (i & 1); y < 14; y++) {
            px(c, 53 + i * 2, y, 1);
        }
    }
    hline(c, 0, 2 * LP_SCREEN_W - 1, 22, 1); /* skirting board */
    hline(c, 0, 2 * LP_SCREEN_W - 1, 24, 1);
    for (int row = 0; row < 7; row++) { /* floor boards */
        int y = 38 + row * 14, shift = (row * 23) % 40;
        hline(c, shift, shift + 11, y, 1);
        hline(c, shift + 30, shift + 37, y, 1);
    }
    for (int s = 0; s < 2; s++) { /* a round rug on either side */
        ring(c, 16 + s * LP_SCREEN_W, 88, 14, 9, 1);
        for (int a = 0; a < 16; a++) {
            px(c, 16 + s * LP_SCREEN_W + circ_x(a, 11), 88 + circ_y(a, 7), 1);
        }
    }
}

/* =========================================================================
 *  The garden: grows with every key you type
 * ========================================================================= */

static void tree(struct canvas *c, int x, int y, int size, uint8_t place, uint32_t clock) {
    int sway = (int)((clock / 20) & 1);
    if (place == LP_BEACH) { /* a palm */
        int h = 5 + size;
        for (int k = 0; k < h; k++) {
            px(c, x - k / 6, y - k, 1);
            px(c, x + 1 - k / 6, y - k, k % 3 != 0);
        }
        int tx = x - h / 6, r = 4 + size / 3;
        for (int k = 0; k <= r; k++) {
            int drop = k * k / (r + 1);
            px(c, tx - k, y - h - 1 + drop - 2 + sway, 1);
            px(c, tx + 1 + k, y - h - 1 + drop - 2 + sway, 1);
            px(c, tx - k, y - h + drop + 1, 1);
            px(c, tx + 1 + k, y - h + drop + 1, 1);
            px(c, tx - k / 2, y - h - 2 - k / 2, 1);
            px(c, tx + 1 + k / 2, y - h - 2 - k / 2, 1);
        }
        if (size > 11) {
            ellipse(c, tx - 2, y - h + 2, 1, 1, 1, false); /* coconuts */
            ellipse(c, tx + 3, y - h + 2, 1, 1, 1, false);
        }
        return;
    }
    if (place == LP_ROOM) { /* a pot plant on the floor */
        for (int k = 0; k < 5; k++) {
            hline(c, x - 4 + k / 2, x + 4 - k / 2, y - 4 + k, k == 0 || k == 4);
            px(c, x - 4 + k / 2, y - 4 + k, 1);
            px(c, x + 4 - k / 2, y - 4 + k, 1);
        }
        for (int k = 0; k < 4 + size; k++) {
            px(c, x, y - 5 - k, 1);
            if (k % 3 == 2) {
                int side = (k / 3) & 1 ? 1 : -1;
                for (int q = 1; q <= 4; q++) {
                    px(c, x + side * q, y - 5 - k - q / 2 + (q == 4) * sway, 1);
                    px(c, x + side * q, y - 4 - k - q / 2, q > 1);
                }
            }
        }
        return;
    }
    int trunk = 3 + size / 3, r = 3 + size / 2;
    for (int k = 0; k < trunk + 2; k++) {
        px(c, x, y - k, 1);
        px(c, x + 1, y - k, 1);
    }
    px(c, x - 1, y, 1);
    px(c, x + 2, y, 1);
    int cy = y - trunk - r + 1;
    ellipse(c, x, cy, r + 1, r, 0, false);
    ring(c, x, cy, r + 1, r, 1);
    for (int i = 0; i < 3 + size; i++) { /* leaves */
        int a = i * 5 + (i == (int)((clock / 15) % 20u)), d = (i * 3) % imax(1, r);
        px(c, x + circ_x(a, d), cy + circ_y(a, d), 1);
    }
    if (size > 9 && place != LP_FOREST) { /* apples */
        static const int8_t apple[3][2] = {{-4, 1}, {3, -3}, {2, 4}};
        for (int i = 0; i < imin(3, (size - 7) / 3); i++) {
            ellipse(c, x + apple[i][0], cy + apple[i][1], 1, 1, 1, false);
        }
    }
}

/* Twelve spots fill up first, then a tree takes over. */
static void garden(struct canvas *c, const struct lp_back *b, uint8_t place, bool wet,
                   uint32_t clock) {
    static const uint8_t beds[12][2] = {{3, 46},  {59, 62}, {28, 102}, {34, 84}, {2, 66},  {60, 110},
                                        {29, 74}, {34, 50}, {4, 94},  {59, 86}, {28, 52}, {35, 112}};
    static const uint8_t reef[12] = {10, 47, 24, 55, 15, 38, 30, 60, 4, 51, 20, 43};
    int level = b->garden;

    for (int i = 0; i < 12 && i < level; i++) {
        bool grown = level >= i + 3;
        const struct lp_sprite *s = &s_sprout;
        if (grown || wet) {
            s = wet                 ? &s_coral
                : place == LP_BEACH ? ((i & 1) ? &s_shell : &s_starfish)
                : place == LP_FOREST ? ((i & 1) ? &s_toadstools : &s_mushroom)
                : place == LP_ROOM   ? &s_pot
                : (i & 1)            ? &s_tulip
                                     : &s_daisy;
        }
        int x = wet ? reef[i] : beds[i][0], y = wet ? 125 : beds[i][1];
        stamp(c, s, x - width(s) / 2, y - s->h + 1);
    }
    if (level > 12 && !wet) {
        tree(c, 54, 44, imin(level - 12, 16), place, clock);
    }
    if (level > 24 && !wet) { /* and a second one */
        tree(c, 7, 42, level - 20, place, clock);
    }
}

/* =========================================================================
 *  Under water
 * ========================================================================= */

static void weed(struct canvas *c, int root, int h, int i, uint32_t clock) {
    for (int k = 0; k < h; k++) {
        int x = root + circ_x((int)(clock / 4) - k / 6 + i * 3, 4) * k / h;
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

static void sea_fan(struct canvas *c, int x, int size, uint32_t clock) {
    int sway = (int)((clock / 10) & 1);
    for (int a = 0; a <= 8; a++) { /* ribs, tied together by arcs */
        for (int r = 2; r <= size; r++) {
            if (a % 2 == 0 || r % 4 == 0) {
                px(c, x + circ_x(a + 8, r) + (r > size / 2) * sway, 124 + circ_y(a + 8, r), 1);
            }
        }
    }
}

static void water(struct canvas *c, const struct lp_scene *scene, uint8_t place, uint32_t clock) {
    static const uint8_t surface[8] = {0, 0, 1, 1, 2, 2, 1, 1};
    static const uint8_t weeds[][2] = {{2, 46}, {61, 24}, {6, 24}, {27, 16}, {35, 30}, {57, 54}};
    static const uint8_t bubbles[][2] = {{12, 0}, {22, 61}, {41, 30}, {50, 92}, {9, 47}};
    const struct lp_back *b = &scene->back;
    int style = place % 3; /* water plants, a reef, a wreck */
    bool night = lp_is_night(b->hour);

    for (int x = 0; x < 2 * LP_SCREEN_W; x++) {
        px(c, x, 2 + surface[(x + (int)(clock / 3)) & 7], 1);
        px(c, x, 127, 1); /* sand and gravel */
        px(c, x, 126, (x * 5 + x / 7) % 3 == 0);
        px(c, x, 125, (x * 11) % 13 == 0);
    }
    if (!night) { /* shafts of light */
        for (int i = 0; i < 3; i++) {
            int x = 10 + i * 20 + (int)((clock / 40) & 3);
            for (int k = 0; k < 34; k += 2) {
                px(c, x - k / 3, 6 + k, 1);
            }
        }
    } else { /* plankton glows */
        for (int i = 0; i < 9; i++) {
            if (((clock + (uint32_t)i * 11) % 40) < 24) {
                px(c, (i * 23 + 5) % 64 + (int)((clock / 16 + (uint32_t)i) & 1), 14 + (i * 31) % 92, 1);
            }
        }
    }

    if (style == 1) {
        sea_fan(c, 11, 20, clock);
        sea_fan(c, 52, 25, clock + 7);
        ellipse(c, 30, 124, 5, 4, 1, true); /* brain coral */
        ring(c, 30, 124, 5, 4, 1);
        ellipse(c, 39, 125, 4, 3, 1, true);
        ring(c, 39, 125, 4, 3, 1);
    } else if (style == 2) { /* an old ship on the sea bed */
        for (int x = 34; x < 64; x++) {
            int deck = 104 - (x - 34) / 5 - (x > 54 ? 4 : 0);
            px(c, x, deck, 1);
            px(c, x, deck + 1, 1);
            if ((x - 34) % 4 == 2) { /* planks, some are missing */
                for (int y = deck + 3; y < 126; y += 1 + (x % 8 == 4)) {
                    px(c, x, y, 1);
                }
            }
        }
        line(c, 34, 104, 41, 126);
        line(c, 48, 101, 45, 66); /* mast and torn rigging */
        line(c, 49, 101, 46, 66);
        line(c, 38, 76, 56, 73);
        line(c, 46, 66, 62, 97);
        ring(c, 54, 110, 2, 2, 1);
        ring(c, 45, 112, 2, 2, 1);
        stamp(c, &s_chest, 11, 119);
    }
    for (int i = 0; i < (style == 0 ? ENTRIES(weeds) : 2); i++) {
        weed(c, weeds[i][0], weeds[i][1], i, clock);
    }

    for (int i = 0; i < ENTRIES(bubbles); i++) {
        int y = 120 - (int)((clock * (2 + ((uint32_t)i & 1)) / 4 + bubbles[i][1]) % 110);
        int x = bubbles[i][0] + ((y >> 3) & 1);
        if (i & 1) {
            ring(c, x, y, 1, 1, 1);
        } else {
            px(c, x, y, 1);
        }
    }

    /* the bubble nest under the surface */
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (((scene->world.present >> i) & 1) && scene->pet[i].species == LP_BETTA) {
            for (int k = 0; k < scene->pet[i].extra * 5; k++) {
                ring(c, 41 + (k * 7) % 16, 6 + (k * 5) % 4, 1, 1, 1);
            }
        }
    }

    /* its flatmate, a water snail grazing on the gravel */
    int crawl = (int)((clock / 30) % 40);
    bool left = crawl >= 20;
    int sx = 38 + (left ? 40 - crawl : crawl);
    ring(c, sx, 122, 2, 2, 1);
    px(c, sx, 122, 1);
    hline(c, sx - 3, sx + 3, 125, 1);
    px(c, sx + (left ? -4 : 4), 124, 1);
    px(c, sx + (left ? -4 : 4), 123, (clock / 12) % 3 != 0);
}

/* =========================================================================
 *  Putting it together
 * ========================================================================= */

static void one_place(struct canvas *c, const struct lp_scene *scene, uint8_t place, bool wet,
                      uint32_t clock) {
    const struct lp_back *b = &scene->back;
    if (wet) {
        water(c, scene, place, clock);
    } else if (place == LP_ROOM) {
        room(c, b, clock);
    } else {
        sky(c, b, clock);
        if (place == LP_BEACH) {
            beach(c, clock);
        } else if (place == LP_FOREST) {
            forest(c, b, clock);
        } else {
            meadow(c, b, clock);
        }
        if (b->weather == LP_SNOW) { /* it settles */
            for (int i = 0; i < 46; i++) {
                int x = (i * 29 + 7) % 64, y = 26 + (i * 47) % 100;
                px(c, x, y, 1);
                px(c, x + 1, y, i % 3 == 0);
            }
        }
    }
    garden(c, b, place, wet, clock);
}

void lp_draw_backdrop(struct canvas *c, const struct lp_scene *scene, const struct lp_fx *fx,
                      bool wet) {
    if (fx->dissolve > 0) { /* one place dissolves into the next */
        c->fade = (uint8_t)iclamp(fx->dissolve, 1, 15);
        one_place(c, scene, fx->old_place, wet, fx->clock);
        c->rest = true;
        one_place(c, scene, fx->place, wet, fx->clock);
        c->fade = 0;
        c->rest = false;
    } else {
        one_place(c, scene, scene->back.place, wet, fx->clock);
    }
    if (lp_mark_is_flat(scene->back.mark)) {
        lp_draw_mark(c, &scene->back, fx->clock);
    }
}

void lp_draw_weather(struct canvas *c, const struct lp_back *b, uint32_t clock, bool wet) {
    if (wet) {
        if (b->weather == LP_RAIN || b->weather == LP_STORM) { /* rings on the surface */
            for (int i = 0; i < 5; i++) {
                int k = (int)((clock / 2 + (uint32_t)i * 3) % 8);
                int x = (i * 13 + (int)(clock / 16) * 7) % 64;
                hline(c, x - k / 2, x + k / 2, 5 + (k & 1), 1);
            }
        }
        return;
    }
    if (b->place == LP_ROOM) {
        return;
    }
    switch (b->weather) {
    case LP_RAIN:
    case LP_STORM: {
        int drops = b->weather == LP_STORM ? 26 : 16;
        for (int i = 0; i < drops; i++) {
            int y = (int)((clock * 9 + (uint32_t)i * 41) % 130);
            int x = (i * 23 + (int)(clock / 15) * 5 + 64 - y / 8) & 63;
            for (int k = 0; k < 4; k++) {
                px(c, x - k / 3, y + k, 1);
            }
            if (i < 8) { /* splashes on the ground */
                int sx = (i * 19 + (int)(clock / 2) * 11) & 63;
                int sy = 30 + (i * 37 + (int)(clock / 2) * 29) % 95;
                px(c, sx - 1, sy, 1);
                px(c, sx + 1, sy, 1);
            }
        }
        if (b->weather == LP_STORM && clock % 110 < 3) { /* a bolt, now and then */
            int x = 8 + (int)((clock / 110) * 29 % 50), y = 8;
            for (int i = 0; i < 5; i++) {
                int nx = x + ((i & 1) ? 6 : -4), ny = y + 5;
                line(c, x, y, nx, ny);
                line(c, x + 1, y, nx + 1, ny);
                x = nx;
                y = ny;
            }
        }
        break;
    }
    case LP_SNOW:
        for (int i = 0; i < 26; i++) {
            int y = (int)((clock * (1 + ((uint32_t)i & 1)) + (uint32_t)i * 37) % 130);
            int x = (i * 21 + (int)(((clock / 7) + (uint32_t)i) & 3)) & 63;
            px(c, x, y, 1);
            if (i % 5 == 0) {
                px(c, x - 1, y, 1);
                px(c, x + 1, y, 1);
                px(c, x, y - 1, 1);
                px(c, x, y + 1, 1);
            }
        }
        break;
    case LP_WIND:
        for (int i = 0; i < 4; i++) { /* gusts, and leaves riding on them */
            int x = (int)((clock * 3 + (uint32_t)i * 31) % 100) - 20;
            int y = 24 + (i * 43 + (int)(clock / 33) * 17) % 92;
            hline(c, x, x + 9, y, 1);
            px(c, x + 10, y - 1, 1);
            px(c, x + 10, y - 2, 1);
            px(c, x + 9, y - 3, 1);
            int lx = (int)((clock * 2 + (uint32_t)i * 47) % 84) - 10;
            int ly = 20 + (i * 59) % 90 + circ_y((int)(clock / 2) + i * 4, 5);
            bool flat = (clock & 2) != 0;
            hline(c, lx, lx + (flat ? 3 : 1), ly, 1);
            hline(c, lx + 1, lx + 2, ly + (flat ? -1 : 1), 1);
        }
        break;
    default:
        if (lp_is_night(b->hour) && (b->place == LP_MEADOW || b->place == LP_FOREST)) {
            for (int i = 0; i < 6; i++) { /* fireflies */
                int a = (int)(clock / 7) + i * 5;
                int x = 8 + i * 10 + circ_x(a, 6), y = 38 + (i * 29) % 76 + circ_y(a * 2, 5);
                if (((clock + (uint32_t)i * 13) % 34) < 17) {
                    px(c, x, y, 1);
                    px(c, x + 1, y, 1);
                    px(c, x, y + 1, 1);
                    px(c, x + 1, y + 1, 1);
                }
            }
        }
        break;
    }
}

/* ---------- things on the ground ---------- */

void lp_draw_bush(struct canvas *c, int x, int y, uint32_t clock) {
    int rustle = (clock % 23) < 4 ? (int)(clock & 1) : 0;
    static const int8_t puff[4][4] = {{-7, -7, 6, 7}, {7, -7, 6, 7}, {0, -12, 8, 8}, {0, -5, 11, 5}};
    for (int pass = 0; pass < 2; pass++) { /* outlines first, then the dark inside */
        for (int i = 0; i < 4; i++) {
            ellipse(c, x + puff[i][0] + rustle, y + puff[i][1], puff[i][2] - pass,
                    puff[i][3] - pass, pass == 0, false);
        }
    }
    for (int i = 0; i < 14; i++) { /* leaves */
        int lx = x - 9 + (i * 7) % 19 + rustle, ly = y - 16 + (i * 5) % 15;
        px(c, lx, ly, 1);
        px(c, lx + 1, ly + (i & 1), 1);
    }
}

void lp_draw_mark(struct canvas *c, const struct lp_back *b, uint32_t clock) {
    static const struct lp_sprite *const sprites[] = {
        [LP_NO_MARK] = NULL,        [LP_MOUND] = &s_mound,   [LP_SNOW_1] = &s_snow_1,
        [LP_SNOW_2] = &s_snow_2,    [LP_SNOWMAN] = &s_snowman, [LP_SAND_1] = &s_sand_1,
        [LP_SAND_2] = &s_sand_2,    [LP_CASTLE] = &s_castle, [LP_PUDDLE] = NULL,
        [LP_PEEL] = &s_peel,        [LP_CHEST_OPEN] = &s_chest_open, [LP_CHEST] = &s_chest,
        [LP_GIFT] = &s_gift,        [LP_GIFT_OPEN] = &s_gift_open, [LP_BUSH] = NULL,
        [LP_FIRE] = &s_fire_a,
    };
    int x = b->mark_x, y = b->mark_y;
    if (b->mark == LP_PUDDLE) {
        ellipse(c, x, y, 14, 6, 0, false);
        ring(c, x, y, 14, 6, 1);
        int k = (int)((clock / 2) % 10);
        ring(c, x, y, 3 + k, 1 + k / 2, 1);
        hline(c, x - 9, x - 5, y - 2, 1);
        return;
    }
    if (b->mark == LP_BUSH) {
        lp_draw_bush(c, x, y, clock);
        return;
    }
    const struct lp_sprite *s = sprites[b->mark & 15];
    if (s == NULL) {
        return;
    }
    if (b->mark == LP_FIRE) {
        s = ((clock / 2) & 1) ? &s_fire_a : &s_fire_b;
        for (int i = 0; i < 3; i++) { /* sparks */
            int k = (int)((clock + (uint32_t)i * 6) % 18);
            px(c, x - 3 + i * 3 + ((k / 3) & 1), y - 12 - k, k < 14);
        }
    } else if (b->mark == LP_GIFT && (clock % 30) < 6) { /* something moves in there */
        y -= (int)(clock & 1);
    }
    /* keep it on its own screen */
    int left = (x / LP_SCREEN_W) * LP_SCREEN_W, w = width(s);
    stamp(c, s, iclamp(x - w / 2, left, left + LP_SCREEN_W - w), y - s->h + 1);
}

/* ---------- visitors ---------- */

static void balloon(struct canvas *c, int x, int y) {
    ellipse(c, x, y - 14, 8, 9, 0, false);
    ring(c, x, y - 14, 8, 9, 1);
    for (int dy = -22; dy <= -6; dy++) { /* stripes */
        px(c, x - 3, y + dy, iabs(dy + 14) < 8);
        px(c, x + 3, y + dy, iabs(dy + 14) < 8);
        px(c, x, y + dy, 1);
    }
    line(c, x - 4, y - 6, x - 2, y - 2);
    line(c, x + 4, y - 6, x + 2, y - 2);
    for (int dy = -1; dy <= 2; dy++) {
        hline(c, x - 2, x + 2, y + dy, dy != 0);
    }
}

void lp_draw_visitor(struct canvas *c, const struct lp_back *b, const struct lp_fx *fx) {
    int x, y, t = fx->visit_t;
    if (b->visitor == LP_NOBODY || b->visitor >= LP_VISITOR_COUNT) {
        return;
    }
    lp_visit_spot(b->visitor, t, b->aim, &x, &y);
    switch (b->visitor) {
    case LP_HEDGEHOG: {
        bool trots = t % 86 < 60;
        stamp(c, &s_hedgehog, x - 7, y - 8);
        int step = trots ? (t / 2) & 1 : 0;
        hline(c, x - 4 + step, x - 3 + step, y, 1);
        hline(c, x + 2 - step, x + 3 - step, y, 1);
        if (!trots && (t & 4)) { /* sniff */
            px(c, x + 9, y - 3, 1);
            px(c, x + 10, y - 5, 1);
        }
        break;
    }
    case LP_DUCKS:
        for (int i = 3; i >= 1; i--) { /* the smallest ones hop along behind */
            stamp(c, &s_duckling, x + 3 + i * 8, y - 3 - ((t / 2 + i) & 1));
        }
        stamp(c, &s_duck, x - 5, y - 7 - ((t / 4) & 1));
        break;
    case LP_MOLE: {
        int k = t % 75, up = k < 8 ? k : k > 62 ? 75 - k : 8;
        for (int r = 0; r < imin(up, s_mole.h); r++) { /* pushes up through its hill */
            for (int q = 0; q < 11; q++) {
                char ch = s_mole.rows[r][q];
                if (ch != '.') {
                    px(c, x - 5 + q, y - up + r + 1, ch == '#');
                }
            }
        }
        for (int dx = -7; dx <= 7; dx++) {
            px(c, x + dx, y + 1, 1);
            px(c, x + dx, y + 2, ((x + dx) & 1) != 0);
        }
        break;
    }
    case LP_GHOST:
        stamp(c, &s_ghost, x - 6, y - 12);
        for (int q = 0; q < 13; q++) { /* a fluttering hem */
            int k = (q + t / 3) % 4;
            px(c, x - 6 + q, y - 1, k != 0);
            px(c, x - 6 + q, y, k == 2);
        }
        break;
    case LP_UFO:
        if (t >= 52 && t < 126) { /* the beam */
            for (int dy = 5; y + dy < 84; dy++) {
                int half = 3 + dy / 7;
                px(c, x - half, y + dy, 1);
                px(c, x + half, y + dy, 1);
                if ((dy + t) % 6 == 0) {
                    for (int q = -half + 2; q < half - 1; q += 2) {
                        px(c, x + q, y + dy, 1);
                    }
                }
            }
        }
        stamp(c, &s_ufo, x - 9, y - 4);
        for (int i = 0; i < 4; i++) { /* running lights */
            px(c, x - 7 + i * 4 + ((t / 2) & 3), y + 2, 0);
        }
        break;
    case LP_SNAIL:
        for (int k = 0; k < 24; k += 2) { /* a shiny trail */
            px(c, x - 8 - k, y, (k + t / 40) % 6 != 0);
        }
        stamp(c, &s_snail, x - 6, y - 6);
        break;
    case LP_SHOOTING_STAR:
        for (int k = 0; k < 12; k++) {
            px(c, x + k * 2, y - k / 2, k < 3 || (k & 1));
            px(c, x + k * 2 + 1, y - k / 2, k < 5);
        }
        ellipse(c, x, y, 1, 1, 1, false);
        break;
    case LP_BALLOON:
        balloon(c, x, y);
        break;
    case LP_BIRDS:
        for (int i = 0; i < 5; i++) { /* in a wedge */
            int bx = x + iabs(i - 2) * 7, by = y + (i - 2) * 3;
            int flap = ((t / 3 + i) & 1) ? -1 : 1;
            px(c, bx, by, 1);
            px(c, bx - 1, by + (flap < 0 ? -1 : 0), 1);
            px(c, bx + 1, by + (flap < 0 ? -1 : 0), 1);
            px(c, bx - 2, by + flap, 1);
            px(c, bx + 2, by + flap, 1);
        }
        break;
    case LP_TRAIN:
        for (int i = 1; i <= 2; i++) {
            stamp(c, &s_wagon, x - 7 - i * 12, y - 5);
        }
        stamp(c, &s_loco, x - 7, y - 7);
        for (int i = 0; i < 4; i++) { /* puffs of steam */
            int k = (t + i * 5) % 20;
            ring(c, x + 5 - k, y - 10 - k / 2, 1 + k / 7, 1 + k / 7, 1);
        }
        break;
    case LP_SHOAL: {
        static const int8_t at[6][2] = {{0, 0}, {-8, -5}, {-9, 4}, {-16, -1}, {-17, 7}, {-20, -8}};
        int dir = (b->aim & 1) ? 1 : -1;
        for (int i = 0; i < 6; i++) {
            int fx0 = x + dir * at[i][0], fy = y + at[i][1] + (((t / 5) + i) & 1);
            int w = width(&s_little_fish);
            for (int r = 0; r < s_little_fish.h; r++) {
                for (int q = 0; q < w; q++) { /* the sprite looks to the left */
                    char ch = s_little_fish.rows[r][dir > 0 ? w - 1 - q : q];
                    if (ch != '.') {
                        px(c, fx0 - w / 2 + q, fy + r, ch == '#');
                    }
                }
            }
        }
        break;
    }
    case LP_TURTLE:
        stamp(c, &s_turtle, x - 8, y - 4 + ((t / 8) & 1));
        break;
    case LP_SUBMARINE:
        stamp(c, &s_submarine, x - 9, y - 5);
        px(c, x - 11, y + 2 - (t & 2), 1); /* propeller */
        px(c, x - 11, y + 3, 1);
        for (int i = 0; i < 4; i++) {
            int k = (t + i * 7) % 28;
            ring(c, x - 13 - k / 3, y + 2 - k, 1, 1, 1);
        }
        for (int k = 0; k < 14; k += 2) { /* head light */
            px(c, x + 12 + k, y + 2 - k / 4, 1);
            px(c, x + 12 + k, y + 2 + k / 4, 1);
        }
        break;
    default:
        break;
    }
}
