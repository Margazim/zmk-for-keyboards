/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <lvgl.h>

enum lily58_oled_action {
    LILY58_OLED_MODE_CAT = 0,
    LILY58_OLED_MODE_CAPYBARA,
    LILY58_OLED_MODE_FROG,
    LILY58_OLED_MODE_HAMSTER,
    LILY58_OLED_MODE_BANANA,
    LILY58_OLED_MODE_TAMAGOTCHI,
    LILY58_OLED_MODE_CONFIG,
    LILY58_OLED_PULSE,
};

#define LILY58_OLED_SYNC_PHASE_BASE 0x100

void lily58_oled_init(lv_obj_t *parent);
void lily58_oled_draw(lv_obj_t *canvas, lv_color_t buffer[], const char *const status[4],
                      bool connected, uint8_t battery);
void lily58_oled_refresh_screen(void);
void lily58_oled_action(uint32_t action);
uint8_t lily58_oled_note_key(void);
