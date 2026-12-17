/*
 * SPDX-License-Identifier: MIT
 *
 * Zero-parameter behaviors that adjust the runtime debounce value by the
 * number of milliseconds configured in their devicetree "delta" property.
 */

#define DT_DRV_COMPAT eyelash_behavior_debounce_adjust

#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/logging/log.h>

#include <drivers/behavior.h>
#include <zmk/behavior.h>

#include "eyelash_debounce.h"

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

struct eyelash_debounce_adjust_config {
    int32_t delta;
};

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    if (dev == NULL || dev->config == NULL) {
        return -ENODEV;
    }

    const struct eyelash_debounce_adjust_config *config = dev->config;
    int err = eyelash_debounce_adjust(config->delta);
    if (err < 0) {
        LOG_WRN("Failed to adjust debounce by %d ms: %d", config->delta, err);
    }

    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_debounce_adjust_driver_api = {
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

#define DEBOUNCE_ADJUST_INST(n)                                                                    \
    static const struct eyelash_debounce_adjust_config debounce_adjust_config_##n = {              \
        .delta = (int32_t)DT_INST_PROP(n, delta),                                                  \
    };                                                                                             \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, &debounce_adjust_config_##n, POST_KERNEL,         \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,                                   \
                            &behavior_debounce_adjust_driver_api);

DT_INST_FOREACH_STATUS_OKAY(DEBOUNCE_ADJUST_INST)

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
