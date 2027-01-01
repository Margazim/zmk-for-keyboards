/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * ZMK side of the Lily58 OLED pet. The pet itself lives in lily58_pet.c.
 *
 * The central half simulates and streams a 63 bit scene to the peripheral,
 * which only draws it. Without a split link each half runs its own pet.
 */

#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/atomic.h>
#include <zmk/behavior.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/split/central.h>

#include "lily58_oled.h"
#include "lily58_pet.h"
#include <fonts.h>
#include "../boards/shields/nice_oled/widgets/util.h"

#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#define LILY58_IS_CENTRAL 1
#define LILY58_SIDE 0
#else
#define LILY58_IS_CENTRAL 0
#define LILY58_SIDE 1
#endif

#define STATS_EVERY 20     /* ticks */
#define KEEPALIVE_EVERY 10 /* ticks */
#define RX_TIMEOUT_MS 2500

BUILD_ASSERT(CANVAS_WIDTH == LP_SCREEN_W && CANVAS_HEIGHT == LP_SCREEN_H,
             "the pet is drawn for a portrait 32x128 OLED");

static struct lp_game game;
static struct lp_scene scene;
static struct lp_fx fx;
static uint8_t pixels[LP_FB_SIZE];

/* The status screen draws text, which needs a real LVGL canvas. */
static lv_color_t text_buffer[CANVAS_WIDTH * CANVAS_HEIGHT];
static lv_obj_t *text_canvas;
static lv_timer_t *tick_timer;
static struct k_work render_work;
static bool ready;

static bool linked = true;
static bool host_connected, charging;
static uint8_t battery;
static uint32_t ticks;

static atomic_t current_mode = ATOMIC_INIT(LILY58_OLED_MODE_CAT);
static atomic_t selected_pet = ATOMIC_INIT(LILY58_OLED_MODE_CAT);
static atomic_t keys_left = ATOMIC_INIT(0);
static atomic_t keys_right = ATOMIC_INIT(0);
static atomic_t enters = ATOMIC_INIT(0);
static atomic_t backspaces = ATOMIC_INIT(0);

#if !LILY58_IS_CENTRAL
static struct k_spinlock rx_lock;
static uint32_t rx_first, rx_second, rx_at;
static bool rx_valid;
static atomic_t rx_energy = ATOMIC_INIT(78);
static atomic_t rx_mood = ATOMIC_INIT(72);
#endif

static const char *const pet_names[] = {"CAT", "CAPY", "FROG", "HAM", "BAN", "TAMA"};

/* ---------- input ---------- */

static int pet_key_listener(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *position = as_zmk_position_state_changed(eh);
    if (position != NULL) {
        if (position->state) {
            /* local keys on the central are the left half, everything else the right */
            bool left = LILY58_IS_CENTRAL &&
                        position->source == ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL;
            atomic_inc(left ? &keys_left : &keys_right);
        }
        return ZMK_EV_EVENT_BUBBLE;
    }

#if LILY58_IS_CENTRAL
    const struct zmk_keycode_state_changed *key = as_zmk_keycode_state_changed(eh);
    if (key != NULL && key->state && key->usage_page == 0x07) { /* HID keyboard page */
        if (key->keycode == 0x28) { /* Enter */
            atomic_inc(&enters);
        } else if (key->keycode == 0x2A) { /* Backspace */
            atomic_inc(&backspaces);
        }
    }
#endif
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(lily58_oled_keys, pet_key_listener);
ZMK_SUBSCRIPTION(lily58_oled_keys, zmk_position_state_changed);
#if LILY58_IS_CENTRAL
ZMK_SUBSCRIPTION(lily58_oled_keys, zmk_keycode_state_changed);
#endif

static uint8_t take(atomic_t *counter) {
    atomic_val_t n = atomic_set(counter, 0);
    return (uint8_t)MIN(n, 15);
}

static void step_game(void) {
    struct lp_input input = {
        .keys_left = take(&keys_left),
        .keys_right = take(&keys_right),
        .enters = take(&enters),
        .backspaces = take(&backspaces),
        .linked = LILY58_IS_CENTRAL && linked,
        .host_connected = LILY58_IS_CENTRAL ? host_connected : true,
        .charging = charging,
        .battery = battery,
    };
    lp_game_set_species(&game, (uint8_t)atomic_get(&selected_pet));
    lp_game_step(&game, &input);
    scene = game.scene;
}

/* ---------- split link ---------- */

#if LILY58_IS_CENTRAL
static void send_packet(uint32_t first, uint32_t second) {
    struct zmk_behavior_binding binding = {
        .behavior_dev = DEVICE_DT_NAME(DT_NODELABEL(oled_action)),
        .param1 = first,
        .param2 = second,
    };
    struct zmk_behavior_binding_event event = {
        .layer = 0,
        .position = 0,
        .timestamp = k_uptime_get(),
#if IS_ENABLED(CONFIG_ZMK_SPLIT)
        .source = 0,
#endif
    };
    (void)zmk_split_central_invoke_behavior(0, &binding, event, true);
}

/* The peripheral reports its battery while connected and 0 once it is gone. */
static bool peripheral_present(void) {
#if IS_ENABLED(CONFIG_ZMK_SPLIT_BLE_CENTRAL_BATTERY_LEVEL_FETCHING)
    uint8_t level = 0;
    return zmk_split_central_get_peripheral_battery_level(0, &level) == 0 && level > 0;
#else
    return IS_ENABLED(CONFIG_ZMK_SPLIT);
#endif
}

static void send_scene(void) {
    static uint32_t last_first, last_second, last_sent;
    uint32_t first, second;

    if (!linked || !IS_ENABLED(CONFIG_ZMK_SPLIT)) {
        return;
    }
    lp_scene_pack(&game.scene, &first, &second);
    if (first != last_first || second != last_second || ticks - last_sent >= KEEPALIVE_EVERY) {
        send_packet(first, second);
        last_first = first;
        last_second = second;
        last_sent = ticks;
    }
    if (ticks % STATS_EVERY == 0) {
        send_packet(LP_PACKET_STATS | game.energy | ((uint32_t)game.mood << 8), 0);
    }
}

static void tick(void) {
    bool present = peripheral_present();
    if (present && !linked) { /* a reconnected half missed the screen mode */
        send_packet((uint32_t)atomic_get(&current_mode), 0);
    }
    linked = present;
    step_game();
    send_scene();
}
#else
static void tick(void) {
    bool fresh = false;
    k_spinlock_key_t key = k_spin_lock(&rx_lock);
    uint32_t first = rx_first, second = rx_second;
    fresh = rx_valid && (k_uptime_get_32() - rx_at) < RX_TIMEOUT_MS;
    k_spin_unlock(&rx_lock, key);

    if (fresh) {
        lp_scene_unpack(&scene, first, second);
        linked = true;
        game.energy = (uint8_t)atomic_get(&rx_energy);
        game.mood = (uint8_t)atomic_get(&rx_mood);
        /* drop local key presses, the central already reacts to them */
        (void)take(&keys_left);
        (void)take(&keys_right);
    } else {
        linked = false;
        step_game();
    }
}
#endif

static bool status_screen_selected(void) {
    return atomic_get(&current_mode) == LILY58_OLED_MODE_CONFIG;
}

static void tick_handler(lv_timer_t *timer) {
    ARG_UNUSED(timer);
    ticks++;
    tick();
    lp_fx_step(&fx, &scene);

    /* sleeping and reading the status page need far fewer frames */
    bool calm = scene.action == LP_SLEEP || status_screen_selected();
    if (!calm || ticks % 4 == 0) {
        lily58_oled_refresh_screen();
    }
}

/* ---------- screen ---------- */

static void draw_bar(int y, uint8_t value) {
    lv_draw_rect_dsc_t on, off;
    init_rect_dsc(&on, LVGL_FOREGROUND);
    init_rect_dsc(&off, LVGL_BACKGROUND);
    lv_canvas_draw_rect(text_canvas, 1, y, 30, 6, &on);
    lv_canvas_draw_rect(text_canvas, 2, y + 1, 28, 4, &off);
    if (value > 0) {
        lv_canvas_draw_rect(text_canvas, 2, y + 1, MAX(1, 28 * MIN(value, 100) / 100), 4, &on);
    }
}

static void draw_status(const char *const *lines) {
    lv_draw_label_dsc_t text;
    lv_draw_rect_dsc_t line;
    init_label_dsc(&text, LVGL_FOREGROUND, &pixel_operator_mono_8, LV_TEXT_ALIGN_LEFT);
    init_rect_dsc(&line, LVGL_FOREGROUND);

    lv_canvas_fill_bg(text_canvas, LVGL_BACKGROUND, LV_OPA_COVER);
    lv_canvas_draw_text(text_canvas, 0, 1, CANVAS_WIDTH, &text, "CFG");
    lv_canvas_draw_rect(text_canvas, 1, 12, 30, 1, &line);
    for (int i = 0; i < 4; i++) {
        lv_canvas_draw_text(text_canvas, 0, 16 + i * 11, CANVAS_WIDTH, &text, lines[i]);
    }
    lv_canvas_draw_rect(text_canvas, 1, 61, 30, 1, &line);
    lv_canvas_draw_text(text_canvas, 0, 65, CANVAS_WIDTH, &text, "PET");
    lv_canvas_draw_text(text_canvas, 0, 76, CANVAS_WIDTH, &text,
                        pet_names[MIN(atomic_get(&selected_pet), LP_SPECIES_COUNT - 1)]);
    lv_canvas_draw_text(text_canvas, 0, 88, CANVAS_WIDTH, &text, "MOOD");
    draw_bar(99, game.mood);
    lv_canvas_draw_text(text_canvas, 0, 108, CANVAS_WIDTH, &text, "ENRG");
    draw_bar(119, game.energy);
}

/* Rotate the portrait picture into the landscape display buffer. */
static void present(lv_obj_t *canvas, lv_color_t buffer[], bool from_text) {
    const lv_color_t on = LVGL_FOREGROUND;
    const lv_color_t off = LVGL_BACKGROUND;
    bool changed = false;

    for (int y = 0; y < CANVAS_HEIGHT; y++) {
        for (int x = 0; x < CANVAS_WIDTH; x++) {
            int i = y * CANVAS_WIDTH + x;
            lv_color_t color = from_text ? text_buffer[i] : (pixels[i] ? on : off);
            lv_color_t *target = &buffer[x * CANVAS_HEIGHT + CANVAS_HEIGHT - 1 - y];
            if (target->full != color.full) {
                *target = color;
                changed = true;
            }
        }
    }
    if (changed) { /* an unchanged frame costs no I2C traffic */
        lv_obj_invalidate(canvas);
    }
}

/* ---------- public API ---------- */

void lily58_oled_draw(lv_obj_t *canvas, lv_color_t buffer[], const struct lily58_oled_view *view,
                      bool central_side) {
    if (!ready || view == NULL) {
        return;
    }

    host_connected = view->host_connected;
    charging = view->charging;
    battery = view->battery;

    if (status_screen_selected()) {
        draw_status(view->lines);
        present(canvas, buffer, true);
    } else {
        lp_render(pixels, &scene, &fx, central_side ? 0 : 1, linked,
                  battery > 0 && battery < 20);
        present(canvas, buffer, false);
    }
}

static void queue_render(void) {
    if (ready && zmk_display_is_initialized()) {
        k_work_submit_to_queue(zmk_display_work_q(), &render_work);
    }
}

void lily58_oled_action(uint32_t param1, uint32_t param2) {
    if (param1 & LP_PACKET_SCENE) {
#if !LILY58_IS_CENTRAL
        k_spinlock_key_t key = k_spin_lock(&rx_lock);
        rx_first = param1;
        rx_second = param2;
        rx_at = k_uptime_get_32();
        rx_valid = true;
        k_spin_unlock(&rx_lock, key);
#else
        ARG_UNUSED(param2);
#endif
        return; /* drawn on the next tick */
    }
    if (param1 & LP_PACKET_STATS) {
#if !LILY58_IS_CENTRAL
        atomic_set(&rx_energy, param1 & 0x7Fu);
        atomic_set(&rx_mood, (param1 >> 8) & 0x7Fu);
#endif
        return;
    }
    if (param1 <= LILY58_OLED_MODE_CONFIG) {
        atomic_set(&current_mode, param1);
        if (param1 < LILY58_OLED_MODE_CONFIG) {
            atomic_set(&selected_pet, param1);
        }
        queue_render();
    }
}

/* ---------- plumbing ---------- */

static void render_work_handler(struct k_work *work) {
    ARG_UNUSED(work);
    lily58_oled_refresh_screen();
}

void lily58_oled_init(lv_obj_t *parent) {
    if (ready) {
        return;
    }

    text_canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(text_canvas, text_buffer, CANVAS_WIDTH, CANVAS_HEIGHT,
                         LV_IMG_CF_TRUE_COLOR);
    lv_obj_add_flag(text_canvas, LV_OBJ_FLAG_HIDDEN);

    k_work_init(&render_work, render_work_handler);

    lp_game_init(&game, k_cycle_get_32() | 1u, LILY58_SIDE, LILY58_IS_CENTRAL);
    scene = game.scene;

    tick_timer = lv_timer_create(tick_handler, LP_TICK_MS, NULL);
    ready = tick_timer != NULL;
}
