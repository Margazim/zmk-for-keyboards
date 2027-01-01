/*
 * Copyright (c) 2026 Lily58 configuration contributors
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_behavior_oled_action

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/split/central.h>

#include "lily58_oled.h"

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

static int on_oled_action_pressed(struct zmk_behavior_binding *binding,
                                  struct zmk_behavior_binding_event event) {
    ARG_UNUSED(event);
    lily58_oled_action(binding->param1, binding->param2);

#if IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    if (binding->param1 <= LILY58_OLED_MODE_CONFIG) {
        struct zmk_behavior_binding remote = *binding;
        struct zmk_behavior_binding_event remote_event = event;
        remote_event.source = 0;
        zmk_split_central_invoke_behavior(0, &remote, remote_event, true);
    }
#endif

    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_oled_action_released(struct zmk_behavior_binding *binding,
                                   struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);
    ARG_UNUSED(event);
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api oled_action_driver_api = {
    .binding_pressed = on_oled_action_pressed,
    .binding_released = on_oled_action_released,
};

#define OLED_ACTION_INST(n)                                                                        \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, NULL, POST_KERNEL,                                \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &oled_action_driver_api);

DT_INST_FOREACH_STATUS_OKAY(OLED_ACTION_INST)

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
