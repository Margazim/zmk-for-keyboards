/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/settings/settings.h>
#include <zephyr/sys/atomic.h>
#include <string.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/split/central.h>

#include "lily58_oled.h"
#include "../boards/shields/nice_oled/widgets/util.h"

#define DISPLAY_WIDTH 128
#define DISPLAY_HEIGHT 32
#define ART_LEFT 52
#define ART_WIDTH (DISPLAY_WIDTH - ART_LEFT)
#define SPRITE_SCALE 2
#define ACTIVE_ANIMATION_MS 220
#define IDLE_AFTER_MS 1800
#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#define REMOTE_PULSE_MIN_MS 160
#endif

/* Each row is a deliberately compact 1-bit sprite, enlarged uniformly at draw time. */
static const char *const cat_art[] = {
    "...##............##...", "..####..........####..", ".######........######.",
    "######################", "##.################.##", "##.###.##....##.###.##",
    "##.###.##....##.###.##", "##.################.##", ".####################.",
    "..##################..", "...##..########..##...", "...###..........###..."};

static const char *const capy_art[] = {
    "......########......", "....############....", "..################..", ".##################.",
    "####################", "##...####..####...##", "##...############.##", "##....##########...##",
    ".##################..", "..################..", "...####......####...", "...###........###...."};

static const char *const frog_art[] = {
    "...####......####...", "..######....######..", ".##################.", "####################",
    "##..##.########.##..##", "##..##.########.##..##", ".##################.",
    "..################..", "...##############...", "....############....", "...###........###...",
    "..###..........###..."};

static const char *const hamster_art[] = {
    "..###............###..", ".#####..........#####.", "######################", "##..##.########.##..##",
    "##..##.########.##..##", "##....##########....##", ".####################.",
    "..##################..", "...################...", "....###..####..###....", "....###..####..###....",
    ".....##........##....."};

static const char *const banana_art[] = {
    ".....##########.......", "....############......", "...#############......", "..#############.......",
    ".#############........", ".############.........", "..###########..........", "...#########...........",
    "....#######............", ".....#####.............", "......###..............", ".......#..............."};

static const char *const tamagotchi_art[] = {
    ".....############.....", "...################...", "..##################..", ".####################.",
    "##....############..##", "##....############..##", "##..................##", "##....############..##",
    ".####################.", "..########..########..", "...######....######...", "....###........###...."};

static lv_draw_rect_dsc_t pixel_rect;
static lv_draw_rect_dsc_t clear_rect;
static lv_draw_line_dsc_t pixel_line;
static bool styles_ready;
static bool oled_ready;
static lv_timer_t *animation_timer;
static struct k_work render_work;
static atomic_t current_mode = ATOMIC_INIT(LILY58_OLED_MODE_CAT);
static atomic_t movement_count = ATOMIC_INIT(0);
static atomic_t last_activity_ms = ATOMIC_INIT(0);
static atomic_t last_food_decay_minute = ATOMIC_INIT(0);
static atomic_t last_mood_decay_minute = ATOMIC_INIT(0);
static atomic_t food_level = ATOMIC_INIT(75);
static atomic_t mood_level = ATOMIC_INIT(70);
static atomic_t stats_dirty = ATOMIC_INIT(0);
static atomic_t idle_frame = ATOMIC_INIT(0);

struct saved_pet_stats {
    uint8_t food;
    uint8_t mood;
};

static void save_pet_stats(void) {
#if IS_ENABLED(CONFIG_SETTINGS)
    struct saved_pet_stats saved = {
        .food = (uint8_t)atomic_get(&food_level),
        .mood = (uint8_t)atomic_get(&mood_level),
    };
    settings_save_one("lily58/pet", &saved, sizeof(saved));
#endif
    atomic_set(&stats_dirty, 0);
}

#if IS_ENABLED(CONFIG_SETTINGS)
static int pet_settings_set(const char *name, size_t len, settings_read_cb read_cb, void *cb_arg) {
    if (strcmp(name, "pet") != 0 || len != sizeof(struct saved_pet_stats)) {
        return -EINVAL;
    }

    struct saved_pet_stats saved;
    ssize_t read = read_cb(cb_arg, &saved, sizeof(saved));
    if (read < 0) {
        return (int)read;
    }
    if (read != sizeof(saved) || saved.food > 100 || saved.mood > 100) {
        return -EINVAL;
    }

    atomic_set(&food_level, saved.food);
    atomic_set(&mood_level, saved.mood);
    return 0;
}

SETTINGS_STATIC_HANDLER_DEFINE(lily58_pet, "lily58", NULL, pet_settings_set, NULL, NULL);
#endif

static void apply_time_decay(void) {
    uint32_t minute = (uint32_t)(k_uptime_get() / 60000);
    uint32_t last_food = (uint32_t)atomic_get(&last_food_decay_minute);
    uint32_t last_mood = (uint32_t)atomic_get(&last_mood_decay_minute);
    uint32_t food_steps = (minute - last_food) / 5;
    uint32_t mood_steps = (minute - last_mood) / 10;

    if (food_steps) {
        atomic_set(&food_level, MAX(0, atomic_get(&food_level) - (int)food_steps));
        atomic_set(&last_food_decay_minute, last_food + food_steps * 5);
        atomic_set(&stats_dirty, 1);
    }
    if (mood_steps) {
        atomic_set(&mood_level, MAX(0, atomic_get(&mood_level) - (int)mood_steps));
        atomic_set(&last_mood_decay_minute, last_mood + mood_steps * 10);
        atomic_set(&stats_dirty, 1);
    }
}

static void queue_render(void) {
    if (oled_ready && zmk_display_is_initialized()) {
        k_work_submit_to_queue(zmk_display_work_q(), &render_work);
    }
}

static void render_work_handler(struct k_work *work) {
    ARG_UNUSED(work);
    if (animation_timer) {
        lv_timer_reset(animation_timer);
        lv_timer_resume(animation_timer);
    }
    lily58_oled_refresh_screen();
}

void lily58_oled_action(uint32_t action) {
    atomic_set(&last_activity_ms, (atomic_val_t)k_uptime_get_32());
    apply_time_decay();

    if (action <= LILY58_OLED_MODE_TAMAGOTCHI) {
        atomic_set(&current_mode, (atomic_val_t)action);
        atomic_set(&movement_count, 0);
        if (atomic_get(&stats_dirty)) {
            save_pet_stats();
        }
    } else if (action == LILY58_OLED_FEED) {
        atomic_set(&food_level, MIN(100, atomic_get(&food_level) + 25));
        atomic_set(&mood_level, MIN(100, atomic_get(&mood_level) + 2));
        atomic_set(&stats_dirty, 1);
        save_pet_stats();
    } else if (action == LILY58_OLED_PLAY) {
        atomic_set(&mood_level, MIN(100, atomic_get(&mood_level) + 25));
        atomic_set(&food_level, MAX(0, atomic_get(&food_level) - 5));
        atomic_set(&stats_dirty, 1);
        save_pet_stats();
    } else if (action == LILY58_OLED_PULSE) {
        lily58_oled_note_key();
        return;
    }

    queue_render();
}

void lily58_oled_note_key(void) {
    apply_time_decay();
    atomic_inc(&movement_count);
    atomic_set(&last_activity_ms, (atomic_val_t)k_uptime_get_32());

    if (atomic_get(&current_mode) == LILY58_OLED_MODE_TAMAGOTCHI &&
        (atomic_get(&movement_count) % 20) == 0) {
        atomic_set(&mood_level, MIN(100, atomic_get(&mood_level) + 1));
        atomic_set(&stats_dirty, 1);
    }
    queue_render();
}

static void fill_pixel_rect(lv_obj_t *canvas, int x, int y, int width, int height, bool foreground) {
    lv_canvas_draw_rect(canvas, x, y, width, height, foreground ? &pixel_rect : &clear_rect);
}

static void draw_line(lv_obj_t *canvas, int x1, int y1, int x2, int y2) {
    lv_point_t points[2] = {{.x = x1, .y = y1}, {.x = x2, .y = y2}};
    lv_canvas_draw_line(canvas, points, 2, &pixel_line);
}

static void draw_text(lv_obj_t *canvas, const char *text, int x, int y, int width) {
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init(&label);
    label.color = LVGL_FOREGROUND;
    label.font = &lv_font_unscii_8;
    label.align = LV_TEXT_ALIGN_LEFT;
    lv_canvas_draw_text(canvas, x, y, width, &label, text);
}

static void draw_bitmap(lv_obj_t *canvas, const char *const rows[], size_t height, int x, int y,
                        int scale) {
    for (size_t row = 0; row < height; row++) {
        for (size_t col = 0; rows[row][col] != '\0'; col++) {
            if (rows[row][col] == '#') {
                fill_pixel_rect(canvas, x + col * scale, y + row * scale, scale, scale, true);
            }
        }
    }
}

static void draw_meter(lv_obj_t *canvas, const char *name, int value, int x, int y, int width) {
    draw_text(canvas, name, x, y - 1, 6);
    fill_pixel_rect(canvas, x + 7, y + 1, width, 4, true);
    int interior = (width - 2) * CLAMP(value, 0, 100) / 100;
    int empty = width - 2 - interior;
    if (empty > 0) {
        fill_pixel_rect(canvas, x + 8 + interior, y + 2, empty, 2, false);
    }
}

static void draw_portal(lv_obj_t *canvas, int frame) {
    const int x = 70;
    const int y = 8;
    draw_line(canvas, x, y + 2, x, y + 18);
    draw_line(canvas, x, y + 2, x + 10, y);
    draw_line(canvas, x, y + 18, x + 10, y + 20);
    draw_line(canvas, x + 10, y, x + 10, y + 20);
    draw_line(canvas, x + 18, y + 10, x + 38, y + 10);
    draw_line(canvas, x + 32, y + 5, x + 38, y + 10);
    draw_line(canvas, x + 32, y + 15, x + 38, y + 10);
    if (frame & 1) {
        fill_pixel_rect(canvas, x + 46, y + 3, 2, 2, true);
        fill_pixel_rect(canvas, x + 50, y + 14, 2, 2, true);
    }
}

static void draw_theme_detail(lv_obj_t *canvas, uint32_t mode, int x, int y, int frame) {
    switch (mode) {
    case LILY58_OLED_MODE_CAT:
        draw_line(canvas, x + 1, y + 19, x - 4, y + 15);
        draw_line(canvas, x - 4, y + 15, x - 2, y + 10);
        fill_pixel_rect(canvas, x + 12, y + 9, 3, 4, false);
        fill_pixel_rect(canvas, x + 33, y + 9, 3, 4, false);
        fill_pixel_rect(canvas, x + 23, y + 15, 3, 2, false);
        draw_line(canvas, x + 24, y + 17, x + 20, y + 19);
        draw_line(canvas, x + 24, y + 17, x + 28, y + 19);
        draw_line(canvas, x + 3, y + 17, x + 12, y + 18);
        draw_line(canvas, x + 36, y + 18, x + 45, y + 17);
        if (frame & 1) {
            draw_line(canvas, x + 36, y + 4, x + 43, y + 1);
        }
        break;
    case LILY58_OLED_MODE_CAPYBARA:
        /* A sliced citrus fruit and two seeds keep the capybara silhouette distinct. */
        draw_line(canvas, x + 43, y + 5, x + 50, y + 9);
        draw_line(canvas, x + 50, y + 9, x + 48, y + 16);
        draw_line(canvas, x + 48, y + 16, x + 40, y + 18);
        draw_line(canvas, x + 40, y + 18, x + 37, y + 12);
        draw_line(canvas, x + 37, y + 12, x + 43, y + 5);
        fill_pixel_rect(canvas, x + 43, y + 9, 2, 2, false);
        fill_pixel_rect(canvas, x + 44, y + 14, 2, 2, false);
        fill_pixel_rect(canvas, x + 40, y + 11, 2, 2, false);
        fill_pixel_rect(canvas, x + 10, y + 9, 2, 3, false);
        fill_pixel_rect(canvas, x + 35, y + 12, 4, 3, false);
        fill_pixel_rect(canvas, x + 37, y + 12, 1, 1, true);
        break;
    case LILY58_OLED_MODE_FROG:
        draw_line(canvas, x - 3, y + 23, x + 44, y + 23);
        fill_pixel_rect(canvas, x + 3, y + 24, 4, 3, true);
        fill_pixel_rect(canvas, x + 35, y + 24, 4, 3, true);
        fill_pixel_rect(canvas, x + 11, y + 7, 3, 3, false);
        fill_pixel_rect(canvas, x + 26, y + 7, 3, 3, false);
        fill_pixel_rect(canvas, x + 16, y + 16, 9, 2, false);
        break;
    case LILY58_OLED_MODE_HAMSTER:
        draw_line(canvas, x + 43, y + 3, x + 51, y + 11);
        draw_line(canvas, x + 51, y + 11, x + 43, y + 19);
        draw_line(canvas, x + 43, y + 19, x + 35, y + 11);
        draw_line(canvas, x + 35, y + 11, x + 43, y + 3);
        fill_pixel_rect(canvas, x + 41, y + 9, 4, 4, false);
        fill_pixel_rect(canvas, x + 12, y + 8, 3, 3, false);
        fill_pixel_rect(canvas, x + 30, y + 8, 3, 3, false);
        fill_pixel_rect(canvas, x + 22, y + 13, 3, 2, false);
        fill_pixel_rect(canvas, x + 7, y + 15, 3, 2, false);
        fill_pixel_rect(canvas, x + 35, y + 15, 3, 2, false);
        if (frame & 1) {
            draw_line(canvas, x + 36, y + 5, x + 49, y + 17);
        }
        break;
    case LILY58_OLED_MODE_BANANA:
        fill_pixel_rect(canvas, x + 16, y + 10, 3, 3, false);
        fill_pixel_rect(canvas, x + 28, y + 10, 3, 3, false);
        fill_pixel_rect(canvas, x + 21, y + 16, 7, 2, false);
        draw_line(canvas, x + 46, y + 2, x + 51, y + 2);
        draw_line(canvas, x + 48, y + 4, x + 48, y + 7);
        draw_line(canvas, x + 41, y + 4, x + 44, y + 4);
        draw_line(canvas, x + 42, y + 3, x + 42, y + 6);
        draw_line(canvas, x + 36, y + 17, x + 40, y + 17);
        draw_line(canvas, x + 38, y + 15, x + 38, y + 19);
        break;
    default:
        break;
    }
}

static void draw_tamagotchi(lv_obj_t *canvas, int frame) {
    int x = 78 + ((frame & 1) ? 1 : 0);
    draw_bitmap(canvas, tamagotchi_art, ARRAY_SIZE(tamagotchi_art), x, 3, 1);
    fill_pixel_rect(canvas, x + 7, 10, 2, 2, false);
    fill_pixel_rect(canvas, x + 16, 10, 2, 2, false);
    draw_meter(canvas, "H", atomic_get(&food_level), 52, 21, 33);
    draw_meter(canvas, "J", atomic_get(&mood_level), 91, 21, 29);
    if (frame & 2) {
        fill_pixel_rect(canvas, x + 11, 15, 3, 1, false);
    }
}

static void draw_art(lv_obj_t *canvas) {
    if (!styles_ready) {
        lv_draw_rect_dsc_init(&pixel_rect);
        pixel_rect.bg_color = LVGL_FOREGROUND;
        pixel_rect.bg_opa = LV_OPA_COVER;
        lv_draw_rect_dsc_init(&clear_rect);
        clear_rect.bg_color = LVGL_BACKGROUND;
        clear_rect.bg_opa = LV_OPA_COVER;
        lv_draw_line_dsc_init(&pixel_line);
        pixel_line.color = LVGL_FOREGROUND;
        pixel_line.width = 1;
        styles_ready = true;
    }

    fill_pixel_rect(canvas, ART_LEFT - 1, 0, 1, DISPLAY_HEIGHT, true);
    uint32_t mode = (uint32_t)atomic_get(&current_mode);
    uint32_t movement = (uint32_t)atomic_get(&movement_count);
    int phase = movement % 8;
    int frame = atomic_get(&idle_frame);

    if (mode == LILY58_OLED_MODE_TAMAGOTCHI) {
        draw_tamagotchi(canvas, frame);
        return;
    }

#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    bool visible = phase < 4;
    int local_step = phase;
#else
    bool visible = phase >= 4;
    int local_step = phase - 4;
#endif

    if (!visible) {
        draw_portal(canvas, (int)(movement + (uint32_t)frame));
        return;
    }

    const char *const *art = cat_art;
    size_t height = ARRAY_SIZE(cat_art);
    if (mode == LILY58_OLED_MODE_CAPYBARA) {
        art = capy_art;
        height = ARRAY_SIZE(capy_art);
    } else if (mode == LILY58_OLED_MODE_FROG) {
        art = frog_art;
        height = ARRAY_SIZE(frog_art);
    } else if (mode == LILY58_OLED_MODE_HAMSTER) {
        art = hamster_art;
        height = ARRAY_SIZE(hamster_art);
    } else if (mode == LILY58_OLED_MODE_BANANA) {
        art = banana_art;
        height = ARRAY_SIZE(banana_art);
    }

    int x = 54 + local_step * 5;
    int y = 4 + ((frame & 1) ? 1 : 0);
    draw_bitmap(canvas, art, height, x, y, SPRITE_SCALE);
    draw_theme_detail(canvas, mode, x, y, (int)(movement + (uint32_t)frame));
}

void lily58_oled_draw(lv_obj_t *canvas, const char *line0, const char *line1, const char *line2) {
    /* Clear the entire physical canvas before every frame to prevent stale pixels. */
    lv_canvas_fill_bg(canvas, LVGL_BACKGROUND, LV_OPA_COVER);
    draw_text(canvas, line0, 2, 1, ART_LEFT - 3);
    draw_text(canvas, line1, 2, 11, ART_LEFT - 3);
    draw_text(canvas, line2, 2, 22, ART_LEFT - 3);
    draw_art(canvas);
}

static void animation_tick(lv_timer_t *timer) {
    uint32_t last = (uint32_t)atomic_get(&last_activity_ms);
    if ((uint32_t)(k_uptime_get_32() - last) >= IDLE_AFTER_MS) {
        if (atomic_get(&current_mode) == LILY58_OLED_MODE_TAMAGOTCHI && atomic_get(&stats_dirty)) {
            save_pet_stats();
        }
        lv_timer_pause(timer);
        return;
    }
    atomic_inc(&idle_frame);
    lily58_oled_refresh_screen();
}

#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
static int key_pulse_listener(const zmk_event_t *eh) {
    const struct zmk_keycode_state_changed *event = as_zmk_keycode_state_changed(eh);
    static uint32_t last_remote_pulse;
    if (!event || !event->state) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    uint32_t now = k_uptime_get_32();
    if ((uint32_t)(now - last_remote_pulse) < REMOTE_PULSE_MIN_MS) {
        return ZMK_EV_EVENT_BUBBLE;
    }
    last_remote_pulse = now;
    lily58_oled_note_key();

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    struct zmk_behavior_binding remote = {
        .behavior_dev = DEVICE_DT_NAME(DT_NODELABEL(oled_action)),
        .param1 = LILY58_OLED_PULSE,
    };
    struct zmk_behavior_binding_event remote_event = {.timestamp = event->timestamp};
    zmk_split_central_invoke_behavior(0, &remote, remote_event, true);
#endif
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(lily58_oled_key_pulse, key_pulse_listener);
ZMK_SUBSCRIPTION(lily58_oled_key_pulse, zmk_keycode_state_changed);
#endif

void lily58_oled_init(void) {
    if (oled_ready) {
        return;
    }

    k_work_init(&render_work, render_work_handler);
    uint32_t minute = (uint32_t)(k_uptime_get() / 60000);
    atomic_set(&last_food_decay_minute, (atomic_val_t)minute);
    atomic_set(&last_mood_decay_minute, (atomic_val_t)minute);
    atomic_set(&last_activity_ms, (atomic_val_t)k_uptime_get_32());
    animation_timer = lv_timer_create(animation_tick, ACTIVE_ANIMATION_MS, NULL);
    oled_ready = animation_timer != NULL;
    lily58_oled_refresh_screen();
}
