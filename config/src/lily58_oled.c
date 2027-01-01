/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * ZMK side of the Lily58 OLED pets. The pets themselves live in lily58_pet.c.
 *
 * The central half simulates and streams the scene to the peripheral as small
 * packets (one per pet, two for the world), which only draws it. Without a split
 * link each half runs its own copy.
 */

#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/settings/settings.h>
#include <zephyr/sys/atomic.h>
#include <zmk/activity.h>
#include <zmk/behavior.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/events/activity_state_changed.h>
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

#if LILY58_IS_CENTRAL
#include <zmk/hid.h>
#endif

#define KEEPALIVE_EVERY 10 /* ticks */
#define RX_TIMEOUT_MS 2500
#define ROSTER_SAVE_DELAY_MS 5000
#define MEMORY_CHECK_TICKS 600 /* once a minute, but ... */
#define MEMORY_SAVE_TICKS 6000 /* ... written to flash every ten minutes at most */

BUILD_ASSERT(CANVAS_WIDTH == LP_SCREEN_W && CANVAS_HEIGHT == LP_SCREEN_H,
             "the pets are drawn for a portrait 32x128 OLED");
BUILD_ASSERT(LP_CMD_COUNT <= 32, "commands are collected in one bit mask");

static struct lp_game game;
static struct lp_scene scene;
static struct lp_fx fx;
static uint8_t pixels[LP_FB_SIZE];

/* The status screen draws text, which needs a real LVGL canvas. */
static lv_color_t text_buffer[CANVAS_WIDTH * CANVAS_HEIGHT];
static lv_obj_t *text_canvas;
static lv_timer_t *tick_timer;
static bool ready;

static bool linked = LILY58_IS_CENTRAL;
static bool host_connected, usb_output, charging;
static uint8_t profile, battery;
static uint32_t ticks;

static atomic_t keys_left = ATOMIC_INIT(0);
static atomic_t keys_right = ATOMIC_INIT(0);
static atomic_t typed = ATOMIC_INIT(0);
static atomic_t enters = ATOMIC_INIT(0);
static atomic_t backspaces = ATOMIC_INIT(0);
static atomic_t commands = ATOMIC_INIT(0); /* one bit per lp_command */
static atomic_t steer = ATOMIC_INIT(0);    /* laser keys held down */
static atomic_t stroke = ATOMIC_INIT(0);   /* the stroking key, too */
static atomic_t dial_x = ATOMIC_INIT(0);   /* encoder steps */
static atomic_t dial_y = ATOMIC_INIT(0);
static atomic_t work_done = ATOMIC_INIT(0); /* one bit per lp_work */

#if !LILY58_IS_CENTRAL
static struct k_spinlock rx_lock;
static struct {
    uint32_t first, second, at;
    bool valid;
} rx[LP_PACKET_KINDS];
#endif

static const char *const pet_names[LP_SPECIES_COUNT] = {
    "CAT", "CAPY", "FROG", "HAM", "BAN", "TAMA", "DOG", "BUN", "PING", "AXO", "ARA", "FISH"};
/* a species without a name here would print garbage on the status screen */
BUILD_ASSERT(LP_SPECIES_COUNT == 12, "name every species");

/* ---------- input ---------- */

#if LILY58_IS_CENTRAL
/* Shortcuts and media keys the pets react to. Only the kind of key is looked
 * at, nothing that is typed gets stored. */
static int work_of(const struct zmk_keycode_state_changed *key) {
    /* left and right; ZMK's key names are macros, so no plain CTRL or GUI here */
    enum { ANY_CTRL = 0x11, ANY_SHIFT = 0x22, ANY_ALT = 0x44, ANY_GUI = 0x88 };

    if (key->usage_page == 0x0C) { /* HID consumer page */
        switch (key->keycode) {
        case 0xE9:
            return LP_WORK_LOUDER;
        case 0xEA:
            return LP_WORK_QUIETER;
        case 0xE2:
            return LP_WORK_MUTE;
        case 0xCD: /* play/pause, next and previous track */
        case 0xB5:
        case 0xB6:
            return LP_WORK_MUSIC;
        default:
            return -1;
        }
    }
    if (key->usage_page != 0x07) { /* HID keyboard page */
        return -1;
    }
    if (key->keycode == 0x39) {
        return LP_WORK_CAPS;
    }
    if (key->keycode == 0x46) { /* Print Screen */
        return LP_WORK_PHOTO;
    }
    uint8_t mods = zmk_hid_get_explicit_mods() | key->implicit_modifiers;
    if ((mods & ANY_GUI) && (mods & ANY_SHIFT) && key->keycode == 0x16) { /* Windows snipping tool */
        return LP_WORK_PHOTO;
    }
    if (!(mods & ANY_CTRL) || (mods & (ANY_ALT | ANY_GUI))) {
        return -1;
    }
    switch (key->keycode) {
    case 0x16:
        return LP_WORK_SAVE;
    case 0x1D:
        return LP_WORK_UNDO;
    case 0x06:
        return LP_WORK_COPY;
    case 0x1B:
        return LP_WORK_CUT;
    case 0x19:
        return LP_WORK_PASTE;
    default:
        return -1;
    }
}
#endif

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
    /* only keys that send something count as typing: layer and pet keys do not,
     * nor does a modifier by itself */
    const struct zmk_keycode_state_changed *key = as_zmk_keycode_state_changed(eh);
    if (key != NULL && key->state) {
        int work = work_of(key);
        if (work >= 0) {
            atomic_or(&work_done, BIT(work));
        }
    }
    if (key != NULL && key->state && key->usage_page == 0x07 && key->keycode < 0xE0) {
        atomic_inc(&typed);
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

static int8_t take_steps(atomic_t *dial) {
    atomic_val_t n = atomic_set(dial, 0);
    return (int8_t)CLAMP(n, -6, 6);
}

/* ---------- remembering the pets ---------- */

#if LILY58_IS_CENTRAL && IS_ENABLED(CONFIG_SETTINGS)
static uint8_t kept[LP_MAX_PETS]; /* what is (about to be) in flash */
static int kept_count;
static atomic_t loaded = ATOMIC_INIT(0);
static struct k_work_delayable save_work;

/* friendships, the garden and everything earned */
static uint8_t memory[LP_MEMORY_SIZE];
static atomic_t memory_loaded = ATOMIC_INIT(0);
static struct k_work_delayable memory_work;
static uint32_t memory_saved_at;
static bool memory_changed;

static int roster_load(const char *name, size_t len, settings_read_cb read_cb, void *cb_arg) {
    if (strcmp(name, "memory") == 0) {
        if (len != sizeof(memory)) {
            return -EINVAL;
        }
        if (read_cb(cb_arg, memory, len) == (ssize_t)len) {
            atomic_set(&memory_loaded, 1);
        }
        return 0;
    }
    if (strcmp(name, "pets") != 0 || len == 0 || len > sizeof(kept)) {
        return -ENOENT;
    }
    ssize_t n = read_cb(cb_arg, kept, len);
    if (n > 0) {
        kept_count = (int)n;
        atomic_set(&loaded, 1);
    }
    return 0;
}

SETTINGS_STATIC_HANDLER_DEFINE(lily58_pet, "lily58pet", NULL, roster_load, NULL, NULL);

static void roster_save(struct k_work *work) {
    ARG_UNUSED(work);
    (void)settings_save_one("lily58pet/pets", kept, kept_count);
}

static void memory_save(struct k_work *work) {
    ARG_UNUSED(work);
    (void)settings_save_one("lily58pet/memory", memory, sizeof(memory));
}

static void memory_sync(void) {
    if (atomic_set(&memory_loaded, 0)) {
        lp_game_recall(&game, memory, sizeof(memory));
        return;
    }
    bool hold_changed = game.hold != (memory[1] != 0);
    if (ticks % MEMORY_CHECK_TICKS != 0 && !hold_changed) {
        return;
    }
    uint8_t now[LP_MEMORY_SIZE];
    lp_game_remember(&game, now);
    if (memcmp(now, memory, sizeof(now)) != 0) {
        memcpy(memory, now, sizeof(now));
        memory_changed = true;
    }
    if (memory_changed && (hold_changed || ticks - memory_saved_at >= MEMORY_SAVE_TICKS)) {
        memory_changed = false;
        memory_saved_at = ticks;
        k_work_reschedule(&memory_work, K_MSEC(ROSTER_SAVE_DELAY_MS));
    }
}

/* The display stops when the keyboard goes idle, and deep sleep forgets
 * everything: write down the last snapshot in time. */
static int memory_activity_listener(const zmk_event_t *eh) {
    const struct zmk_activity_state_changed *activity = as_zmk_activity_state_changed(eh);
    if (ready && activity != NULL && activity->state != ZMK_ACTIVITY_ACTIVE) {
        k_work_reschedule(&memory_work, K_NO_WAIT);
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(lily58_oled_memory, memory_activity_listener);
ZMK_SUBSCRIPTION(lily58_oled_memory, zmk_activity_state_changed);

static void roster_init(void) {
    k_work_init_delayable(&save_work, roster_save);
    k_work_init_delayable(&memory_work, memory_save);
    if (!atomic_get(&loaded)) {
        kept_count = lp_game_roster(&game, kept);
    }
}

static void roster_sync(void) {
    if (atomic_set(&loaded, 0)) { /* the choice from last time */
        lp_game_restore(&game, kept, kept_count);
        return;
    }
    uint8_t now[LP_MAX_PETS];
    int count = lp_game_roster(&game, now);
    if (count != kept_count || memcmp(now, kept, count) != 0) {
        memcpy(kept, now, count);
        kept_count = count;
        k_work_reschedule(&save_work, K_MSEC(ROSTER_SAVE_DELAY_MS));
    }
}
#else
static void roster_init(void) {}
static void roster_sync(void) {}
#if LILY58_IS_CENTRAL
static void memory_sync(void) {}
#endif
#endif

/* ---------- simulation ---------- */

static void step_game(void) {
    uint8_t left = take(&keys_left), right = take(&keys_right);
    struct lp_input input = {
        .keys_left = left,
        .keys_right = right,
        .typed = LILY58_IS_CENTRAL ? take(&typed) : right,
        .enters = take(&enters),
        .backspaces = take(&backspaces),
        .steer = (uint8_t)atomic_get(&steer),
        .dial_x = take_steps(&dial_x),
        .dial_y = take_steps(&dial_y),
        .stroke = atomic_get(&stroke) != 0,
        .work = (uint16_t)atomic_set(&work_done, 0),
        .linked = LILY58_IS_CENTRAL && linked,
        .host_connected = LILY58_IS_CENTRAL ? host_connected : true,
        .usb_output = usb_output,
        .charging = charging,
        .profile = profile,
        .battery = battery,
    };

    uint32_t todo = (uint32_t)atomic_set(&commands, 0);
    for (uint8_t command = 0; command < LP_CMD_COUNT; command++) {
        if (todo & BIT(command)) {
            lp_game_command(&game, command);
        }
    }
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

/* Send what changed, and everything now and then in case a packet got lost. */
static void send_scene(void) {
    static struct {
        uint32_t first, second, at;
    } sent[LP_PACKET_KINDS];

    if (!linked || !IS_ENABLED(CONFIG_ZMK_SPLIT)) {
        return;
    }
    /* pets first, then the world that says which of them are there */
    for (int kind = 0; kind < LP_PACKET_KINDS; kind++) {
        if (kind < LP_MAX_PETS && !(game.scene.world.present & BIT(kind))) {
            continue;
        }
        uint32_t first, second;
        lp_scene_pack(&game.scene, kind, &first, &second);
        if (first != sent[kind].first || second != sent[kind].second ||
            ticks - sent[kind].at >= KEEPALIVE_EVERY) {
            send_packet(first, second);
            sent[kind].first = first;
            sent[kind].second = second;
            sent[kind].at = ticks;
        }
    }
}

static void tick(void) {
    linked = peripheral_present();
    roster_sync();
    memory_sync();
    step_game();
    send_scene();
}
#else
/* the right half carries on by itself with the same animals in the same place */
static void go_solo(void) {
    lp_game_adopt(&game, &scene);
    lp_game_event(&game, LP_EV_SPLIT_LOST);
}

static void tick(void) {
    uint32_t first[LP_PACKET_KINDS], second[LP_PACKET_KINDS];
    bool valid[LP_PACKET_KINDS];
    k_spinlock_key_t key = k_spin_lock(&rx_lock);
    uint32_t now = k_uptime_get_32();
    for (int kind = 0; kind < LP_PACKET_KINDS; kind++) {
        first[kind] = rx[kind].first;
        second[kind] = rx[kind].second;
        valid[kind] = rx[kind].valid && now - rx[kind].at < RX_TIMEOUT_MS;
    }
    k_spin_unlock(&rx_lock, key);

    if (valid[LP_PACKET_WORLD]) {
        for (int kind = 0; kind < LP_PACKET_KINDS; kind++) {
            if (valid[kind]) {
                lp_scene_unpack(&scene, first[kind], second[kind]);
            }
        }
        linked = true;
        /* drop local key presses, the central already reacts to them */
        (void)take(&keys_left);
        (void)take(&keys_right);
    } else {
        if (linked) {
            linked = false;
            go_solo();
        }
        step_game();
    }
}
#endif

static bool all_asleep(void) {
    for (int i = 0; i < LP_MAX_PETS; i++) {
        if ((scene.world.present & BIT(i)) && scene.pet[i].action != LP_SLEEP) {
            return false;
        }
    }
    return true;
}

static void tick_handler(lv_timer_t *timer) {
    ARG_UNUSED(timer);
    ticks++;
    tick();
    lp_fx_step(&fx, &scene);

    /* sleeping and reading the status page need far fewer frames */
    bool calm = scene.world.status || all_asleep();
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
    char level[] = "LV00"; /* how far the garden has grown */
    level[2] = (char)('0' + scene.back.garden / 10);
    level[3] = (char)('0' + scene.back.garden % 10);
    lv_canvas_draw_text(text_canvas, 0, 1, CANVAS_WIDTH, &text, level);
    if (scene.world.hold) { /* this group stays */
        lv_canvas_draw_rect(text_canvas, 27, 3, 4, 4, &line);
    }
    lv_canvas_draw_rect(text_canvas, 1, 12, 30, 1, &line);
    for (int i = 0; i < 4; i++) {
        lv_canvas_draw_text(text_canvas, 0, 16 + i * 11, CANVAS_WIDTH, &text, lines[i]);
    }
    lv_canvas_draw_rect(text_canvas, 1, 61, 30, 1, &line);
    for (int i = 0, row = 0; i < LP_MAX_PETS; i++) {
        if (scene.world.present & BIT(i)) {
            lv_canvas_draw_text(text_canvas, 0, 64 + 9 * row++, CANVAS_WIDTH, &text,
                                pet_names[MIN(scene.pet[i].species, LP_SPECIES_COUNT - 1)]);
        }
    }
    lv_canvas_draw_text(text_canvas, 0, 91, CANVAS_WIDTH, &text, "MOOD");
    draw_bar(101, scene.back.mood);
    lv_canvas_draw_text(text_canvas, 0, 109, CANVAS_WIDTH, &text, "ENRG");
    draw_bar(119, scene.back.energy);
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
    usb_output = view->usb_output;
    profile = view->profile;
    charging = view->charging;
    battery = view->battery;

    if (scene.world.status) {
        draw_status(view->lines);
        present(canvas, buffer, true);
    } else {
        lp_render(pixels, &scene, &fx, central_side ? 0 : 1, linked);
        present(canvas, buffer, false);
    }
}

void lily58_oled_action(uint32_t param1, uint32_t param2) {
    if (param1 & LP_PACKET_MARK) {
#if !LILY58_IS_CENTRAL
        int kind = lp_packet_kind(param1, param2);
        k_spinlock_key_t key = k_spin_lock(&rx_lock);
        rx[kind].first = param1;
        rx[kind].second = param2;
        rx[kind].at = k_uptime_get_32();
        rx[kind].valid = true;
        k_spin_unlock(&rx_lock, key);
#else
        ARG_UNUSED(param2);
#endif
        return; /* drawn on the next tick */
    }
    if (param1 >= LP_CMD_DIAL_LEFT && param1 <= LP_CMD_DIAL_DOWN) { /* every step counts */
        atomic_add(param1 <= LP_CMD_DIAL_RIGHT ? &dial_x : &dial_y,
                   param1 == LP_CMD_DIAL_LEFT || param1 == LP_CMD_DIAL_UP ? -1 : 1);
    } else if (param1 < LP_CMD_COUNT) { /* carried out on the next tick */
        atomic_or(&commands, BIT(param1));
        if (param1 >= LP_CMD_UP && param1 <= LP_CMD_RIGHT) {
            atomic_or(&steer, BIT(param1 - LP_CMD_UP));
        } else if (param1 == LP_CMD_STROKE) {
            atomic_set(&stroke, 1);
        }
    }
}

void lily58_oled_release(uint32_t param1) {
    if (param1 >= LP_CMD_UP && param1 <= LP_CMD_RIGHT) {
        atomic_and(&steer, ~BIT(param1 - LP_CMD_UP));
    } else if (param1 == LP_CMD_STROKE) {
        atomic_set(&stroke, 0);
    }
}

/* ---------- plumbing ---------- */

void lily58_oled_init(lv_obj_t *parent) {
    if (ready) {
        return;
    }

    text_canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(text_canvas, text_buffer, CANVAS_WIDTH, CANVAS_HEIGHT,
                         LV_IMG_CF_TRUE_COLOR);
    lv_obj_add_flag(text_canvas, LV_OBJ_FLAG_HIDDEN);

    lp_game_init(&game, k_cycle_get_32() | 1u, LILY58_SIDE, LILY58_IS_CENTRAL);
    roster_init();
    scene = game.scene;

    tick_timer = lv_timer_create(tick_handler, LP_TICK_MS, NULL);
    ready = tick_timer != NULL;
}
