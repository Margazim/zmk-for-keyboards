/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * OLED pet for the Lily58 split keyboard.
 *
 * The two portrait 32x128 OLEDs form one 64x128 meadow, seen slightly from
 * above, that the selected animal roams freely.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Screen modes: 0-5 select the pet species, 6 shows the status screen.
 * Keep in sync with the adjust-layer bindings in lily58.keymap. */
enum lily58_oled_mode {
    LILY58_OLED_MODE_CAT = 0,
    LILY58_OLED_MODE_CAPYBARA,
    LILY58_OLED_MODE_FROG,
    LILY58_OLED_MODE_HAMSTER,
    LILY58_OLED_MODE_BANANA,
    LILY58_OLED_MODE_TAMAGOTCHI,
    LILY58_OLED_MODE_CONFIG,
};

/* Snapshot of the surrounding status, filled by the nice_oled screen widgets. */
struct lily58_oled_view {
    const char *const *lines; /* four short status lines (status screen only) */
    bool host_connected;     /* central: USB/BT host; peripheral: split link */
    bool charging;
    uint8_t battery;          /* percent, 0 = unknown */
};

void lily58_oled_init(lv_obj_t *parent);
void lily58_oled_draw(lv_obj_t *canvas, lv_color_t buffer[], const struct lily58_oled_view *view,
                      bool central_side);
void lily58_oled_refresh_screen(void);

/* Behavior parameters: a screen mode, or a packet from the central half
 * (see LP_PACKET_SCENE / LP_PACKET_STATS in lily58_pet.h). */
void lily58_oled_action(uint32_t param1, uint32_t param2);

#ifdef __cplusplus
}
#endif
