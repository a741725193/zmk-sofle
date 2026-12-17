/*
 * SPDX-License-Identifier: MIT
 *
 * Runtime-adjustable key debounce for Eyelash keyboards.
 *
 * ZMK's stock debounce implementation takes its press/release thresholds from
 * a compile-time struct zmk_debounce_config. This file:
 *   - registers a DYA Studio custom setting "debounce"/"ms" (1..20 ms,
 *     default 6 ms) so the value can also be edited from Advanced Settings;
 *   - linker-wraps zmk_debounce_update() and substitutes the runtime value
 *     into a local copy of the config, avoiding any patch to ZMK itself;
 *   - mirrors changes made on the central half to the peripheral via a split
 *     relay event, since each half debounces its own key matrix locally.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>

#include <cormoran/zmk/custom_settings.h>
#include <zmk/debounce.h>
#include <zmk/event_manager.h>

#if IS_ENABLED(CONFIG_ZMK_CUSTOM_SETTINGS_STUDIO_RPC) && IS_ENABLED(CONFIG_ZMK_STUDIO_RPC)
#include <zmk/studio/custom.h>
#endif

#if IS_ENABLED(CONFIG_ZMK_SPLIT) && IS_ENABLED(CONFIG_ZMK_SPLIT_RELAY_EVENT) &&                       \
    IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#include <zmk/split/central.h>
#endif

#include "eyelash_debounce.h"

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if IS_ENABLED(CONFIG_EYELASH_DEBOUNCE_ADJUST)

#define EYELASH_DEBOUNCE_SUBSYSTEM "debounce"
#define EYELASH_DEBOUNCE_KEY "ms"

ZMK_CUSTOM_SETTING_DEFINE(
    eyelash_debounce_ms_setting, EYELASH_DEBOUNCE_SUBSYSTEM, EYELASH_DEBOUNCE_KEY,
    ZMK_CUSTOM_SETTING_VALUE_TYPE_INT32,
    ZMK_CUSTOM_SETTING_VALUE_INT32(EYELASH_DEBOUNCE_DEFAULT_MS),
    ZMK_CUSTOM_SETTING_CONFIDENTIALITY_RPC_PUBLIC, ZMK_CUSTOM_SETTING_PERMISSION_UNSECURE,
    ZMK_CUSTOM_SETTING_PERMISSION_UNSECURE,
    ZMK_CUSTOM_SETTING_RANGE_INT32(EYELASH_DEBOUNCE_MIN_MS, EYELASH_DEBOUNCE_MAX_MS));

/*
 * The custom settings RPC handler addresses every setting by the ZMK Studio
 * custom subsystem index whose identifier matches the setting's
 * custom_subsystem_id. Without a registered "debounce" subsystem the setting
 * is silently dropped from ListSettings and DYA Studio never shows it in
 * Advanced Settings. The debounce subsystem itself has no RPC requests, so
 * the handler only serves as a namespace registration.
 */
#if IS_ENABLED(CONFIG_ZMK_CUSTOM_SETTINGS_STUDIO_RPC) && IS_ENABLED(CONFIG_ZMK_STUDIO_RPC)
static bool eyelash_debounce_rpc_handler(const zmk_custom_CallRequest *request,
                                         pb_callback_t *encode_response) {
    ARG_UNUSED(request);
    ARG_UNUSED(encode_response);
    return false;
}

static struct zmk_rpc_custom_subsystem_meta eyelash_debounce_rpc_meta = {
    .ui_urls = NULL,
    .ui_urls_count = 0,
    .security = ZMK_STUDIO_RPC_HANDLER_UNSECURED,
};

ZMK_RPC_CUSTOM_SUBSYSTEM(debounce, &eyelash_debounce_rpc_meta, eyelash_debounce_rpc_handler);
#endif

static atomic_t eyelash_debounce_ms = ATOMIC_INIT(EYELASH_DEBOUNCE_DEFAULT_MS);

static int32_t eyelash_debounce_clamp(int32_t ms) {
    if (ms < EYELASH_DEBOUNCE_MIN_MS) {
        return EYELASH_DEBOUNCE_MIN_MS;
    }
    if (ms > EYELASH_DEBOUNCE_MAX_MS) {
        return EYELASH_DEBOUNCE_MAX_MS;
    }
    return ms;
}

#if IS_ENABLED(CONFIG_ZMK_SPLIT) && IS_ENABLED(CONFIG_ZMK_SPLIT_RELAY_EVENT)

/* Central -> peripheral: mirror the central half's effective value. */
struct eyelash_debounce_relay {
    int32_t ms;
    uint8_t source;
    uint8_t persist;
};

ZMK_EVENT_DECLARE(eyelash_debounce_relay);
ZMK_EVENT_IMPL(eyelash_debounce_relay);

ZMK_RELAY_EVENT_HANDLE(eyelash_debounce_relay, dbn, source);
ZMK_RELAY_EVENT_CENTRAL_TO_PERIPHERAL(eyelash_debounce_relay, dbn, source);

#endif /* CONFIG_ZMK_SPLIT && CONFIG_ZMK_SPLIT_RELAY_EVENT */

static void eyelash_debounce_sync_from_setting(void) {
    int32_t value;

    if (zmk_custom_setting_get_int32(&eyelash_debounce_ms_setting, &value) == 0) {
        atomic_set(&eyelash_debounce_ms, eyelash_debounce_clamp(value));
    }
}

static int eyelash_debounce_apply_local(int32_t ms, enum zmk_custom_setting_write_mode mode) {
    int err;

    ms = eyelash_debounce_clamp(ms);
    err = zmk_custom_setting_set_int32(&eyelash_debounce_ms_setting, ms, mode);
    if (err == 0) {
        atomic_set(&eyelash_debounce_ms, ms);
    }
    return err;
}

int32_t eyelash_debounce_get_ms(void) { return (int32_t)atomic_get(&eyelash_debounce_ms); }

int eyelash_debounce_adjust(int32_t delta) {
    int32_t current = eyelash_debounce_get_ms();
    int32_t next = eyelash_debounce_clamp(current + delta);

    if (next == current) {
        return 0;
    }

    return eyelash_debounce_apply_local(next, ZMK_CUSTOM_SETTING_WRITE_MODE_PERSIST);
}

#if IS_ENABLED(CONFIG_ZMK_SPLIT) && IS_ENABLED(CONFIG_ZMK_SPLIT_RELAY_EVENT) &&                       \
    !IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
static int eyelash_debounce_relay_apply(const zmk_event_t *eh) {
    struct eyelash_debounce_relay *ev = as_eyelash_debounce_relay(eh);

    if (ev == NULL) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    enum zmk_custom_setting_write_mode mode =
        ev->persist ? ZMK_CUSTOM_SETTING_WRITE_MODE_PERSIST : ZMK_CUSTOM_SETTING_WRITE_MODE_MEMORY;
    int err = eyelash_debounce_apply_local(ev->ms, mode);
    if (err < 0) {
        LOG_WRN("Failed to apply relayed debounce %d ms: %d", ev->ms, err);
    }

    return ZMK_EV_EVENT_HANDLED;
}

ZMK_LISTENER(eyelash_debounce_relay_apply, eyelash_debounce_relay_apply);
ZMK_SUBSCRIPTION(eyelash_debounce_relay_apply, eyelash_debounce_relay);
#endif /* split peripheral */

static int eyelash_debounce_on_event(const zmk_event_t *eh) {
    if (as_zmk_custom_settings_initialized(eh) != NULL) {
        eyelash_debounce_sync_from_setting();
        return ZMK_EV_EVENT_BUBBLE;
    }

    struct zmk_custom_setting_changed *changed = as_zmk_custom_setting_changed(eh);
    if (changed == NULL || changed->setting != &eyelash_debounce_ms_setting) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    eyelash_debounce_sync_from_setting();

#if IS_ENABLED(CONFIG_ZMK_SPLIT) && IS_ENABLED(CONFIG_ZMK_SPLIT_RELAY_EVENT) &&                       \
    IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
    {
        int32_t value;
        if (zmk_custom_setting_get_int32(&eyelash_debounce_ms_setting, &value) == 0) {
            struct eyelash_debounce_relay relay = {
                .ms = eyelash_debounce_clamp(value),
                .source = ZMK_RELAY_EVENT_SOURCE_SELF,
                /* Memory-mode edits stay unsaved on both halves; key presses,
                 * Save, Discard and Reset result in SAVED/DISCARDED/RESET. */
                .persist = changed->kind != ZMK_CUSTOM_SETTING_CHANGED_VALUE_UPDATED,
            };
            raise_eyelash_debounce_relay(relay);
        }
    }
#endif

    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(eyelash_debounce, eyelash_debounce_on_event);
ZMK_SUBSCRIPTION(eyelash_debounce, zmk_custom_settings_initialized);
ZMK_SUBSCRIPTION(eyelash_debounce, zmk_custom_setting_changed);

void __real_zmk_debounce_update(struct zmk_debounce_state *state, const bool active,
                                const int elapsed_ms, const struct zmk_debounce_config *config);

void __wrap_zmk_debounce_update(struct zmk_debounce_state *state, const bool active,
                                const int elapsed_ms, const struct zmk_debounce_config *config) {
    struct zmk_debounce_config runtime_config = *config;
    uint32_t ms = (uint32_t)eyelash_debounce_get_ms();

    runtime_config.debounce_press_ms = ms;
    runtime_config.debounce_release_ms = ms;

    __real_zmk_debounce_update(state, active, elapsed_ms, &runtime_config);
}

#endif /* CONFIG_EYELASH_DEBOUNCE_ADJUST */
