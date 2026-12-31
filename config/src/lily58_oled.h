/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdint.h>
#include <lvgl.h>

enum lily58_oled_action {
    LILY58_OLED_MODE_CAT = 0,
    LILY58_OLED_MODE_CAPYBARA,
    LILY58_OLED_MODE_FROG,
    LILY58_OLED_MODE_HAMSTER,
    LILY58_OLED_MODE_BANANA,
    LILY58_OLED_MODE_TAMAGOTCHI,
    LILY58_OLED_FEED = 6,
    LILY58_OLED_PLAY,
    LILY58_OLED_PULSE,
};

void lily58_oled_init(void);
void lily58_oled_draw(lv_obj_t *canvas, const char *line0, const char *line1, const char *line2);
void lily58_oled_refresh_screen(void);
void lily58_oled_action(uint32_t action);
void lily58_oled_note_key(void);
