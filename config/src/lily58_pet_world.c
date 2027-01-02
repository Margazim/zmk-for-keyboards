/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * The world around the Lily58 OLED pets: day and night, weather, places and
 * passing visitors. How the animals react to it is decided in lily58_pet.c.
 * All times are in ticks of LP_TICK_MS (100 ms).
 */

#include <stddef.h>

#include "lily58_pet_internal.h"

#define MINUTE 600
#define HOUR_TICKS 560 /* 64 of these make a day: about one hour at the desk */

int lp_pick_fresh(struct lp_game *g, const uint8_t *weight, const uint32_t *last, int n,
                  uint32_t stale_after) {
    uint32_t total = 0, score[32];
    n = imin(n, 32);
    for (int i = 0; i < n; i++) {
        uint32_t age = last[i] ? g->clock - last[i] : stale_after;
        age = age > stale_after ? stale_after : age;
        score[i] = weight[i] * (1u + 15u * (age / 8) / (stale_after / 8));
        total += score[i];
    }
    if (total == 0) {
        return -1;
    }
    uint32_t r = rnd(g) % total;
    for (int i = 0; i < n; i++) {
        if (r < score[i]) {
            return i;
        }
        r -= score[i];
    }
    return n - 1;
}

/* Is the betta here? Then the meadow is its aquarium and it is alone. */
bool lp_aquarium(const struct lp_game *g) {
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if (((g->present >> i) & 1) && g->pet[i].species == LP_BETTA) {
            return true;
        }
    }
    return false;
}

/* Quick successes first, the last leaves after about 150000 keys. */
uint8_t lp_garden_level(uint32_t typed) {
    uint8_t level = 0;
    while (level < 31 && typed >= 160u * (level + 1u) * (level + 1u)) {
        level++;
    }
    return level;
}

/* =========================================================================
 *  Visitors
 * ========================================================================= */

uint16_t lp_visit_length(uint8_t visitor) {
    static const uint16_t length[LP_VISITOR_COUNT] = {
        [LP_HEDGEHOG] = 430, [LP_DUCKS] = 420,   [LP_MOLE] = 300,
        [LP_GHOST] = 320,    [LP_UFO] = 170,     [LP_SNAIL] = 6000,
        [LP_SHOOTING_STAR] = 24, [LP_BALLOON] = 620, [LP_BIRDS] = 190,
        [LP_TRAIN] = 260,    [LP_SHOAL] = 300,   [LP_TURTLE] = 560,
        [LP_SUBMARINE] = 460, [LP_PLANE] = 44,       [LP_TWISTER] = 190,
    };
    return visitor < LP_VISITOR_COUNT ? length[visitor] : 0;
}

static int sway(int t, int period, int size) { /* a triangle wave, -size..size */
    int k = t % period, half = period / 2;
    return (k < half ? k : period - k) * 2 * size / half - size;
}

void lp_visit_spot(uint8_t visitor, int t, int aim, int *x, int *y) {
    static const uint8_t holes[4][2] = {{9, 84}, {54, 78}, {24, 104}, {44, 98}};
    *x = -40;
    *y = 80;
    switch (visitor) {
    case LP_HEDGEHOG: { /* trots, and stops to sniff */
        int k = t % 86;
        *x = -10 + (t / 86) * 17 + imin(k, 60) * 17 / 60;
        *y = 92;
        break;
    }
    case LP_DUCKS:
        *x = 74 - t / 4;
        *y = 80;
        break;
    case LP_MOLE: {
        int k = (t / 75 + aim) & 3;
        *x = holes[k][0];
        *y = holes[k][1];
        break;
    }
    case LP_GHOST:
        *x = 76 - t * 90 / 320;
        *y = 54 + sway(t, 64, 7);
        break;
    case LP_UFO: { /* in from above, a while with the beam on, and off again */
        int over = (aim & 1) ? 48 : 16;
        *x = t < 30 ? over + (30 - t) * 2 : t < 130 ? over : over - (t - 130) * 2;
        *y = t < 30 ? 2 + t / 2 : t < 130 ? 17 + sway(t, 16, 1) : 17 - (t - 130) / 2;
        break;
    }
    case LP_SNAIL: /* in no hurry at all */
        *x = -10 + t * 84 / 6000;
        *y = 72;
        break;
    case LP_SHOOTING_STAR:
        *x = ((aim & 1) ? 60 : 30) - t * 2;
        *y = 1 + t / 2;
        break;
    case LP_BALLOON:
        *x = -12 + t * 88 / 620;
        *y = 26 + sway(t, 90, 2);
        break;
    case LP_BIRDS:
        *x = 74 - t / 2;
        *y = 9 + sway(t, 50, 2);
        break;
    case LP_TRAIN:
        *x = -6 + t * 110 / 260;
        *y = 78;
        break;
    case LP_SHOAL:
        *x = (aim & 1) ? -14 + t * 96 / 300 : 78 - t * 96 / 300;
        *y = 44 + aim * 8 + sway(t, 70, 5);
        break;
    case LP_TURTLE:
        *x = 78 - t * 94 / 560;
        *y = 62 + sway(t, 120, 6);
        break;
    case LP_SUBMARINE:
        *x = -16 + t * 98 / 460;
        *y = 88 + sway(t, 100, 3);
        break;
    case LP_TWISTER: /* whirls across, this way and that */
        *x = -12 + t * 88 / 190 + sway(t, 30, 5);
        *y = 98 + sway(t, 80, 10);
        break;
    case LP_PLANE: /* up and away, with a little dip on the way */
        *x = -8 + t * 2;
        *y = 96 - t * 2 + sway(t + 11, 44, 9);
        break;
    default:
        break;
    }
}

bool lp_world_invite(struct lp_game *g) {
    bool night = lp_is_night(g->back.hour), room = g->back.place == LP_ROOM;
    bool dry = g->back.weather != LP_RAIN && g->back.weather != LP_STORM;
    uint8_t weight[LP_VISITOR_COUNT] = {0};

    if (lp_aquarium(g)) {
        weight[LP_SHOAL] = 10;
        weight[LP_TURTLE] = 8;
        weight[LP_SUBMARINE] = 5;
    } else if (room) {
        weight[LP_TRAIN] = 12;
        weight[LP_GHOST] = night ? 10 : 0;
        weight[LP_SNAIL] = 1;
    } else {
        weight[LP_HEDGEHOG] = night ? 9 : 5;
        weight[LP_DUCKS] = night ? 2 : g->back.weather == LP_RAIN ? 14 : 8;
        weight[LP_MOLE] = g->back.place == LP_BEACH ? 0 : 7;
        weight[LP_GHOST] = night ? 7 : 0;
        weight[LP_UFO] = night ? 6 : 1;
        weight[LP_SNAIL] = dry ? 1 : 4;
        weight[LP_SHOOTING_STAR] = night && g->back.weather == LP_CLEAR ? 10 : 0;
        weight[LP_BALLOON] = !night && dry ? 6 : 0;
        weight[LP_BIRDS] = !night && dry ? 7 : 0;
        weight[LP_TWISTER] = g->back.weather == LP_WIND ? 16 : g->back.weather == LP_STORM ? 6 : 0;
    }
    int kind = lp_pick_fresh(g, weight, g->visited, LP_VISITOR_COUNT, 90u * MINUTE);
    if (kind <= 0) {
        return false;
    }
    g->back.visitor = (uint8_t)kind;
    g->back.aim = (uint8_t)rndn(g, 4);
    if (kind == LP_UFO && !g->linked) {
        g->back.aim = g->side; /* where somebody can see it */
    }
    g->back.visit_t = 0;
    g->visit_t = 0;
    g->visited[kind] = g->clock + 1;
    g->anchor = g->cam;
    return true;
}

static void visit_step(struct lp_game *g) {
    if (g->back.visitor != LP_NOBODY) {
        if (++g->visit_t >= lp_visit_length(g->back.visitor)) {
            g->back.visitor = LP_NOBODY;
            g->lifted = 0;
            g->visit_cool = (uint16_t)between(g, 2 * MINUTE, 6 * MINUTE);
        }
        g->back.visit_t = (uint8_t)(g->visit_t >> 5);
        return;
    }
    if (g->visit_cool > 0) {
        g->visit_cool--;
    } else if (g->trip || !lp_world_invite(g)) {
        g->visit_cool = MINUTE;
    }
}

/* =========================================================================
 *  Weather, places and the time of day
 * ========================================================================= */

void lp_world_weather(struct lp_game *g, uint8_t weather) {
    static const uint16_t minutes[LP_WEATHER_COUNT][2] = {
        [LP_CLEAR] = {5, 11}, [LP_RAIN] = {3, 6},  [LP_SNOW] = {4, 7},
        [LP_WIND] = {2, 5},   [LP_STORM] = {2, 3}, [LP_RAINBOW] = {1, 2},
        [LP_FOG] = {2, 4},
    };
    g->back.weather = weather;
    g->strike_t = (uint16_t)(weather == LP_STORM && chance(g, 60) ? between(g, 150, 600) : 0);
    g->weather_t = (uint16_t)between(g, minutes[weather][0] * MINUTE, minutes[weather][1] * MINUTE);
    if (chance(g, weather == LP_STORM ? 35 : weather == LP_RAIN ? 12 : 0)) {
        g->trip_wish = LP_ROOM + 1; /* better go home */
        g->place_t = (uint32_t)imin((int)g->place_t, 50);
    }

    uint8_t mark = g->back.mark;
    if (weather != LP_SNOW && mark >= LP_SNOW_1 && mark <= LP_SNOWMAN) {
        g->mark_t = (uint16_t)imin(g->mark_t, 40 * MINUTE / 10); /* it starts to melt */
    }
}

static void next_weather(struct lp_game *g) {
    uint8_t now = g->back.weather;
    bool night = lp_is_night(g->back.hour);
    if ((now == LP_RAIN || now == LP_STORM) && !night && chance(g, 60)) {
        lp_world_weather(g, LP_RAINBOW);
        return;
    }
    if (now != LP_CLEAR && chance(g, 75)) { /* mostly it clears up in between */
        lp_world_weather(g, LP_CLEAR);
        return;
    }
    if (g->back.hour < 6 && chance(g, 50)) { /* a misty morning */
        lp_world_weather(g, LP_FOG);
        return;
    }
    int r = rndn(g, 100);
    uint8_t next = r < 32   ? LP_RAIN
                   : r < 58 ? (g->back.place == LP_BEACH ? LP_WIND : LP_SNOW)
                   : r < 82 ? LP_WIND
                   : r < 92 ? LP_STORM
                            : LP_CLEAR;
    lp_world_weather(g, next);
}

void lp_world_place(struct lp_game *g, uint8_t place) {
    g->back.place = place;
    g->been[place] = g->clock + 1;
    /* home is for a nap, life happens outside */
    g->place_t = (uint32_t)(place == LP_ROOM ? between(g, 4, 7) : between(g, 10, 16)) * MINUTE;
    if (lp_aquarium(g)) {
        return;
    }
    g->cam = (int16_t)lp_place_origin(place);
    g->cam_acc = 0;
    g->bone = false; /* left behind */
    g->under.mark = LP_NO_MARK;
    g->back.mark = LP_NO_MARK;
    if (place == LP_BEACH && g->back.weather == LP_SNOW) {
        lp_world_weather(g, LP_CLEAR);
    }
}

void lp_world_mark(struct lp_game *g, uint8_t mark, int x, int y, uint16_t ticks) {
    if (lp_blazing(g) && mark < LP_SMOKE) {
        return; /* first things first */
    }
    if (mark >= LP_PUDDLE && g->back.mark >= LP_SNOW_1 && g->back.mark <= LP_CASTLE) {
        g->under.mark = g->back.mark; /* the snowman comes back afterwards */
        g->under.x = g->back.mark_x;
        g->under.y = g->back.mark_y;
        g->under.t = g->mark_t;
    }
    g->back.mark = mark;
    g->back.mark_x = (int16_t)x;
    g->back.mark_y = (uint8_t)iclamp(y, 0, LP_SCREEN_H - 1);
    g->mark_t = ticks;
}

static void mark_step(struct lp_game *g) {
    if (g->back.mark != LP_NO_MARK && g->back.mark != LP_MOUND) {
        if (g->mark_t > 0 && --g->mark_t > 0) {
            return;
        }
        switch (g->back.mark) { /* things vanish bit by bit */
        case LP_EGG: /* crack! */
            g->back.mark = LP_CHICK;
            g->mark_t = 70;
            return;
        case LP_BLAZE_3: /* nobody came: the rain puts it out */
        case LP_BLAZE_2:
        case LP_BLAZE_1:
            g->back.mark--;
            g->mark_t = 80;
            return;
        case LP_SMOKE: /* life goes on */
            g->back.mark = LP_SPROUT;
            g->mark_t = 1500;
            return;
        case LP_SNOWMAN:
        case LP_SNOW_2:
        case LP_CASTLE:
        case LP_SAND_2:
            g->back.mark--;
            g->mark_t = MINUTE / 2;
            return;
        default:
            g->back.mark = LP_NO_MARK;
            break;
        }
    }
    if (g->back.mark == LP_NO_MARK && g->under.mark != LP_NO_MARK) {
        uint8_t mark = g->under.mark;
        g->under.mark = LP_NO_MARK;
        lp_world_mark(g, mark, g->under.x, g->under.y, g->under.t);
    }
    if (g->back.mark == LP_NO_MARK && g->bone && !lp_aquarium(g)) {
        lp_world_mark(g, LP_MOUND, g->bone_x, g->bone_y, 0);
    }
}

/* Snow piles up, rain leaves puddles, and both take their time to go. */
static void ground_step(struct lp_game *g) {
    if (g->ground_t > 0) {
        g->ground_t--;
        return;
    }
    bool snows = g->back.weather == LP_SNOW;
    bool rains = g->back.weather == LP_RAIN || g->back.weather == LP_STORM;
    bool white = g->ground >= LP_WHITE_1 && g->ground <= LP_WHITE_3;
    bool wet = g->ground >= LP_WET_1;
    g->ground_t = snows || rains ? 260 : 800;
    if (snows && !wet) {
        g->ground = (uint8_t)imin(LP_WHITE_3, g->ground + 1);
    } else if (rains && !white) {
        g->ground = (uint8_t)(wet ? imin(LP_WET_3, g->ground + 1) : LP_WET_1);
    } else if (g->ground != LP_DRY) { /* melting, drying */
        g->ground = g->ground == LP_WET_1 || g->ground == LP_WHITE_1 ? LP_DRY : (uint8_t)(g->ground - 1);
    }
}

void lp_world_init(struct lp_game *g) {
    g->back.hour = 2; /* a new morning */
    g->hour_t = HOUR_TICKS;
    lp_world_place(g, LP_ROOM); /* they wake up at home and go out soon */
    g->place_t = (uint32_t)between(g, 600, 1200);
    g->nature_t = (uint16_t)between(g, 20 * MINUTE, 40 * MINUTE);
    g->weather_t = (uint16_t)between(g, 3 * MINUTE, 6 * MINUTE);
    g->visit_cool = (uint16_t)between(g, 2 * MINUTE, 3 * MINUTE);
    g->swap_t = (uint16_t)between(g, 20 * MINUTE, 30 * MINUTE);
}

void lp_world_step(struct lp_game *g) {
    if (g->hour_t == 0 || --g->hour_t == 0) {
        g->hour_t = HOUR_TICKS;
        g->back.hour = (uint8_t)((g->back.hour + 1) & 63);
    }
    if (g->weather_t == 0 || --g->weather_t == 0) {
        next_weather(g);
    }
    g->place_t -= g->place_t > 0; /* then it is time for an outing */
    visit_step(g);
    mark_step(g);
    ground_step(g);
}
