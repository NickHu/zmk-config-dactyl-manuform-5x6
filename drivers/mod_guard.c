// SPDX-License-Identifier: MIT
#define DT_DRV_COMPAT zmk_input_processor_mod_guard

#include <drivers/input_processor.h>
#include <zmk/hid.h>

static int guard(const struct device *dev, struct input_event *event, uint32_t layer,
                 uint32_t timeout, struct zmk_input_processor_state *state) {
    // The HID report also includes implicit modifiers. Skip only AML, never motion.
    if (zmk_hid_get_explicit_mods() || zmk_hid_get_keyboard_report()->body.modifiers) {
        return ZMK_INPUT_PROC_CONTINUE;
    }
    return zmk_input_processor_handle_event(dev->config, event, layer, timeout, state);
}

static const struct zmk_input_processor_driver_api api = {.handle_event = guard};

DEVICE_DT_INST_DEFINE(0, NULL, NULL, NULL, DEVICE_DT_GET(DT_INST_PHANDLE(0, processor)),
                      POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &api);
