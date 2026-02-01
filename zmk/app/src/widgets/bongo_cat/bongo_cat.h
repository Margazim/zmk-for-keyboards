#pragma once

#include <lvgl.h>
#include <zmk/display/widgets/widget.h>

struct zmk_widget_bongo_cat {
    struct zmk_widget base;
};

int zmk_widget_bongo_cat_init(struct zmk_widget_bongo_cat *widget, lv_obj_t *parent);
lv_obj_t *zmk_widget_bongo_cat_obj(struct zmk_widget_bongo_cat *widget);