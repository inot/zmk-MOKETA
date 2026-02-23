/*
 * Copyright (c) 2020 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#define DT_DRV_COMPAT zmk_behavior_turbo

#include <errno.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/keymap.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define TURBO_REPEAT_MS 333
#define TURBO_POSITIONS                                                                            \
    (DT_PROP(DT_NODELABEL(default_transform), rows) * DT_PROP(DT_NODELABEL(default_transform), columns))

struct turbo_state {
    struct k_timer timer;
    uint32_t keycode;
    bool active;
};

static struct turbo_state turbo_states[TURBO_POSITIONS];
static bool timers_initialized;

static void turbo_timer_handler(struct k_timer *timer) {
    struct turbo_state *state = k_timer_user_data_get(timer);

    if (!state || !state->active) {
        return;
    }

    int64_t timestamp = k_uptime_get();
    raise_zmk_keycode_state_changed_from_encoded(state->keycode, true, timestamp);
    raise_zmk_keycode_state_changed_from_encoded(state->keycode, false, timestamp);
}

static void init_timers(void) {
    for (size_t idx = 0; idx < TURBO_POSITIONS; idx++) {
        k_timer_init(&turbo_states[idx].timer, turbo_timer_handler, NULL);
        k_timer_user_data_set(&turbo_states[idx].timer, &turbo_states[idx]);
        turbo_states[idx].active = false;
        turbo_states[idx].keycode = 0;
    }
}

static int behavior_turbo_init(const struct device *dev) {
    ARG_UNUSED(dev);

    if (!timers_initialized) {
        init_timers();
        timers_initialized = true;
    }

    return 0;
}

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
    if (event.position >= TURBO_POSITIONS) {
        return -EINVAL;
    }

    struct turbo_state *state = &turbo_states[event.position];

    state->keycode = binding->param1;
    state->active = true;

    k_timer_stop(&state->timer);

    int64_t timestamp = k_uptime_get();
    raise_zmk_keycode_state_changed_from_encoded(state->keycode, true, timestamp);
    raise_zmk_keycode_state_changed_from_encoded(state->keycode, false, timestamp);

    k_timer_start(&state->timer, K_MSEC(TURBO_REPEAT_MS), K_MSEC(TURBO_REPEAT_MS));

    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    ARG_UNUSED(binding);

    if (event.position >= TURBO_POSITIONS) {
        return -EINVAL;
    }

    struct turbo_state *state = &turbo_states[event.position];

    state->active = false;
    k_timer_stop(&state->timer);

    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_turbo_driver_api = {
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
    .locality = BEHAVIOR_LOCALITY_EVENT_SOURCE,
};

BEHAVIOR_DT_INST_DEFINE(0, behavior_turbo_init, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_turbo_driver_api);
