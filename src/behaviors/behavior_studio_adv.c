// SPDX-License-Identifier: MIT
// Advertise briefly to Web Bluetooth while the paired host is already connected.
// Advertising and Studio locking are independent. Never change the output or bonds.
#define DT_DRV_COMPAT eyelash_behavior_studio_adv

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/logging/log.h>
#include <drivers/behavior.h>
#include <zmk/behavior.h>
#include <zmk/ble.h>
#include <zmk/endpoints.h>
#include <zmk/event_manager.h>
#include <zmk/events/endpoint_changed.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define STUDIO_ADV_MS 60000

// Both work items run on the system queue. An already queued timeout must
// not close a window that the user just renewed.
static int64_t expires_at;

static void set_discovery(bool enable) {
    // Let the DYA fork handle normal pairing/reconnect advertising itself.
    int err = zmk_ble_set_directed_advertising(enable);
    if (err) {
        LOG_WRN("Studio BLE discovery (%d): %d", enable, err);
    }
}

static void expire_window(struct k_work *work) {
    if (expires_at && k_uptime_get() >= expires_at) {
        expires_at = 0;
        set_discovery(false);
    }
}

static K_WORK_DELAYABLE_DEFINE(expiry, expire_window);

static void refresh_window(struct k_work *work) {
    if (zmk_endpoint_get_selected().transport != ZMK_TRANSPORT_BLE ||
        !zmk_ble_active_profile_is_connected()) {
        if (expires_at) {
            expires_at = 0;
            k_work_cancel_delayable(&expiry);
            set_discovery(false);
        }
        return;
    }

    expires_at = k_uptime_get() + STUDIO_ADV_MS;
    k_work_reschedule(&expiry, K_MSEC(STUDIO_ADV_MS));
    set_discovery(true);
}

static K_WORK_DEFINE(refresh, refresh_window);

static int on_endpoint_changed(const zmk_event_t *eh) {
    k_work_submit(&refresh);
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(eyelash_studio_adv, on_endpoint_changed);
ZMK_SUBSCRIPTION(eyelash_studio_adv, zmk_endpoint_changed);

static int pressed(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    k_work_submit(&refresh);
    return ZMK_BEHAVIOR_OPAQUE;
}

static int released(struct zmk_behavior_binding *binding, struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api studio_adv_api = {
    .binding_pressed = pressed,
    .binding_released = released,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,
                        &studio_adv_api);
