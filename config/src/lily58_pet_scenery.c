/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * Draws the world of the Lily58 OLED pets: places, sky, weather, the growing
 * garden, things on the ground and visitors. Both halves get the same few
 * numbers (struct lp_back) and work out the details by themselves.
 *
 * Three layers give the world its depth: the sky belongs to the window and
 * stands still, the hills move half as fast as the camera, the ground with it.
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

static void sky(struct canvas *c, const struct lp_back *b, uint8_t ground, uint32_t clock) {
    int hour = b->hour;
    if (cloudy(b->weather)) {
        for (int i = 0; i < 4; i++) {
            int x = (int)((clock / 14 + (uint32_t)i * 21) % 84) - 16;
            stamp(c, &s_cloud, x, (i & 1) ? 1 : 4);
        }
        return;
    }
    bool white = ground >= LP_WHITE_1 && ground <= LP_WHITE_3;
    if (lp_is_night((uint8_t)hour) && white && b->weather == LP_CLEAR) { /* northern lights */
        for (int x = 0; x < 2 * LP_SCREEN_W; x++) {
            for (int band = 0; band < 2; band++) {
                int top = 3 + band * 5 + circ_y(x / 4 + (int)(clock / 6) + band * 5, 3);
                int deep = 4 + ((x * 7 + (int)(clock / 4) * 3) & 3);
                for (int k = 0; k < deep; k++) {
                    px(c, x, top + k, k == 0 || ((x + k) & 1) == 0);
                }
            }
        }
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

#define SEA_FROM (3 * PLACE_STEP - 12) /* world x where the hills end and the sea begins */
#define HOUSE_TO 67                    /* and where the house ends */

/* The hills behind everything, seen from the window. */
static void hills(struct canvas *c, int cam, uint8_t ground) {
    static const uint8_t height[32] = {3, 3, 3, 2, 2, 2, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1,
                                       1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5, 4, 4, 4};
    for (int x = 0; x < 2 * LP_SCREEN_W && cam + x < SEA_FROM; x++) {
        int y = 15 + height[(x + cam / 2 + 5) & 31];
        for (int k = y; k < y + 8; k++) { /* the sun sets behind them */
            px(c, x, k, 0);
        }
        px(c, x, y, 1);
        px(c, x, y + 2, ((x + cam / 2) & 3) == 0);
        if (ground >= LP_WHITE_1 && ground <= LP_WHITE_3) { /* white from the top down */
            for (int k = 1; k < 1 + 2 * ground; k++) {
                px(c, x, y + k, ground == LP_WHITE_3 && k < 5 ? 1 : ((x + cam / 2 + k) & 1) == 0);
            }
        }
    }
}

static bool is_white(uint8_t ground) { return ground >= LP_WHITE_1 && ground <= LP_WHITE_3; }
static int wetness(uint8_t ground) { return ground >= LP_WET_1 ? ground - LP_WET_1 + 1 : 0; }

/* What the weather left on the ground of one place. */
static void ground_cover(struct canvas *c, const struct lp_back *b, uint8_t ground, uint8_t place,
                         uint32_t clock) {
    static const uint8_t pools[3][3][2] = {
        {{26, 64}, {40, 78}, {8, 88}}, {{54, 100}, {22, 110}, {58, 34}}, {{6, 36}, {38, 110}, {27, 92}}};
    bool rains = b->weather == LP_RAIN || b->weather == LP_STORM;
    if (is_white(ground)) { /* drifts, more of them and wider as it goes on */
        for (int i = 0; i < ground * 11; i++) {
            int x = (i * 37 + place * 11) % 62, y = 28 + (i * 53 + place * 7) % 97;
            int wide = 2 + (i * 5) % (2 + 2 * ground);
            hline(c, x, x + wide, y, 1);
            hline(c, x + 1, x + wide - 1, y - 1, ground > 1);
        }
    }
    for (int i = 0; i < wetness(ground); i++) { /* puddles, one size up every time */
        for (int k = 0; k < 3; k++) {
            int x = pools[i][k][0], y = pools[i][k][1], r = 3 + wetness(ground) - i;
            ellipse(c, x, y, r + 1, r / 2 + 1, 0, false);
            ring(c, x, y, r, r / 2, 1);
            if (rains) {
                int age = (int)((clock / 2 + (uint32_t)(i + k) * 3) % 8);
                px(c, x - 1 + (age & 1), y, age < 5);
                px(c, x + 1, y, age > 3);
            } else {
                hline(c, x - r + 2, x - r + 3, y - 1 + (r < 4), 1);
            }
        }
    }
    if (place == LP_FOREST && wetness(ground) >= 2) { /* mushrooms after the rain */
        static const uint8_t spots[][2] = {{12, 50}, {30, 108}, {47, 70}, {9, 112}, {55, 116}};
        for (int i = 0; i < ENTRIES(spots); i++) {
            stamp(c, i & 1 ? &s_toadstools : &s_mushroom, spots[i][0], spots[i][1]);
        }
    }
}

static void meadow(struct canvas *c, const struct lp_back *b, uint8_t ground, uint32_t clock) {
    static const uint8_t tufts[][2] = {{2, 24},  {21, 33}, {5, 78},  {23, 96},  {3, 121},
                                       {38, 26}, {55, 47}, {35, 68}, {53, 88},  {40, 124}};
    static const uint8_t flowers[][2] = {{26, 24}, {10, 102}, {45, 40}, {52, 108}};
    static const uint8_t pebbles[][2] = {{14, 68}, {27, 112}, {36, 92}, {57, 27}};
    uint32_t pace = b->weather == LP_WIND || b->weather == LP_STORM ? 2 : 9;

    for (int i = 0; i < ENTRIES(tufts); i++) {
        bool sway = ((clock / pace + (uint32_t)i * 3) % 7) < (pace == 2 ? 4u : 2u);
        int x = tufts[i][0], y = tufts[i][1]; /* three blades and a base */
        for (int k = -3; k <= 3; k += 3) {
            px(c, x + 3 + k + (sway && k > -3), y, 1);
            px(c, x + 3 + k * 2 / 3, y + 1, 1);
        }
        hline(c, x + 2, x + 4, y + 2, 1);
    }
    for (int i = 0; i < ENTRIES(flowers) && !is_white(ground); i++) {
        int x = flowers[i][0] + 1, y = flowers[i][1] + 1;
        if (lp_is_night(b->hour) || b->weather == LP_STORM) { /* closed */
            px(c, x, y, 1);
            px(c, x, y + 1, 1);
        } else {
            ring(c, x, y, b->weather == LP_CLEAR && i % 2 == 0 ? 2 : 1, 1, 1);
            px(c, x, y - 2, b->weather == LP_CLEAR && i % 2 == 0);
            px(c, x, y + 2, b->weather == LP_CLEAR && i % 2 == 0);
        }
    }
    for (int i = 0; i < ENTRIES(pebbles); i++) {
        hline(c, pebbles[i][0] + 1, pebbles[i][0] + 2, pebbles[i][1], 1);
        hline(c, pebbles[i][0], pebbles[i][0] + 3, pebbles[i][1] + 1, 1);
    }
}

static void beach(struct canvas *c, const struct lp_back *b, uint32_t clock) {
    static const uint8_t sand[][2] = {{4, 34},  {12, 41}, {23, 37}, {29, 66}, {7, 70},  {18, 83},
                                      {3, 99},  {26, 92}, {13, 124}, {38, 33}, {47, 39}, {58, 46},
                                      {36, 79}, {52, 72}, {60, 97}, {41, 95}, {34, 120}, {56, 125}};
    static const uint8_t wave[8] = {0, 1, 1, 2, 2, 1, 1, 0};

    for (int y = 11; y < 24; y++) { /* the water covers the hills */
        for (int x = y - 23; x < 2 * LP_SCREEN_W; x++) {
            px(c, x, y, y == 11);
        }
    }
    stamp(c, &s_boat, 6 + b->hour * 3 / 4, 4);
    for (int row = 0; row < 3; row++) {
        for (int x = row * 3 - 8; x < 2 * LP_SCREEN_W; x++) {
            int k = (x + (int)(clock / 6) * ((row & 1) ? 1 : -1) + row * 5) & 15;
            if (k < 6) {
                px(c, x, 14 + row * 3 + (k == 0 || k == 5), 1);
            }
        }
    }
    bool rough = b->weather == LP_STORM || b->weather == LP_WIND;
    int tide = (int)((clock / (rough ? 4 : 8)) % 8); /* foam licking up the sand */
    int reach = b->weather == LP_STORM ? 6 : rough ? 3 : 1;
    for (int k = 0; k < 2 && b->weather == LP_STORM; k++) { /* breakers */
        int from = (int)((clock / 2 + (uint32_t)k * 30) % 62);
        for (int i = 0; i < 12; i++) {
            px(c, from + i, 15 - circ_y(i * 8 / 12 + 8, 4) * -1 - 3, 1);
            px(c, from + i, 19 - (i > 2 && i < 9), 1);
        }
    }
    for (int x = 0; x < 2 * LP_SCREEN_W; x++) {
        int y = 24 + wave[tide] * reach + wave[(x / 3) & 7] / 2;
        px(c, x, y, 1);
        px(c, x, y + 1, (x & 3) == (tide & 3));
    }
    for (int k = 0; k < 13; k++) { /* the shore runs up to the dunes */
        px(c, -12 + k, 11 + k, 1);
    }
    dots(c, sand, ENTRIES(sand));
    stamp(c, &s_shell, 25, 46);
    stamp(c, &s_starfish, 2, 104);
    stamp(c, &s_shell, 36, 106);
    stamp(c, &s_starfish, 55, 30);
}

static void forest(struct canvas *c, const struct lp_back *b, uint8_t ground, uint32_t clock) {
    static const int8_t firs[][2] = {{-4, 5}, {18, 7}, {28, 4}, {50, 5}, {7, 9}, {39, 9}};
    static const uint8_t ferns[][2] = {{2, 34}, {22, 72}, {4, 88}, {56, 46}, {35, 62}, {54, 100}};
    static const uint8_t needles[][2] = {{12, 32}, {28, 40}, {8, 66}, {25, 100}, {15, 125},
                                         {40, 36}, {60, 68}, {38, 84}, {45, 125}, {33, 104}};
    bool windy = b->weather == LP_WIND || b->weather == LP_STORM;
    for (int i = 0; i < ENTRIES(firs); i++) {
        int lean = windy ? (int)((clock / 3 + (uint32_t)i) & 1) : 0;
        int x = firs[i][0] + lean, y = firs[i][1];
        stamp(c, &s_fir, x, y);
        for (int r = 1; r < 10 && is_white(ground); r++) { /* snow on the branches */
            for (int q = 0; q < 11; q++) {
                bool inside = iabs(q - 5) < (r % 4) + r / 3;
                if (inside && (ground == LP_WHITE_3 || ((q + r) & 1) || (ground > 1 && r % 4 < 2))) {
                    px(c, x + q, y + r, 1);
                }
            }
        }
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
    for (int y = 0; y < 26; y++) { /* the wall covers all but the window */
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

/* ---------- on the way from one place to the next, 32 pixels each ---------- */

static void stones(struct canvas *c) { /* stepping stones */
    static const uint8_t at[][2] = {{12, 88}, {22, 81}, {31, 90}};
    for (int i = 0; i < ENTRIES(at); i++) {
        ring(c, at[i][0], at[i][1], 4, 2, 1);
    }
}

static void front_door(struct canvas *c) {
    for (int y = 0; y < LP_SCREEN_H; y++) { /* the outer wall, with the door open */
        bool door = y > 46 && y < 118;
        if (!door) {
            px(c, 0, y, 1);
            px(c, 1, y, y % 5 == 0);
            px(c, 2, y, y % 5 == 2);
            px(c, 3, y, 1);
        }
    }
    hline(c, -1, 4, 46, 1);
    hline(c, -1, 4, 118, 1);
    line(c, 4, 47, 10, 54); /* the door leaf */
    line(c, 10, 54, 10, 76);
    line(c, 4, 72, 10, 76);
    px(c, 8, 65, 1);
    for (int y = 82; y < 100; y++) { /* door mat */
        for (int x = 6; x < 11; x++) {
            px(c, x, y, x == 6 || x == 10 || y == 82 || y == 99 || ((x + y) & 1));
        }
    }
    for (int x = 7; x < 31; x += 4) { /* a picket fence */
        for (int y = 27; y < 36; y++) {
            px(c, x, y, 1);
            px(c, x + 1, y, y > 27);
        }
    }
    hline(c, 5, 31, 30, 1);
    hline(c, 5, 31, 33, 1);
    for (int y = 104; y < 114; y++) { /* letter box */
        px(c, 20, y, 1);
    }
    for (int y = 99; y < 105; y++) {
        for (int x = 16; x < 25; x++) {
            px(c, x, y, y == 99 || y == 104 || x == 16 || x == 24 || y == 101);
        }
    }
    stones(c);
}

static void signpost(struct canvas *c) {
    for (int y = 34; y < 56; y++) {
        px(c, 15, y, 1);
        px(c, 16, y, 1);
    }
    for (int k = 0; k < 2; k++) { /* one arm to the left, one to the right */
        int x0 = k ? 14 : 5, y0 = 36 + k * 8, tip = k ? x0 + 13 : x0 - 3;
        for (int y = 0; y < 6; y++) {
            for (int x = 0; x < 13; x++) {
                px(c, x0 + x, y0 + y, y == 0 || y == 5 || (x > 2 && x < 10 && y == 2 + (x & 1)));
            }
        }
        line(c, k ? x0 + 12 : x0, y0, tip + (k ? 3 : 0), y0 + 3);
        line(c, k ? x0 + 12 : x0, y0 + 5, tip + (k ? 3 : 0), y0 + 2);
    }
    ring(c, 24, 110, 6, 3, 1); /* a tree stump */
    ring(c, 24, 110, 3, 1, 1);
    for (int k = 0; k < 7; k++) { /* with roots */
        px(c, 18 - k / 4, 110 + k, 1);
        px(c, 30 + k / 4, 110 + k, 1);
        px(c, 22, 114 + k / 2, 1);
        px(c, 27, 115 + k / 2, 1);
    }
    stamp(c, &s_fern, 2, 106);
    stones(c);
}

static void dune(struct canvas *c, int x, int y, int rx, int ry) {
    for (int dx = -rx; dx <= rx; dx++) {
        int h = 0;
        while ((h + 1) * (h + 1) * rx * rx + dx * dx * ry * ry <= rx * rx * ry * ry) {
            h++;
        }
        for (int k = 0; k <= h; k++) {
            px(c, x + dx, y - k, k == h || (k > 1 && (dx * 5 + k * 3) % 11 == 0));
        }
    }
    for (int k = 0; k < 3; k++) { /* beach grass */
        line(c, x - 2 + k * 2, y - ry, x - 4 + k * 4, y - ry - 6);
    }
}

static void dunes(struct canvas *c) {
    dune(c, 24, 28, 15, 15);
    dune(c, 5, 34, 13, 9);
    dune(c, 22, 60, 9, 5);
    line(c, 6, 108, 18, 104); /* drift wood */
    line(c, 6, 109, 18, 105);
    line(c, 12, 106, 15, 101);
    stamp(c, &s_shell, 25, 98);
    stones(c);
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
static void garden(struct canvas *c, const struct lp_back *b, uint8_t ground, uint8_t place, bool wet,
                   uint32_t clock) {
    static const uint8_t beds[12][2] = {{3, 46},  {59, 62}, {28, 102}, {34, 84}, {2, 66},  {60, 110},
                                        {29, 74}, {34, 50}, {4, 94},  {59, 86}, {28, 52}, {35, 112}};
    static const uint8_t reef[12] = {108, 20, 198, 60, 146, 41, 238, 92, 136, 166, 74, 226};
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
        if (!wet && place != LP_ROOM && place != LP_BEACH && ground == LP_WHITE_3) {
            hline(c, x - 3, x + 3, y, 1); /* fast asleep under the snow */
            hline(c, x - 2, x + 2, y - 1, 1);
            px(c, x, y - 3, 1);
            px(c, x, y - 2, 1);
            continue;
        }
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

/* A tank four windows wide, in its own coordinates: water plants on the left, a
 * reef in the middle, a wreck on the right. */
static void water(struct canvas *c, const struct lp_scene *scene, uint32_t clock) {
    static const uint8_t surface[8] = {0, 0, 1, 1, 2, 2, 1, 1};
    static const uint8_t weeds[][2] = {{9, 46},  {14, 26},  {27, 16},  {35, 30},  {65, 54},
                                       {70, 24}, {93, 36},  {119, 22}, {180, 36}, {246, 44}};
    static const uint8_t bubbles[][2] = {{22, 0},   {58, 61},  {79, 30},  {106, 92}, {133, 47},
                                         {156, 12}, {190, 75}, {221, 40}, {236, 101}};
    const struct lp_back *b = &scene->back;
    const int cam = scene->world.cam, from = cam - 2, to = cam + 2 * LP_SCREEN_W + 2;
    bool night = lp_is_night(b->hour);

    /* far away, at half the speed: rocks in the haze, and light from above */
    for (int x = from; x < to; x++) {
        int far = x - cam + cam / 2;
        int y = 88 + circ_y(far / 5, 7) + circ_y(far / 11 + 3, 9);
        px(c, x, y, (far & 1) == 0);
        px(c, x, y + 5 + (far * 7 & 15), far % 5 == 0);
        px(c, x, y + 20 + (far * 11 & 7), far % 7 == 0);
    }
    for (int i = 0; i < 9 && !night; i++) {
        int x = i * 26 + cam / 2 + (int)((clock / 40) & 3);
        for (int k = 0; k < 34; k += 2) {
            px(c, x - k / 3, 6 + k, 1);
        }
    }
    for (int i = 0; i < 30 && night; i++) { /* plankton glows */
        if (((clock + (uint32_t)i * 11) % 40) < 24) {
            px(c, (i * 89 + 5) % TANK_W + (int)((clock / 16 + (uint32_t)i) & 1),
               14 + (i * 31) % 92, 1);
        }
    }

    for (int x = from; x < to; x++) {
        px(c, x, 2 + surface[(x + (int)(clock / 3)) & 7], 1);
        px(c, x, 127, 1); /* sand and gravel */
        px(c, x, 126, (x * 5 + x / 7) % 3 == 0);
        px(c, x, 125, (x * 11) % 13 == 0);
    }
    for (int y = 62; y < 127; y++) { /* rocky slopes at both ends */
        int wide = (y - 62) / 9 + ((y / 5) & 1);
        for (int x = 0; x <= wide; x++) {
            bool lit = x == wide || (x * 3 + y * 5) % 7 == 0;
            px(c, x, y, lit);
            px(c, TANK_W - 1 - x, y, lit);
        }
    }

    /* an amphora among the plants */
    ellipse(c, 83, 119, 4, 6, 0, false);
    ring(c, 83, 119, 4, 6, 1);
    hline(c, 81, 85, 112, 1);
    hline(c, 82, 84, 111, 1);
    hline(c, 80, 86, 118, 1);
    ring(c, 78, 115, 1, 2, 1);
    ring(c, 88, 115, 1, 2, 1);

    /* the reef: sea fans, brain corals and an arch of rock to swim through */
    for (int a = 0; a <= 32; a++) {
        int dx = (a - 16) * 23 / 16, h = 0;
        while ((h + 1) * (h + 1) * 23 * 23 + dx * dx * 46 * 46 <= 23 * 23 * 46 * 46) {
            h++;
        }
        for (int k = 0; k <= h; k++) {
            bool inside = dx * dx * 33 * 33 + k * k * 15 * 15 < 15 * 15 * 33 * 33;
            bool rim = k == h || (!inside && (dx * 7 + k * 3) % 9 == 0);
            if (!inside) {
                px(c, 128 + dx, 125 - k, rim);
            }
        }
    }
    ring(c, 128, 126, 24, 47, 1);
    ring(c, 128, 126, 15, 33, 1);
    ellipse(c, 101, 124, 5, 4, 1, true);
    ring(c, 101, 124, 5, 4, 1);
    ellipse(c, 156, 125, 6, 4, 1, true);
    ring(c, 156, 125, 6, 4, 1);
    sea_fan(c, 172, 18, clock);

    /* an old ship on the sea bed */
    for (int x = 190; x < 242; x++) {
        int deck = 102 - (x - 190) / 7 - (x > 226 ? 6 : 0);
        px(c, x, deck, 1);
        px(c, x, deck + 1, 1);
        bool gap = x > 203 && x < 212; /* a hole in the hull */
        if ((x - 190) % 5 == 2 && !gap) {
            for (int y = deck + 3; y < 126; y += 1 + (x % 10 == 7)) {
                px(c, x, y, 1);
            }
        }
    }
    line(c, 190, 102, 198, 126);
    line(c, 241, 89, 236, 126);
    line(c, 217, 97, 211, 48); /* mast, yard and torn rigging */
    line(c, 218, 97, 212, 48);
    line(c, 198, 66, 226, 60);
    line(c, 211, 48, 240, 88);
    line(c, 198, 66, 205, 99);
    for (int k = 0; k < 9; k++) { /* what is left of the flag */
        px(c, 211 - k, 48 + ((k + (int)(clock / 5)) / 3 & 1), 1);
        px(c, 211 - k, 51 + ((k + (int)(clock / 5)) / 3 & 1), k % 4 != 3);
    }
    ring(c, 221, 107, 2, 2, 1);
    ring(c, 231, 104, 2, 2, 1);
    stamp(c, &s_chest, 185, 119);

    for (int i = 0; i < ENTRIES(weeds); i++) {
        if (weeds[i][0] > from - 8 && weeds[i][0] < to + 8) {
            weed(c, weeds[i][0], weeds[i][1], i, clock);
        }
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
                ring(c, TANK_NEST - 7 + (k * 7) % 16, 6 + (k * 5) % 4, 1, 1, 1);
            }
        }
    }

    /* its flatmate, a water snail: every look finds it a little further on */
    bool left = b->hour >= 32;
    int sx = 72 + (left ? 64 - b->hour : b->hour) * 3;
    ring(c, sx, 122, 2, 2, 1);
    px(c, sx, 122, 1);
    hline(c, sx - 3, sx + 3, 125, 1);
    px(c, sx + (left ? -4 : 4), 124, 1);
    px(c, sx + (left ? -4 : 4), 123, (clock / 12) % 3 != 0);
}

/* =========================================================================
 *  Putting it together
 * ========================================================================= */

static void one_place(struct canvas *c, const struct lp_back *b, uint8_t ground, uint8_t place,
                      uint32_t clock) {
    if (place == LP_ROOM) {
        room(c, b, clock);
    } else if (place == LP_BEACH) {
        beach(c, b, clock);
    } else if (place == LP_FOREST) {
        forest(c, b, ground, clock);
    } else {
        meadow(c, b, ground, clock);
    }
    if (place != LP_ROOM && !(place == LP_BEACH && is_white(ground))) {
        ground_cover(c, b, ground, place, clock);
    }
    garden(c, b, ground, place, false, clock);
}

void lp_draw_backdrop(struct canvas *c, const struct lp_scene *scene, uint32_t clock, bool wet) {
    const struct lp_back *b = &scene->back;
    const int cam = scene->world.cam, window = c->ox;

    if (wet) {
        c->ox = window + cam;
        water(c, scene, clock);
        garden(c, b, LP_DRY, b->place, true, clock);
        c->ox = window;
        return;
    }
    const uint8_t ground = scene->world.ground;
    sky(c, b, ground, clock);
    hills(c, cam, ground);
    for (int i = 0; i < LP_PLACE_COUNT; i++) { /* what the camera can see of each place */
        int from = lp_place_origin((uint8_t)i) - cam;
        if (from > -2 * LP_SCREEN_W - 4 && from < 2 * LP_SCREEN_W + 12) {
            c->ox = window - from;
            one_place(c, b, ground, (uint8_t)i, clock);
        }
    }
    for (int i = 0; i < 3; i++) { /* and of the paths between them */
        int from = i * PLACE_STEP + 2 * LP_SCREEN_W - cam;
        if (from > -46 && from < 2 * LP_SCREEN_W + 10) {
            c->ox = window - from;
            if (i == 0) {
                front_door(c);
                for (int x = 6; x < 31 && is_white(ground); x++) {
                    px(c, x, 26, (x & 3) != 1);
                    px(c, x, 25, (x & 3) == 3 && ground > 1);
                }
            } else if (i == 1) {
                signpost(c);
            } else {
                dunes(c);
            }
        }
    }
    c->ox = window;
}

void lp_draw_weather(struct canvas *c, const struct lp_scene *scene, uint32_t clock, bool wet) {
    const struct lp_back *b = &scene->back;
    const int cam = scene->world.cam;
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
    if (cam <= 0) {
        return; /* at home it stays behind the window */
    }
    c->left = HOUSE_TO + 1 - cam;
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
    case LP_FOG: /* banks of mist, drifting against each other */
        for (int i = 0; i < 6; i++) {
            int y0 = 18 + i * 19, drift = (int)(clock / 5) * ((i & 1) ? 1 : -1) + i * 23;
            for (int y = y0; y < y0 + 9; y++) {
                int thin = iabs(y - y0 - 4);
                for (int x = 0; x < 2 * LP_SCREEN_W; x++) {
                    int k = (x + drift) & 63;
                    if (k > 4 + thin * 3 && k < 50 - thin * 4 && ((x + y * 2) & 3) == 0) {
                        px(c, x, y, 1);
                    }
                }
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
    c->left = -1000;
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

/* Like stamp(), mirrored if asked to: two pictures of a fire for the price of one. */
static void stamp_either(struct canvas *c, const struct lp_sprite *s, int x, int y, bool mirror) {
    int w = width(s);
    for (int pass = 0; pass < 2; pass++) { /* a dark rim first */
        for (int r = 0; r < s->h; r++) {
            for (int q = 0; q < w; q++) {
                char ch = s->rows[r][mirror ? w - 1 - q : q];
                if (ch == '.') {
                    continue;
                }
                if (pass == 1) {
                    px(c, x + q, y + r, ch == '#');
                    continue;
                }
                px(c, x + q - 1, y + r, 0);
                px(c, x + q + 1, y + r, 0);
                px(c, x + q, y + r - 1, 0);
            }
        }
    }
}

/* A burning bush: level 1 is a flicker, 3 a proper blaze. */
static void blaze(struct canvas *c, int x, int y, int level, uint32_t clock) {
    static const struct lp_sprite *const flames[] = {&s_flames_1, &s_flames_2, &s_flames_3};
    const struct lp_sprite *s = flames[iclamp(level, 1, 3) - 1];
    int leap = (int)(clock % 3 == 0);
    stamp(c, &s_burnt, x - 5, y - 6);
    stamp_either(c, s, x - width(s) / 2, y - s->h - leap + 1, ((clock / 2) & 1) != 0);
    for (int i = 0; i < 2 + level; i++) { /* sparks, and smoke above */
        int k = (int)((clock + (uint32_t)i * 7) % 30);
        px(c, x - 7 + (i * 5) % 15 + ((k / 4) & 1), y - s->h - k / 2, k < 20);
        if (i % 2 == 0) {
            ring(c, x - 2 + i * 2 + k / 8, y - s->h - 4 - k, 1 + k / 10, 1 + k / 12, 1);
        }
    }
}

void lp_draw_mark(struct canvas *c, uint8_t mark, int x, int y, bool fixed, uint32_t clock) {
    static const struct lp_sprite *const sprites[] = {
        [LP_NO_MARK] = NULL,        [LP_MOUND] = &s_mound,   [LP_SNOW_1] = &s_snow_1,
        [LP_SNOW_2] = &s_snow_2,    [LP_SNOWMAN] = &s_snowman, [LP_SAND_1] = &s_sand_1,
        [LP_SAND_2] = &s_sand_2,    [LP_CASTLE] = &s_castle, [LP_PUDDLE] = NULL,
        [LP_PEEL] = &s_peel,        [LP_CHEST_OPEN] = &s_chest_open, [LP_CHEST] = &s_chest,
        [LP_GIFT] = &s_gift,        [LP_GIFT_OPEN] = &s_gift_open, [LP_BUSH] = NULL,
        [LP_FIRE] = &s_fire_a,      [LP_EGG] = &s_egg,       [LP_CHICK] = &s_chick,
        [LP_PRINTER] = &s_printer,  [LP_SMOKE] = &s_burnt,   [LP_BLAZE_1] = NULL,
        [LP_BLAZE_2] = NULL,        [LP_BLAZE_3] = NULL,     [LP_SPROUT] = &s_sprout,
    };
    if (mark == LP_PUDDLE) {
        ellipse(c, x, y, 14, 6, 0, false);
        ring(c, x, y, 14, 6, 1);
        int k = (int)((clock / 2) % 10);
        ring(c, x, y, 3 + k, 1 + k / 2, 1);
        hline(c, x - 9, x - 5, y - 2, 1);
        return;
    }
    if (mark == LP_BUSH) {
        lp_draw_bush(c, x, y, clock);
        return;
    }
    if (mark >= LP_BLAZE_1 && mark <= LP_BLAZE_3) {
        blaze(c, x, y, mark - LP_BLAZE_1 + 1, clock);
        return;
    }
    const struct lp_sprite *s = mark < LP_MARK_COUNT ? sprites[mark] : NULL;
    if (s == NULL) {
        return;
    }
    if (mark == LP_FIRE) {
        s = ((clock / 2) & 1) ? &s_fire_a : &s_fire_b;
        for (int i = 0; i < 3; i++) { /* sparks */
            int k = (int)((clock + (uint32_t)i * 6) % 18);
            px(c, x - 3 + i * 3 + ((k / 3) & 1), y - 12 - k, k < 14);
        }
    } else if ((mark == LP_GIFT && (clock % 30) < 6) || (mark == LP_EGG && (clock % 12) < 6)) {
        y -= (int)(clock & 1); /* something moves in there */
    } else if (mark == LP_CHICK) { /* hops out of its shell */
        stamp(c, &s_egg_open, x - 3, y - 4);
        y -= 4 + (int)((clock / 2) & 1) * 3;
    } else if (mark == LP_PRINTER) { /* a portrait comes out, line by line */
        int out = (int)((clock / 3) % 16);
        for (int r = 0; r <= out; r++) {
            for (int q = -4; q <= 4; q++) {
                bool edge = iabs(q) == 4 || r == out;
                bool art = r > 2 && r < 11 && (iabs(q) == 2 ? r < 6 || r == 8 : iabs(q) < 2 && r == 9);
                px(c, x + q, y - 7 - out + r, edge || art || (r % 5 == 1 && iabs(q) < 3 && r > 10));
            }
        }
    } else if (mark == LP_SMOKE) {
        for (int i = 0; i < 3; i++) {
            int k = (int)((clock + (uint32_t)i * 9) % 27);
            ring(c, x - 2 + i * 2 + ((k / 5) & 1), y - 8 - k, 1 + k / 9, 1 + k / 9, 1);
        }
    }
    /* keep it on its own screen */
    int w = width(s), left = x - w / 2;
    if (fixed) {
        int screen = (x / LP_SCREEN_W) * LP_SCREEN_W;
        left = iclamp(left, screen, screen + LP_SCREEN_W - w);
    }
    stamp(c, s, left, y - s->h + 1);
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
    case LP_PLANE:
        stamp(c, &s_plane, x - 6, y - 3);
        for (int k = 2; k < 14; k += 3) { /* the trail it leaves */
            px(c, x - 8 - k, y + 2 + k, 1);
        }
        break;
    case LP_TWISTER: /* a funnel of turning rings, wide at the top */
        for (int k = 0; k < 42; k++) {
            int half = 2 + k / 4, middle = x + circ_x(t / 2 + k / 6, 1 + k / 12);
            for (int q = -half; q <= half; q++) {
                int bulge = half > 3 ? (q * q * 3) / (half * half) : 0; /* rings seen from above */
                int turn = (q + half + t * 2 + (k / 5) * 3) % (half + 4);
                bool band = (k + bulge) % 5 == 0 && turn > 1;
                px(c, middle + q, y - k, band || iabs(q) == half);
            }
        }
        for (int i = 0; i < 7; i++) { /* what it has picked up */
            int a = t + i * 5;
            px(c, x + circ_x(a, 9 + i % 3), y - 6 - i * 4 + circ_y(a, 2), 1);
            px(c, x + circ_x(a, 9 + i % 3) + 1, y - 6 - i * 4 + circ_y(a, 2), i & 1);
        }
        ellipse(c, x, y + 1, 6, 2, 1, true);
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
