/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/atomic.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/split/central.h>

#include "lily58_oled.h"
#include "../boards/shields/nice_oled/widgets/util.h"

#define PORTRAIT_WIDTH CANVAS_WIDTH
#define PORTRAIT_HEIGHT CANVAS_HEIGHT
#define DISPLAY_WIDTH CANVAS_HEIGHT
#define DISPLAY_HEIGHT CANVAS_WIDTH
#define ANIMATION_TICK_MS 200
#define ACTIVE_MOVE_MS 240
#define IDLE_MOVE_MS 720
#define SLEEP_AFTER_MS 15000
#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#define REMOTE_PULSE_MIN_MS 120
#endif

/* Original 1-bit pixel art, drawn into a portrait 32x128 game field. */
static const char *const cat_art[] = {
    "...##........##...", "..####......####..", ".######....######.", ".################.", "##################", "##.############.##", "##.###.####.###.##", "##.############.##", ".################.", "..##############..", "...############...", "...##..####..##...", "..###.......###...", ".##..........##..."
};

static const char *const capy_art[] = {
    "......####........", "...##########.....", "..##############..", ".################.", "##################", "##################", "##.##############.", "##.##############.", "##################", ".################.", "..##############..", "...############...", "....##########....", ".....########....."
};

static const char *const frog_art[] = {
    "...####....####...", "..######..######..", ".######....######.", "..##############..", ".################.", "##.############.##", "##.############.##", ".################.", "..##############..", "...############...", "..##..######..##..", ".###........###...", "..##........##....", "...#........#....."
};

static const char *const hamster_art[] = {
    "....##......##....", "...####....####...", "..##############..", ".################.", "##################", "##.############.##", "##.###.####.###.##", "##.############.##", ".################.", "..##############..", "...############...", "...##..####..##...", "...###......###...", "....##......##...."
};

static const char *const banana_art[] = {
    "........##........", "......#####.......", "....########......", "...##########.....", "..############....", ".##############...", "################..", ".##############...", "..############....", "...##########.....", "....########......", "......######......", ".......####.......", "........##........"
};

static const char *const tamagotchi_art[] = {
    "......######......", "....############..", "..##############..", ".################.", "##################", "##.############.##", "##.############.##", "##.##........##.##", "##.##........##.##", "##.############.##", ".################.", "..##############..", "....##########....", "......######......"
};

static const char *const pet_names[] = {"CAT", "CAPY", "FROG", "HAM", "BANA", "TAMA"};

static lv_color_t portrait_buffer[PORTRAIT_WIDTH * PORTRAIT_HEIGHT];
static lv_obj_t *portrait_canvas;
static lv_timer_t *animation_timer;
static struct k_work render_work;
static bool oled_ready;
static lv_draw_rect_dsc_t pixel_rect;
static lv_draw_rect_dsc_t clear_rect;
static lv_draw_line_dsc_t pixel_line;
static bool styles_ready;

static atomic_t current_mode = ATOMIC_INIT(LILY58_OLED_MODE_CAT);
static atomic_t selected_pet = ATOMIC_INIT(LILY58_OLED_MODE_CAT);
static atomic_t game_step = ATOMIC_INIT(0);
static atomic_t activity_count = ATOMIC_INIT(0);
static atomic_t last_activity_ms = ATOMIC_INIT(0);
static atomic_t mood_level = ATOMIC_INIT(72);
static atomic_t energy_level = ATOMIC_INIT(78);
static atomic_t idle_frame = ATOMIC_INIT(0);
static uint32_t last_move_ms;
static uint32_t last_energy_ms;
static uint32_t last_mood_minute;

static void queue_render(void) {
    if (oled_ready && zmk_display_is_initialized()) {
        k_work_submit_to_queue(zmk_display_work_q(), &render_work);
    }
}

static void render_work_handler(struct k_work *work) {
    ARG_UNUSED(work);
    lily58_oled_refresh_screen();
}

void lily58_oled_action(uint32_t action) {
    if (action >= LILY58_OLED_SYNC_PHASE_BASE &&
        action < LILY58_OLED_SYNC_PHASE_BASE + 32) {
        uint32_t now = k_uptime_get_32();
        atomic_val_t count = atomic_inc(&activity_count) + 1;
        atomic_set(&game_step, (atomic_val_t)(action - LILY58_OLED_SYNC_PHASE_BASE));
        atomic_set(&last_activity_ms, (atomic_val_t)now);
        last_move_ms = now;
        if ((count % 8) == 0) {
            atomic_set(&mood_level, MIN(100, atomic_get(&mood_level) + 1));
        }
        queue_render();
        return;
    }
    if (action == LILY58_OLED_PULSE) {
        lily58_oled_note_key();
        return;
    }
    if (action > LILY58_OLED_MODE_CONFIG) {
        return;
    }

    uint32_t now = k_uptime_get_32();
    atomic_set(&current_mode, (atomic_val_t)action);
    if (action < LILY58_OLED_MODE_CONFIG) {
        atomic_set(&selected_pet, (atomic_val_t)action);
    }
    atomic_set(&game_step, 0);
    atomic_set(&last_activity_ms, (atomic_val_t)now);
    last_move_ms = now;
    queue_render();
}

uint8_t lily58_oled_note_key(void) {
    uint32_t now = k_uptime_get_32();
    atomic_val_t count = atomic_inc(&activity_count) + 1;
    atomic_set(&last_activity_ms, (atomic_val_t)now);
    atomic_inc(&game_step);
    last_move_ms = now;

    if ((count % 8) == 0) {
        atomic_set(&mood_level, MIN(100, atomic_get(&mood_level) + 1));
    }
    queue_render();
    return (uint8_t)(atomic_get(&game_step) & 31);
}

static void fill_pixel_rect(lv_obj_t *canvas, int x, int y, int width, int height,
                            bool foreground) {
    if (width <= 0 || height <= 0) {
        return;
    }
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

static void draw_bitmap(lv_obj_t *canvas, const char *const rows[], size_t height, int x, int y) {
    for (size_t row = 0; row < height; row++) {
        for (size_t col = 0; rows[row][col] != '\0'; col++) {
            if (rows[row][col] == '#') {
                fill_pixel_rect(canvas, x + (int)col, y + (int)row, 1, 1, true);
            }
        }
    }
}

static void draw_star(lv_obj_t *canvas, int x, int y, int frame) {
    draw_line(canvas, x - 2, y, x + 2, y);
    draw_line(canvas, x, y - 2, x, y + 2);
    if (frame & 1) {
        fill_pixel_rect(canvas, x - 1, y - 1, 2, 2, true);
    }
}

static void draw_plant(lv_obj_t *canvas, int x, int y, int flip) {
    draw_line(canvas, x + 2, y + 8, x + 2, y + 2);
    draw_line(canvas, x + 2, y + 5, x + (flip ? 0 : 4), y + 3);
    draw_line(canvas, x + 2, y + 7, x + (flip ? 4 : 0), y + 5);
    fill_pixel_rect(canvas, x + 1, y + 9, 3, 1, true);
}

static void draw_dream_star(lv_obj_t *canvas, int x, int y, int frame) {
    int bob = (frame / 3) & 1;
    draw_star(canvas, x, y - bob, frame);
}

static void draw_transition(lv_obj_t *canvas, int at_top, int frame) {
    int y = at_top ? 3 : PORTRAIT_HEIGHT - 15;
    draw_line(canvas, 11, y + 10, 11, y + 2);
    draw_line(canvas, 11, y + 2, 20, y + 2);
    draw_line(canvas, 20, y + 2, 20, y + 10);
    draw_line(canvas, 11, y + 10, 20, y + 10);
    if (frame & 1) {
        draw_star(canvas, 24, y + 6, frame);
    }
}

static void draw_habitat(lv_obj_t *canvas, uint32_t pet, int frame) {
    for (int i = 0; i < 5; i++) {
        int y = 16 + i * 22;
        int x = ((i + (int)pet) & 1) ? 2 : PORTRAIT_WIDTH - 7;
        draw_plant(canvas, x, y, (i + frame / 4) & 1);
    }

    switch (pet) {
    case LILY58_OLED_MODE_CAT:
        draw_line(canvas, 3, 112, 6, 109);
        draw_line(canvas, 6, 109, 9, 112);
        draw_line(canvas, 9, 112, 6, 115);
        draw_line(canvas, 6, 115, 3, 112);
        fill_pixel_rect(canvas, 5, 111, 2, 2, false);
        break;
    case LILY58_OLED_MODE_CAPYBARA:
        draw_line(canvas, 2, 116, 10, 116);
        draw_line(canvas, 18, 116, 29, 116);
        draw_line(canvas, 7, 120, 16, 120);
        draw_line(canvas, 21, 120, 28, 120);
        break;
    case LILY58_OLED_MODE_FROG:
        draw_line(canvas, 10, 117, 18, 117);
        draw_line(canvas, 12, 118, 16, 118);
        draw_star(canvas, 23, 112, frame);
        break;
    case LILY58_OLED_MODE_HAMSTER:
        fill_pixel_rect(canvas, 5, 116, 2, 2, true);
        fill_pixel_rect(canvas, 7, 114, 2, 2, true);
        fill_pixel_rect(canvas, 9, 116, 2, 2, true);
        break;
    case LILY58_OLED_MODE_BANANA:
        draw_star(canvas, 8, 116, frame);
        draw_star(canvas, 24, 119, frame + 1);
        break;
    default:
        draw_line(canvas, 10, 118, 22, 118);
        fill_pixel_rect(canvas, 15, 116, 2, 2, true);
        break;
    }
}

static void draw_eye(lv_obj_t *canvas, int x, int y, bool sleeping) {
    if (sleeping) {
        fill_pixel_rect(canvas, x, y + 1, 3, 1, true);
    } else {
        fill_pixel_rect(canvas, x + 1, y, 1, 2, false);
    }
}

static void draw_pet_face(lv_obj_t *canvas, uint32_t pet, int x, int y, int frame, bool sleeping,
                          bool tired, bool connected, int mood) {
    bool eyes_closed = sleeping || tired || (frame % 23) == 0;
    switch (pet) {
    case LILY58_OLED_MODE_CAT:
        draw_eye(canvas, x + 4, y + 4, eyes_closed);
        draw_eye(canvas, x + 12, y + 4, eyes_closed);
        fill_pixel_rect(canvas, x + 8, y + 7, 2, 1, false);
        draw_line(canvas, x + 9, y + 8, x + 7, y + 9);
        draw_line(canvas, x + 9, y + 8, x + 11, y + 9);
        draw_line(canvas, x + 1, y + 8, x + 5, y + 9);
        draw_line(canvas, x + 13, y + 9, x + 17, y + 8);
        draw_line(canvas, x + 1, y + 9, x + 5, y + 10);
        break;
    case LILY58_OLED_MODE_CAPYBARA:
        draw_eye(canvas, x + 5, y + 4, eyes_closed);
        fill_pixel_rect(canvas, x + 14, y + 6, 2, 2, false);
        fill_pixel_rect(canvas, x + 15, y + 6, 1, 1, true);
        draw_line(canvas, x + 12, y + 8, x + 14, y + 8);
        break;
    case LILY58_OLED_MODE_FROG:
        draw_eye(canvas, x + 3, y + 1, eyes_closed);
        draw_eye(canvas, x + 12, y + 1, eyes_closed);
        draw_line(canvas, x + 6, y + 8, x + 12, y + 8);
        draw_line(canvas, x + 6, y + 8, x + 5, y + 7);
        draw_line(canvas, x + 12, y + 8, x + 13, y + 7);
        break;
    case LILY58_OLED_MODE_HAMSTER:
        draw_eye(canvas, x + 4, y + 4, eyes_closed);
        draw_eye(canvas, x + 12, y + 4, eyes_closed);
        fill_pixel_rect(canvas, x + 8, y + 7, 2, 2, false);
        fill_pixel_rect(canvas, x + 3, y + 7, 2, 2, false);
        fill_pixel_rect(canvas, x + 13, y + 7, 2, 2, false);
        break;
    case LILY58_OLED_MODE_BANANA:
        draw_eye(canvas, x + 5, y + 5, eyes_closed);
        draw_eye(canvas, x + 12, y + 5, eyes_closed);
        draw_line(canvas, x + 7, y + 8, x + 11, y + 8);
        draw_line(canvas, x + 7, y + 8, x + 6, y + 7);
        draw_line(canvas, x + 11, y + 8, x + 12, y + 7);
        break;
    default:
        draw_eye(canvas, x + 6, y + 6, eyes_closed);
        draw_eye(canvas, x + 11, y + 6, eyes_closed);
        fill_pixel_rect(canvas, x + 8, y + 9, 2, 1, false);
        break;
    }

    if (sleeping) {
        draw_dream_star(canvas, x + 21, MAX(4, y - 7), frame);
        draw_text(canvas, "z", x + 17, MAX(0, y - 7), PORTRAIT_WIDTH - x - 17);
    } else if (mood > 88 && (frame & 3) == 0) {
        draw_dream_star(canvas, x + 21, y + 2, frame);
    } else if (mood < 55 && (frame % 12) < 6) {
        draw_line(canvas, x + 8, y + 9, x + 11, y + 9);
    }

    if (!connected) {
        draw_line(canvas, 25, 4, 29, 8);
        draw_line(canvas, 29, 4, 25, 8);
    }
}

static void draw_pet(lv_obj_t *canvas, uint32_t pet, int x, int y, int frame, bool sleeping,
                     bool connected, uint8_t battery, uint8_t energy, uint8_t activity) {
    const char *const *art = cat_art;
    size_t height = ARRAY_SIZE(cat_art);
    switch (pet) {
    case LILY58_OLED_MODE_CAPYBARA:
        art = capy_art;
        height = ARRAY_SIZE(capy_art);
        break;
    case LILY58_OLED_MODE_FROG:
        art = frog_art;
        height = ARRAY_SIZE(frog_art);
        break;
    case LILY58_OLED_MODE_HAMSTER:
        art = hamster_art;
        height = ARRAY_SIZE(hamster_art);
        break;
    case LILY58_OLED_MODE_BANANA:
        art = banana_art;
        height = ARRAY_SIZE(banana_art);
        break;
    case LILY58_OLED_MODE_TAMAGOTCHI:
        art = tamagotchi_art;
        height = ARRAY_SIZE(tamagotchi_art);
        break;
    default:
        break;
    }

    draw_bitmap(canvas, art, height, x, y);
    draw_pet_face(canvas, pet, x, y, frame, sleeping, energy < 25, connected,
                  atomic_get(&mood_level));

    switch (pet) {
    case LILY58_OLED_MODE_CAT: {
        int tail_lift = (frame / 3) & 1;
        draw_line(canvas, x + 17, y + 12, x + 19, y + 10 - tail_lift);
        draw_line(canvas, x + 19, y + 10 - tail_lift, x + 18, y + 8 - tail_lift);
        break;
    }
    case LILY58_OLED_MODE_CAPYBARA:
        draw_line(canvas, x + 14, y + 7, x + 16, y + 5);
        draw_line(canvas, x + 16, y + 5, x + 18, y + 5);
        if ((frame & 7) < 3) {
            fill_pixel_rect(canvas, x + 18, y + 4, 1, 1, false);
        }
        break;
    case LILY58_OLED_MODE_FROG:
        fill_pixel_rect(canvas, x + 8, y + 10, 3, 1, (frame & 3) == 0);
        break;
    case LILY58_OLED_MODE_HAMSTER:
        draw_line(canvas, x + 2, y + 9, x, y + 8);
        draw_line(canvas, x + 15, y + 9, x + 17, y + 8);
        fill_pixel_rect(canvas, x + 8, y + 11, 2, 1, (frame & 3) < 2);
        break;
    case LILY58_OLED_MODE_BANANA:
        draw_line(canvas, x + 2, y + 8, x, y + 6 + (frame & 1));
        draw_line(canvas, x + 15, y + 8, x + 17, y + 6 + ((frame + 1) & 1));
        break;
    case LILY58_OLED_MODE_TAMAGOTCHI:
        draw_line(canvas, x + 8, y + 1, x + 8, y - 2);
        draw_line(canvas, x + 8, y - 2, x + 10, y - 3);
        if (frame & 1) {
            fill_pixel_rect(canvas, x + 11, y - 1, 1, 1, true);
        }
        break;
    default:
        break;
    }

    if (!sleeping) {
        int step = (frame / 2 + activity) & 3;
        if (step < 2) {
            fill_pixel_rect(canvas, x + 3, y + 12, 3, step == 0 ? 2 : 1, true);
            fill_pixel_rect(canvas, x + 13, y + 12, 3, step == 0 ? 1 : 2, true);
        } else {
            fill_pixel_rect(canvas, x + 3, y + 12, 3, step == 2 ? 1 : 2, true);
            fill_pixel_rect(canvas, x + 13, y + 12, 3, step == 2 ? 2 : 1, true);
        }
        if ((activity & 3) == 0 && (frame & 1)) {
            draw_dream_star(canvas, x + 22, y + 4, frame);
        }
    }
    if (battery > 0 && battery < 15) {
        draw_line(canvas, 2, 4, 7, 4);
        draw_line(canvas, 2, 7, 7, 7);
        draw_line(canvas, 2, 4, 2, 7);
        draw_line(canvas, 7, 4, 7, 7);
        fill_pixel_rect(canvas, 4, 5, 2, 1, frame & 1);
    }
}

static void draw_config(lv_obj_t *canvas, const char *const status[4]) {
    char stat[8];
    draw_text(canvas, "CFG", 0, 2, PORTRAIT_WIDTH);
    draw_line(canvas, 2, 13, PORTRAIT_WIDTH - 3, 13);

    for (int i = 0; i < 4; i++) {
        if (status[i]) {
            draw_text(canvas, status[i], 0, 19 + i * 14, PORTRAIT_WIDTH);
        }
    }

    draw_text(canvas, "PET", 0, 78, PORTRAIT_WIDTH);
    draw_text(canvas, pet_names[atomic_get(&selected_pet)], 0, 90, PORTRAIT_WIDTH);
    snprintk(stat, sizeof(stat), "M%u", (unsigned)atomic_get(&mood_level));
    draw_text(canvas, stat, 0, 104, PORTRAIT_WIDTH);
    snprintk(stat, sizeof(stat), "E%u", (unsigned)atomic_get(&energy_level));
    draw_text(canvas, stat, 0, 118, PORTRAIT_WIDTH);
}

static void draw_game(lv_obj_t *canvas, bool central, bool connected, uint8_t battery) {
    uint32_t pet = (uint32_t)atomic_get(&selected_pet);
    uint32_t phase = (uint32_t)atomic_get(&game_step) % 32;
    uint32_t frame = (uint32_t)atomic_get(&idle_frame);
    uint32_t idle = k_uptime_get_32() - (uint32_t)atomic_get(&last_activity_ms);
    bool sleeping = idle >= SLEEP_AFTER_MS;
    bool pet_here = central ? phase < 16 : phase >= 16;
    int path_step = central ? (int)phase : (int)(phase - 16);
    int y = sleeping ? 53 : 7 + path_step * 6;
    uint8_t activity = (uint8_t)atomic_get(&activity_count);
    bool reacting = idle < 900;
    uint8_t pose = (uint8_t)((frame / 3 + activity) % 8);
    if (!sleeping && reacting && (pose == 1 || pose == 2)) {
        y = MAX(3, y - 5);
    } else if (!sleeping && pose == 5 && (path_step % 3) == 1) {
        y = MIN(PORTRAIT_HEIGHT - 20, y + 2);
    }
    int x = 6 + ((pose == 3 || pose == 4 || pose == 6) ? 1 : 0);

    draw_habitat(canvas, pet, (int)frame);
    if (pet_here) {
        draw_pet(canvas, pet, x, y, (int)frame, sleeping, connected, battery,
                 (uint8_t)atomic_get(&energy_level), activity);
    } else {
        draw_transition(canvas, !central, (int)frame);
    }
}

static void present_portrait(lv_obj_t *display_canvas, lv_color_t display_buffer[]) {
    for (int y = 0; y < PORTRAIT_HEIGHT; y++) {
        for (int x = 0; x < PORTRAIT_WIDTH; x++) {
            int display_x = PORTRAIT_HEIGHT - 1 - y;
            int display_y = x;
            display_buffer[display_y * DISPLAY_WIDTH + display_x] =
                portrait_buffer[y * PORTRAIT_WIDTH + x];
        }
    }
    lv_obj_invalidate(display_canvas);
}

void lily58_oled_draw(lv_obj_t *canvas, lv_color_t buffer[], const char *const status[4],
                      bool connected, uint8_t battery) {
    if (!portrait_canvas) {
        return;
    }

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

    lv_canvas_fill_bg(portrait_canvas, LVGL_BACKGROUND, LV_OPA_COVER);
    uint32_t mode = (uint32_t)atomic_get(&current_mode);
    if (mode == LILY58_OLED_MODE_CONFIG) {
        draw_config(portrait_canvas, status);
    } else {
#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
        draw_game(portrait_canvas, true, connected, battery);
#else
        draw_game(portrait_canvas, false, connected, battery);
#endif
    }

    present_portrait(canvas, buffer);
}

static void animation_tick(lv_timer_t *timer) {
    ARG_UNUSED(timer);
    uint32_t now = k_uptime_get_32();
    uint32_t last = (uint32_t)atomic_get(&last_activity_ms);
    uint32_t idle = now - last;
    bool sleeping = idle >= SLEEP_AFTER_MS;

    if (!sleeping) {
        uint32_t move_interval = idle < 1800 ? ACTIVE_MOVE_MS : IDLE_MOVE_MS;
        if ((uint32_t)(now - last_move_ms) >= move_interval) {
            atomic_inc(&game_step);
            last_move_ms = now;
        }
    }

    if (sleeping && (uint32_t)(now - last_energy_ms) >= 8000) {
        atomic_set(&energy_level, MIN(100, atomic_get(&energy_level) + 1));
        last_energy_ms = now;
    } else if (idle < 1800 && (uint32_t)(now - last_energy_ms) >= 30000) {
        atomic_set(&energy_level, MAX(20, atomic_get(&energy_level) - 1));
        last_energy_ms = now;
    }

    uint32_t minute = now / 60000;
    if (minute - last_mood_minute >= 10) {
        atomic_set(&mood_level, MAX(45, atomic_get(&mood_level) - 1));
        last_mood_minute = minute;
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
    uint8_t phase = lily58_oled_note_key();

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    struct zmk_behavior_binding remote = {
        .behavior_dev = DEVICE_DT_NAME(DT_NODELABEL(oled_action)),
        .param1 = LILY58_OLED_SYNC_PHASE_BASE + phase,
    };
    struct zmk_behavior_binding_event remote_event = {.timestamp = event->timestamp};
    zmk_split_central_invoke_behavior(0, &remote, remote_event, true);
#else
    ARG_UNUSED(phase);
#endif
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(lily58_oled_key_pulse, key_pulse_listener);
ZMK_SUBSCRIPTION(lily58_oled_key_pulse, zmk_keycode_state_changed);
#endif

void lily58_oled_init(lv_obj_t *parent) {
    if (oled_ready) {
        return;
    }

    portrait_canvas = lv_canvas_create(parent);
    lv_obj_set_size(portrait_canvas, PORTRAIT_WIDTH, PORTRAIT_HEIGHT);
    lv_canvas_set_buffer(portrait_canvas, portrait_buffer, PORTRAIT_WIDTH, PORTRAIT_HEIGHT,
                         LV_IMG_CF_TRUE_COLOR);
    lv_obj_add_flag(portrait_canvas, LV_OBJ_FLAG_HIDDEN);

    k_work_init(&render_work, render_work_handler);
    uint32_t now = k_uptime_get_32();
    atomic_set(&last_activity_ms, (atomic_val_t)now);
    last_move_ms = now;
    last_energy_ms = now;
    last_mood_minute = now / 60000;
    animation_timer = lv_timer_create(animation_tick, ANIMATION_TICK_MS, NULL);
    oled_ready = animation_timer != NULL;
    lily58_oled_refresh_screen();
}
