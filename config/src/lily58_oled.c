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

#define PANEL_WIDTH 64
#define PANEL_HEIGHT 32
#define PET_WIDTH 20
#define PET_HEIGHT 12
#define ACTIVE_ANIMATION_MS 220
#define IDLE_AFTER_MS 1800
#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#define REMOTE_PULSE_MIN_MS 160
#endif

static const char *const mode_labels[] = {
    "CAT RUN", "CAPY", "FROG", "HAM", "BANANA", "TAMAGO"};

static const char *const cat_art[PET_HEIGHT] = {
    "....##......##..", "...####....####.", "..######..######", ".##############.",
    ".##.####..####.#.", ".##############..", "..#############..", "...###########...",
    "..#############..", ".##..########..##.", ".....##..##.......", "....###..###......"};

static const char *const capy_art[PET_HEIGHT] = {
    "................", ".....##.........", "....######......", "..###########...",
    ".##############..", ".###.###########.", ".###############.", "..##############.",
    "..#############..", "...###########...", "....##....##......", "....##....##......"};

static const char *const frog_art[PET_HEIGHT] = {
    "...##......##....", "..####....####...", "..####....####...", ".##############..",
    "################.", "###.########.###..", ".##############..", "..############...",
    "...##########.....", "...##.####.##......", "....#..##..#.......", "................"};

static const char *const hamster_art[PET_HEIGHT] = {
    ".....######.......", "...##########.....", "..############....", ".##############...",
    ".###.########.###..", ".###############...", ".###############...", "..#############....",
    "...###########.....", ".....########.......", "....##..##..##......", "....##..##..##......"};

static const char *const banana_art[PET_HEIGHT] = {
    ".......###........", "......#####.......", ".....######.......", "....#######.......",
    "...#######........", "..#######.........", ".#######..........", ".######...........",
    "..#####...........", "...####............", "....##.............", ".....#............."};

static const char *const tamagotchi_art[PET_HEIGHT] = {
    ".....######.......", "...##########.....", "..############....", ".##############...",
    ".##..########..##..", ".###############...", ".###############...", ".###############...",
    "..######..######...", "...#####..#####....", "....###....###.....", ".................."};

static lv_color_t panel_buffer[PANEL_WIDTH * PANEL_HEIGHT];
static lv_obj_t *panel;
static lv_timer_t *animation_timer;
static lv_draw_rect_dsc_t foreground_rect;
static lv_draw_rect_dsc_t background_rect;
static lv_draw_line_dsc_t line_style;
static atomic_t current_mode = ATOMIC_INIT(LILY58_OLED_MODE_CAT);
static atomic_t movement_count = ATOMIC_INIT(0);
static atomic_t last_activity_ms = ATOMIC_INIT(0);
static atomic_t last_food_decay_minute = ATOMIC_INIT(0);
static atomic_t last_mood_decay_minute = ATOMIC_INIT(0);
static atomic_t food_level = ATOMIC_INIT(75);
static atomic_t mood_level = ATOMIC_INIT(70);
static atomic_t stats_dirty = ATOMIC_INIT(0);
static atomic_t idle_frame = ATOMIC_INIT(0);
static bool styles_ready;
static struct k_work render_work;

struct saved_pet_stats {
    uint8_t food;
    uint8_t mood;
};

static void draw_scene(void);

static void render_work_handler(struct k_work *work) {
    ARG_UNUSED(work);
    if (animation_timer) {
        lv_timer_reset(animation_timer);
        lv_timer_resume(animation_timer);
    }
    draw_scene();
}

static void queue_render(void) {
    if (panel && zmk_display_is_initialized()) {
        k_work_submit_to_queue(zmk_display_work_q(), &render_work);
    }
}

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
        int next = MAX(0, atomic_get(&food_level) - (int)food_steps);
        atomic_set(&food_level, next);
        atomic_set(&last_food_decay_minute, last_food + food_steps * 5);
        atomic_set(&stats_dirty, 1);
    }
    if (mood_steps) {
        int next = MAX(0, atomic_get(&mood_level) - (int)mood_steps);
        atomic_set(&mood_level, next);
        atomic_set(&last_mood_decay_minute, last_mood + mood_steps * 10);
        atomic_set(&stats_dirty, 1);
    }
}

void lily58_oled_action(uint32_t action) {
    uint32_t now = k_uptime_get_32();
    atomic_set(&last_activity_ms, (atomic_val_t)now);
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

static void draw_filled_rect(int x, int y, int width, int height, bool foreground) {
    lv_canvas_draw_rect(panel, x, y, width, height,
                        foreground ? &foreground_rect : &background_rect);
}

static void draw_line(int x1, int y1, int x2, int y2) {
    lv_point_t points[2] = {{.x = x1, .y = y1}, {.x = x2, .y = y2}};
    lv_canvas_draw_line(panel, points, 2, &line_style);
}

static void draw_label(const char *text, int x, int y) {
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init(&label);
    label.color = LVGL_FOREGROUND;
    label.font = &lv_font_unscii_8;
    label.align = LV_TEXT_ALIGN_LEFT;
    lv_canvas_draw_text(panel, x, y, PANEL_WIDTH - x, &label, text);
}

static void draw_bitmap(const char *const rows[PET_HEIGHT], int x, int y, int scale) {
    for (int row = 0; row < PET_HEIGHT; row++) {
        size_t row_width = MIN(strlen(rows[row]), PET_WIDTH);
        for (int col = 0; col < row_width; col++) {
            if (rows[row][col] == '#') {
                draw_filled_rect(x + col * scale, y + row * scale, scale, scale, true);
            }
        }
    }
}

static void draw_meter(const char *label, int value, int y) {
    draw_label(label, 2, y - 2);
    draw_filled_rect(11, y, 48, 5, true);
    if (value < 100) {
        draw_filled_rect(12 + (value * 46) / 100, y + 1, 46 - (value * 46) / 100, 3, false);
    }
}

static void draw_portal(int frame) {
    draw_line(14, 11, 14, 21);
    draw_line(14, 11, 21, 7);
    draw_line(14, 21, 21, 25);
    draw_line(21, 7, 21, 25);
    draw_line(28, 16, 43, 16);
    draw_line(39, 12, 43, 16);
    draw_line(39, 20, 43, 16);
    if (frame & 1) {
        draw_filled_rect(47, 14, 2, 2, true);
        draw_filled_rect(52, 18, 2, 2, true);
    }
    draw_label("HOP!", 25, 4);
}

static void draw_theme_detail(uint32_t mode, int x, int y, int frame) {
    switch (mode) {
    case LILY58_OLED_MODE_CAT:
        draw_line(x + 2, y + 20, x - 1, y + 16);
        draw_line(x - 1, y + 16, x + 1, y + 12);
        draw_filled_rect(x + 10, y + 8, 2, 2, false);
        draw_filled_rect(x + 22, y + 8, 2, 2, false);
        if (frame & 1) draw_line(x + 28, y + 4, x + 34, y + 1);
        break;
    case LILY58_OLED_MODE_CAPYBARA:
        draw_filled_rect(x + 25, y + 9, 8, 8, true);
        draw_filled_rect(x + 27, y + 11, 4, 4, false);
        draw_filled_rect(x + 10, y + 8, 2, 2, false);
        draw_line(x + 8, y + 1, x + 8, y - 2);
        draw_line(x + 12, y + 1, x + 12, y - 3);
        break;
    case LILY58_OLED_MODE_FROG:
        draw_filled_rect(x + 8, y + 4, 4, 4, false);
        draw_filled_rect(x + 22, y + 4, 4, 4, false);
        draw_line(x - 2, y + 25, x + 33, y + 25);
        draw_filled_rect(x + 2, y + 26, 4, 3, true);
        draw_filled_rect(x + 26, y + 26, 4, 3, true);
        break;
    case LILY58_OLED_MODE_HAMSTER:
        draw_filled_rect(x + 10, y + 8, 2, 2, false);
        draw_filled_rect(x + 22, y + 8, 2, 2, false);
        draw_line(x + 36, y + 7, x + 42, y + 13);
        draw_line(x + 42, y + 13, x + 36, y + 19);
        draw_line(x + 36, y + 19, x + 30, y + 13);
        draw_line(x + 30, y + 13, x + 36, y + 7);
        if (frame & 1) draw_line(x + 31, y + 10, x + 41, y + 16);
        break;
    case LILY58_OLED_MODE_BANANA:
        draw_line(x + 10, y + 18, x + 23, y + 4);
        draw_line(x + 13, y + 20, x + 27, y + 7);
        draw_line(x + 9, y + 18, x + 5, y + 14);
        draw_line(x + 23, y + 4, x + 27, y + 5);
        draw_filled_rect(x + 34, y + 2, 2, 5, true);
        draw_filled_rect(x + 32, y + 5, 6, 2, true);
        draw_filled_rect(x + 42, y + 8, 2, 5, true);
        draw_filled_rect(x + 40, y + 11, 6, 2, true);
        break;
    default:
        break;
    }
}

static void draw_tamagotchi(int step) {
    int x = 4 + (step * 4);
    int y = 8 + (atomic_get(&idle_frame) & 1);
    draw_bitmap(tamagotchi_art, x, y, 1);
    draw_filled_rect(x + 4, y + 5, 2, 2, false);
    draw_filled_rect(x + 10, y + 5, 2, 2, false);
    draw_label("TAMA", 39, 5);
    draw_meter("H", atomic_get(&food_level), 21);
    draw_meter("J", atomic_get(&mood_level), 27);
    draw_filled_rect(55, 7, 2, 2, true);
    draw_filled_rect(53, 9, 6, 2, true);
    draw_filled_rect(55, 11, 2, 2, true);
}

static void draw_scene(void) {
    if (!panel) {
        return;
    }

    if (!styles_ready) {
        lv_draw_rect_dsc_init(&foreground_rect);
        foreground_rect.bg_color = LVGL_FOREGROUND;
        foreground_rect.bg_opa = LV_OPA_COVER;
        lv_draw_rect_dsc_init(&background_rect);
        background_rect.bg_color = LVGL_BACKGROUND;
        background_rect.bg_opa = LV_OPA_COVER;
        lv_draw_line_dsc_init(&line_style);
        line_style.color = LVGL_FOREGROUND;
        line_style.width = 1;
        styles_ready = true;
    }

    lv_canvas_fill_bg(panel, LVGL_BACKGROUND, LV_OPA_COVER);
    uint32_t mode = (uint32_t)atomic_get(&current_mode);
    uint32_t movement = (uint32_t)atomic_get(&movement_count);
    int phase = movement % 8;
    int idle = atomic_get(&idle_frame);

    draw_label(mode_labels[MIN(mode, LILY58_OLED_MODE_TAMAGOTCHI)], 2, 0);
    draw_line(1, 31, 62, 31);
    if ((idle & 1) == 0) {
        draw_filled_rect(5, 27, 1, 1, true);
        draw_filled_rect(57, 8, 1, 1, true);
    }

    if (mode == LILY58_OLED_MODE_TAMAGOTCHI) {
        draw_tamagotchi(phase % 4);
        return;
    }

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    bool visible = phase < 4;
    int local_step = phase;
#else
    bool visible = phase >= 4;
    int local_step = phase - 4;
#endif

    if (!visible) {
        draw_portal((int)(movement + (uint32_t)idle));
        return;
    }

    const char *const *art = cat_art;
    if (mode == LILY58_OLED_MODE_CAPYBARA) art = capy_art;
    if (mode == LILY58_OLED_MODE_FROG) art = frog_art;
    if (mode == LILY58_OLED_MODE_HAMSTER) art = hamster_art;
    if (mode == LILY58_OLED_MODE_BANANA) art = banana_art;

    int x = 2 + local_step * 6;
    int y = 8 + ((idle & 1) ? 1 : 0);
    draw_bitmap(art, x, y, 2);
    draw_theme_detail(mode, x, y, (int)(movement + (uint32_t)idle));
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
    draw_scene();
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

void lily58_oled_init(lv_obj_t *parent) {
    if (panel) {
        return;
    }

    k_work_init(&render_work, render_work_handler);
    atomic_set(&last_food_decay_minute, (atomic_val_t)(k_uptime_get() / 60000));
    atomic_set(&last_mood_decay_minute, (atomic_val_t)(k_uptime_get() / 60000));
    atomic_set(&last_activity_ms, (atomic_val_t)k_uptime_get_32());

    panel = lv_canvas_create(parent);
    lv_obj_set_size(panel, PANEL_WIDTH, PANEL_HEIGHT);
    lv_obj_align(panel, LV_ALIGN_TOP_LEFT, 64, 0);
    lv_canvas_set_buffer(panel, panel_buffer, PANEL_WIDTH, PANEL_HEIGHT, LV_IMG_CF_TRUE_COLOR);

    animation_timer = lv_timer_create(animation_tick, ACTIVE_ANIMATION_MS, NULL);
    draw_scene();
}
