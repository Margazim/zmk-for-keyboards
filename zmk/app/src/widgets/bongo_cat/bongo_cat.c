#include <zephyr/kernel.h>
#include <zmk/widgets/bongo_cat.h>
#include <zmk/display/widgets/bongo_cat.h>
#include <zmk/display/widgets/widget.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/keymap.h>

#include <lvgl.h>

#define ANIM_SIZE 128

static lv_obj_t *bongo_cat_obj;
static lv_anim_t anim;

static const void *anim_imgs[ANIM_SIZE] = {
    // Hier die Bilddaten einfügen, z.B. von einem Array
    // Für Bongo Cat sind es viele Bilder für die Animation
    // Dies ist ein Platzhalter; der vollständige Code muss von https://github.com/urob/zmk-bongo-cat kopiert werden
};

static void anim_callback(void *var, int32_t v) {
    lv_img_set_src(bongo_cat_obj, anim_imgs[v]);
}

static void key_press_handler(const struct zmk_keycode_state_changed *event) {
    if (event->state) {
        lv_anim_start(&anim);
    }
}

ZMK_LISTENER(bongo_cat, key_press_handler);
ZMK_SUBSCRIPTION(bongo_cat, zmk_keycode_state_changed);

int zmk_widget_bongo_cat_init(struct zmk_widget_bongo_cat *widget, lv_obj_t *parent) {
    bongo_cat_obj = lv_img_create(parent);
    lv_obj_align(bongo_cat_obj, LV_ALIGN_CENTER, 0, 0);

    lv_anim_init(&anim);
    lv_anim_set_var(&anim, bongo_cat_obj);
    lv_anim_set_values(&anim, 0, ANIM_SIZE - 1);
    lv_anim_set_time(&anim, 500);
    lv_anim_set_exec_cb(&anim, anim_callback);
    lv_anim_set_repeat_count(&anim, 1);

    return 0;
}

lv_obj_t *zmk_widget_bongo_cat_obj(struct zmk_widget_bongo_cat *widget) {
    return bongo_cat_obj;
}