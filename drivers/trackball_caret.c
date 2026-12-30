// SPDX-License-Identifier: MIT
#define DT_DRV_COMPAT dactyl_trackball_caret

#include <stdlib.h>
#include <drivers/input_processor.h>
#include <dt-bindings/zmk/keys.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/events/layer_state_changed.h>

#define STEP DT_INST_PROP(0, step_threshold)
BUILD_ASSERT(STEP > 0 && STEP <= INT16_MAX);

// Queue whole taps on the keyboard workqueue, never separate press/release items.
K_MSGQ_DEFINE(arrows, sizeof(uint32_t), 8, 4);

static void send_arrows(struct k_work *work) {
    uint32_t key;
    while (k_msgq_get(&arrows, &key, K_NO_WAIT) == 0) {
        raise_zmk_keycode_state_changed_from_encoded(key, true, k_uptime_get());
        raise_zmk_keycode_state_changed_from_encoded(key, false, k_uptime_get());
    }
}

static K_WORK_DEFINE(send_work, send_arrows);
static atomic_t reset_motion;

static int layer_changed(const zmk_event_t *eh) {
    const uint8_t layer = DT_PROP_BY_IDX(DT_PATH(trackball_listener, caret), layers, 0);
    if (as_zmk_layer_state_changed(eh)->layer == layer) {
        atomic_set(&reset_motion, 1);
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(caret_reset, layer_changed);
ZMK_SUBSCRIPTION(caret_reset, zmk_layer_state_changed);

static int caret(const struct device *dev, struct input_event *event, uint32_t param1,
                 uint32_t param2, struct zmk_input_processor_state *state) {
    static int32_t x, y;
    static uint32_t last;
    if (event->type != INPUT_EV_REL ||
        (event->code != INPUT_REL_X && event->code != INPUT_REL_Y)) {
        return ZMK_INPUT_PROC_CONTINUE;
    }

    uint32_t now = k_uptime_get_32();
    if (atomic_clear(&reset_motion) || now - last > 250) {
        x = y = 0;
    }
    last = now;

    // The right half sends X then synced Y. Compare both before choosing an axis.
    int32_t *axis = event->code == INPUT_REL_X ? &x : &y;
    int32_t delta = CLAMP(event->value, INT16_MIN, INT16_MAX);
    *axis = CLAMP(*axis + delta, -65536, 65536);
    // ZMK 603bc3c swallows STOP from child overrides, so also neutralize motion.
    event->value = 0;
    if (event->sync) {
        event->sync = false;
        bool horizontal = abs(x) >= abs(y);
        int32_t *dominant = horizontal ? &x : &y;
        int steps = MIN(abs(*dominant) / STEP, 4);
        if (steps) {
            uint32_t key = horizontal ? (x > 0 ? RIGHT : LEFT) : (y > 0 ? DOWN : UP);
            *(horizontal ? &y : &x) = 0;
            *dominant %= STEP;
            while (steps-- && k_msgq_put(&arrows, &key, K_NO_WAIT) == 0) {
                k_work_submit(&send_work);
            }
        }
    }
    return ZMK_INPUT_PROC_STOP;
}

static const struct zmk_input_processor_driver_api api = {.handle_event = caret};

DEVICE_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                      CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);
