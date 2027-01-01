/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 *
 * OLED pet for the Lily58 split keyboard.
 *
 * The two portrait 32x128 OLEDs form one 64x128 meadow, seen slightly from
 * above, that up to three animals roam and play in.
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Snapshot of the surrounding status, filled by the nice_oled screen widgets. */
struct lily58_oled_view {
    const char *const *lines; /* four short status lines (status screen only) */
    bool host_connected;     /* central: USB/BT host; peripheral: split link */
    bool usb_output;         /* central: typing over USB */
    uint8_t profile;         /* central: Bluetooth profile */
    bool charging;
    uint8_t battery;          /* percent, 0 = unknown */
};

void lily58_oled_init(lv_obj_t *parent);
void lily58_oled_draw(lv_obj_t *canvas, lv_color_t buffer[], const struct lily58_oled_view *view,
                      bool central_side);
void lily58_oled_refresh_screen(void);

/* &oled_action: a command (enum lp_command in lily58_pet.h), or a scene packet
 * from the central half (LP_PACKET_MARK). Release matters for the laser keys. */
void lily58_oled_action(uint32_t param1, uint32_t param2);
void lily58_oled_release(uint32_t param1);

#ifdef __cplusplus
}
#endif
