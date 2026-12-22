// SPDX-License-Identifier: MIT
#include <zephyr/kernel.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zmk/ble.h>
#include <zmk/event_manager.h>
#include <zmk/events/ble_active_profile_changed.h>

// Cormoran Studio GATT service: service, declaration, RPC value, CCC.
extern const struct bt_gatt_attr attr_rpc_interface[];
static const uint16_t intervals[] = {6, 9, 12}; // 1.25 ms units
static atomic_t generation;
static void negotiate(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(request, negotiate);

static bool host_info(struct bt_conn *conn, struct bt_conn_info *info) {
    return conn && !bt_conn_get_info(conn, info) && info->type == BT_CONN_TYPE_LE &&
           info->role == BT_CONN_ROLE_PERIPHERAL && info->state == BT_CONN_STATE_CONNECTED;
}

static void restart(k_timeout_t delay) {
    atomic_inc(&generation);
    k_work_reschedule(&request, delay);
}

static int profile_change(const zmk_event_t *eh) {
    restart(K_MSEC(CONFIG_BT_CONN_PARAM_UPDATE_TIMEOUT + 200));
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(keyboard_host, profile_change);
ZMK_SUBSCRIPTION(keyboard_host, zmk_ble_active_profile_changed);

int __real_bt_conn_le_param_update(struct bt_conn *conn, const struct bt_le_conn_param *param);
int __wrap_bt_conn_le_param_update(struct bt_conn *conn, const struct bt_le_conn_param *param);

// Replace Studio's broad interval request. Leave split and unrelated requests alone.
int __wrap_bt_conn_le_param_update(struct bt_conn *conn, const struct bt_le_conn_param *param) {
    struct bt_conn_info info;
    if (param->interval_min == CONFIG_BT_PERIPHERAL_PREF_MIN_INT &&
        param->interval_max == CONFIG_BT_PERIPHERAL_PREF_MAX_INT &&
        (param->latency == CONFIG_ZMK_STUDIO_TRANSPORT_BLE_PREF_LATENCY ||
         param->latency == CONFIG_BT_PERIPHERAL_PREF_LATENCY) &&
        param->timeout == CONFIG_BT_PERIPHERAL_PREF_TIMEOUT && host_info(conn, &info)) {
        restart(K_MSEC(100));
        return 0;
    }
    return __real_bt_conn_le_param_update(conn, param);
}

static void negotiate(struct k_work *work) {
    static atomic_val_t seen;
    static size_t step;
    atomic_val_t session = atomic_get(&generation);
    struct bt_conn *conn = zmk_ble_active_profile_conn();
    struct bt_conn_info info;
    if (!host_info(conn, &info)) {
        if (conn) {
            bt_conn_unref(conn);
        }
        return;
    }
    if (seen != session) {
        step = 0;
        seen = session;
    }
    bool studio = bt_gatt_is_subscribed(conn, &attr_rpc_interface[2], BT_GATT_CCC_INDICATE);
    uint16_t latency = studio ? CONFIG_ZMK_STUDIO_TRANSPORT_BLE_PREF_LATENCY
                              : CONFIG_BT_PERIPHERAL_PREF_LATENCY;
    uint16_t current = info.le.interval;
    if (step >= ARRAY_SIZE(intervals)) {
        goto done;
    }
    uint16_t target = intervals[step++];
    // Never deliberately slow down a faster link. If only P differs,
    // request the current interval once, respecting the supervision limit.
    if (current <= target) {
        if (info.le.latency == latency) {
            goto done;
        }
        target = current;
        step = ARRAY_SIZE(intervals);
    }
    const struct bt_le_conn_param params = {
        .interval_min = target, .interval_max = target, .latency = latency,
        .timeout = CONFIG_BT_PERIPHERAL_PREF_TIMEOUT,
    };
    if (session == atomic_get(&generation)) {
        __real_bt_conn_le_param_update(conn, &params);
        if (step < ARRAY_SIZE(intervals)) {
            k_work_schedule(&request, K_MSEC(CONFIG_BT_CONN_PARAM_UPDATE_TIMEOUT + 500));
        }
    }
done:
    bt_conn_unref(conn);
}

#if IS_ENABLED(CONFIG_ZMK_DISPLAY) && IS_ENABLED(CONFIG_SHIELD_NICE_VIEW)
#include <stdio.h>
#include <lvgl.h>
#include <zmk/display.h>
#include <zmk/events/layer_state_changed.h>
#include "widgets/util.h"

#define LINK_HOLD_MS 3000U
static atomic_t layer_held;
static atomic_t pressed_at;
static void render_link(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(link_screen, render_link);

static void draw_link(lv_obj_t *canvas) {
    char interval[16] = "--";
    char latency[12] = "P --";
    struct bt_conn *conn = zmk_ble_active_profile_conn();
    struct bt_conn_info info;
    if (host_info(conn, &info)) {
        unsigned int units = info.le.interval * 125U;
        snprintf(interval, sizeof(interval), "%u.%02u", units / 100U, units % 100U);
        snprintf(latency, sizeof(latency), "P %u", (unsigned int)info.le.latency);
    }
    if (conn) {
        bt_conn_unref(conn);
    }

    // Match the orientation and theme of the nice!view profile panel.
    lv_draw_label_dsc_t dsc;
    lv_canvas_fill_bg(canvas, LVGL_BACKGROUND, LV_OPA_COVER);
    init_label_dsc(&dsc, LVGL_FOREGROUND, &lv_font_montserrat_14, LV_TEXT_ALIGN_CENTER);
    canvas_draw_text(canvas, 0, 3, CANVAS_SIZE, &dsc, "BT ms");
    canvas_draw_text(canvas, 0, 46, CANVAS_SIZE, &dsc, latency);
    init_label_dsc(&dsc, LVGL_FOREGROUND, &lv_font_montserrat_16, LV_TEXT_ALIGN_CENTER);
    canvas_draw_text(canvas, 0, 23, CANVAS_SIZE, &dsc, interval);
    rotate_canvas(canvas);
    lv_obj_invalidate(canvas);
}

static void render_link(struct k_work *work) {
    static lv_obj_t *canvas;
    static uint8_t pixels[CANVAS_BUF_SIZE] __aligned(4);
    // Recheck elapsed time even for a refresh queued during a previous hold.
    bool held = atomic_get(&layer_held);
    uint32_t elapsed = k_uptime_get_32() - (uint32_t)atomic_get(&pressed_at);
    if (!held || elapsed < LINK_HOLD_MS) {
        if (canvas) {
            lv_obj_add_flag(canvas, LV_OBJ_FLAG_HIDDEN);
        }
        if (held) {
            k_work_schedule_for_queue(zmk_display_work_q(), &link_screen,
                                      K_MSEC(LINK_HOLD_MS - elapsed));
        }
        return;
    }
    if (zmk_display_is_initialized()) {
        if (!canvas) {
            canvas = lv_canvas_create(lv_layer_top());
            lv_canvas_set_buffer(canvas, pixels, CANVAS_SIZE, CANVAS_SIZE, CANVAS_COLOR_FORMAT);
            lv_obj_align(canvas, LV_ALIGN_TOP_LEFT, 24, 0);
        }
        draw_link(canvas);
        lv_obj_clear_flag(canvas, LV_OBJ_FLAG_HIDDEN);
    }
    k_work_schedule_for_queue(zmk_display_work_q(), &link_screen, K_SECONDS(1));
}

static int layer_change(const zmk_event_t *eh) {
    const struct zmk_layer_state_changed *event = as_zmk_layer_state_changed(eh);
    if (event && event->layer == 1) {
        if (event->state) {
            atomic_set(&pressed_at, k_uptime_get_32());
        }
        atomic_set(&layer_held, event->state);
        k_work_reschedule_for_queue(zmk_display_work_q(), &link_screen, K_NO_WAIT);
    }
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(keyboard_link_screen, layer_change);
ZMK_SUBSCRIPTION(keyboard_link_screen, zmk_layer_state_changed);
#endif
