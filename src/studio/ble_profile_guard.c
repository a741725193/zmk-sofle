// SPDX-License-Identifier: MIT
// The DYA BLE management handler calls zmk_ble_prof_select synchronously
// from the Studio RPC thread. Switching the active host there would change
// the response transport before the reply reaches the requesting client.
#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/bluetooth/conn.h>
#include <zmk/ble.h>
#include <zmk/endpoints.h>

extern const k_tid_t studio_rpc_thread;
int __real_zmk_ble_prof_select(uint8_t index);
int __wrap_zmk_ble_prof_select(uint8_t index);

int __wrap_zmk_ble_prof_select(uint8_t index) {
    if (k_current_get() == studio_rpc_thread &&
        zmk_endpoint_get_selected().transport == ZMK_TRANSPORT_BLE &&
        index != zmk_ble_active_profile_index()) {
        return -EBUSY;
    }
    return __real_zmk_ble_prof_select(index);
}
