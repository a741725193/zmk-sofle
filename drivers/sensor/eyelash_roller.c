/*
 * SPDX-License-Identifier: MIT
 *
 * Roller encoder on the Eyelash Sofle.
 *
 * The roller rests with both outputs low (state 0) or both high (state 3),
 * alternating on each detent. Going one way it passes through state 1 for
 * tens of milliseconds; going the other way it passes through state 2 so
 * briefly (under 0.1 ms) that the outputs appear to switch together:
 *
 *   forward:  0 -> 1 -> 3   then   3 -(2)-> 0
 *   reverse:  3 -> 1 -> 0   then   0 -(2)-> 3
 *
 * The stock EC11 driver discards the 0 <-> 3 jump as an invalid transition
 * and so loses every other detent. Here it is decoded as two steps through
 * the unseen state 2, and one detent is reported whenever the roller settles
 * in the other rest state.
 */

#define DT_DRV_COMPAT eyelash_roller

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(eyelash_roller, CONFIG_SENSOR_LOG_LEVEL);

#define FULL_ROTATION 360
#define STEPS_PER_DETENT 2

/*
 * The outputs bounce when they switch, sometimes all the way back to the
 * previous rest state, so a detent only counts once the roller has stayed in
 * the new rest state this long. The same delayed check also picks up an edge
 * missed while the GPIO interrupt was being serviced.
 */
#define SETTLE_DELAY K_MSEC(2)

/*
 * A delayed interrupt (the radio has priority) can make a slow transition
 * look like a jump. The roller cannot reverse between two detents this close
 * together, so keep the previous direction.
 */
#define MOMENTUM_MS 30

struct roller_config {
    const struct gpio_dt_spec a;
    const struct gpio_dt_spec b;
    const uint16_t steps;
};

struct roller_data {
    const struct device *dev;
    struct gpio_callback a_gpio_cb;
    struct gpio_callback b_gpio_cb;
    struct k_work_delayable settle_work;

    sensor_trigger_handler_t handler;
    const struct sensor_trigger *trigger;

    uint8_t ab_state;
    uint8_t rest_state;
    int8_t travel;
    int8_t last_dir;
    int64_t last_detent_ms;
    int16_t pulses;
};

static bool is_rest_state(uint8_t state) { return state == 0 || state == 3; }

static uint8_t roller_get_ab_state(const struct device *dev) {
    const struct roller_config *cfg = dev->config;

    return (gpio_pin_get_dt(&cfg->a) << 1) | gpio_pin_get_dt(&cfg->b);
}

static int8_t roller_delta(uint8_t prev, uint8_t new) {
    switch (new | (prev << 2)) {
    case 0b0010:
    case 0b0100:
    case 0b1101:
    case 0b1011:
        return -1;
    case 0b0001:
    case 0b0111:
    case 0b1110:
    case 0b1000:
        return 1;
    case 0b1100: /* 3 -(2)-> 0 */
        return 2;
    case 0b0011: /* 0 -(2)-> 3 */
        return -2;
    default:
        return 0;
    }
}

/* Track the outputs. Called from the GPIO interrupt and from the settle work. */
static void roller_update(const struct device *dev) {
    struct roller_data *data = dev->data;

    uint8_t state = roller_get_ab_state(dev);
    uint8_t prev = data->ab_state;
    data->travel += roller_delta(prev, state);
    data->ab_state = state;

    if (state == data->rest_state) {
        data->travel = 0;
    }

    if (state != prev) {
        LOG_DBG("ab %d -> %d, travel %d", prev, state, data->travel);
    }
}

static void roller_gpio_callback(const struct device *port, struct gpio_callback *cb,
                                 uint32_t pins, struct roller_data *data) {
    unsigned int key = irq_lock();
    roller_update(data->dev);
    irq_unlock(key);

    k_work_reschedule(&data->settle_work, SETTLE_DELAY);
}

static void roller_a_gpio_callback(const struct device *port, struct gpio_callback *cb,
                                   uint32_t pins) {
    roller_gpio_callback(port, cb, pins, CONTAINER_OF(cb, struct roller_data, a_gpio_cb));
}

static void roller_b_gpio_callback(const struct device *port, struct gpio_callback *cb,
                                   uint32_t pins) {
    roller_gpio_callback(port, cb, pins, CONTAINER_OF(cb, struct roller_data, b_gpio_cb));
}

/* The outputs have been quiet for SETTLE_DELAY: report a detent if we moved. */
static void roller_settle_work_cb(struct k_work *work) {
    struct k_work_delayable *dwork = k_work_delayable_from_work(work);
    struct roller_data *data = CONTAINER_OF(dwork, struct roller_data, settle_work);
    int8_t dir = 0;

    unsigned int key = irq_lock();

    roller_update(data->dev);

    if (is_rest_state(data->ab_state) && data->ab_state != data->rest_state) {
        int64_t now = k_uptime_get();

        dir = data->travel > 0 ? 1 : (data->travel < 0 ? -1 : data->last_dir);
        if (data->last_dir != 0 && now - data->last_detent_ms < MOMENTUM_MS) {
            dir = data->last_dir;
        }

        data->pulses += dir * STEPS_PER_DETENT;
        data->last_dir = dir;
        data->last_detent_ms = now;
        data->rest_state = data->ab_state;
        data->travel = 0;
    }

    irq_unlock(key);

    if (dir != 0) {
        LOG_DBG("detent, direction %d", dir);
        if (data->handler != NULL) {
            data->handler(data->dev, data->trigger);
        }
    }
}

static int roller_setup_int(const struct device *dev, bool enable) {
    const struct roller_config *cfg = dev->config;
    gpio_flags_t flags = enable ? GPIO_INT_EDGE_BOTH : GPIO_INT_DISABLE;

    int err = gpio_pin_interrupt_configure_dt(&cfg->a, flags);
    if (err) {
        return err;
    }

    return gpio_pin_interrupt_configure_dt(&cfg->b, flags);
}

static int roller_trigger_set(const struct device *dev, const struct sensor_trigger *trig,
                              sensor_trigger_handler_t handler) {
    struct roller_data *data = dev->data;

    int err = roller_setup_int(dev, false);
    if (err) {
        return err;
    }

    data->trigger = trig;
    data->handler = handler;

    return roller_setup_int(dev, true);
}

static int roller_sample_fetch(const struct device *dev, enum sensor_channel chan) {
    /* Decoding happens as the edges arrive. */
    return 0;
}

static int roller_channel_get(const struct device *dev, enum sensor_channel chan,
                              struct sensor_value *val) {
    struct roller_data *data = dev->data;
    const struct roller_config *cfg = dev->config;

    if (chan != SENSOR_CHAN_ROTATION) {
        return -ENOTSUP;
    }

    unsigned int key = irq_lock();
    int32_t pulses = data->pulses;
    data->pulses = 0;
    irq_unlock(key);

    val->val1 = (pulses * FULL_ROTATION) / cfg->steps;
    val->val2 = (pulses * FULL_ROTATION) % cfg->steps;
    if (val->val2 != 0) {
        val->val2 *= 1000000;
        val->val2 /= cfg->steps;
    }

    return 0;
}

static const struct sensor_driver_api roller_driver_api = {
    .trigger_set = roller_trigger_set,
    .sample_fetch = roller_sample_fetch,
    .channel_get = roller_channel_get,
};

static int roller_init(const struct device *dev) {
    struct roller_data *data = dev->data;
    const struct roller_config *cfg = dev->config;

    if (!gpio_is_ready_dt(&cfg->a) || !gpio_is_ready_dt(&cfg->b)) {
        LOG_ERR("GPIO device is not ready");
        return -ENODEV;
    }

    if (gpio_pin_configure_dt(&cfg->a, GPIO_INPUT) || gpio_pin_configure_dt(&cfg->b, GPIO_INPUT)) {
        LOG_ERR("Failed to configure pins");
        return -EIO;
    }

    data->dev = dev;
    k_work_init_delayable(&data->settle_work, roller_settle_work_cb);

    gpio_init_callback(&data->a_gpio_cb, roller_a_gpio_callback, BIT(cfg->a.pin));
    gpio_init_callback(&data->b_gpio_cb, roller_b_gpio_callback, BIT(cfg->b.pin));

    if (gpio_add_callback(cfg->a.port, &data->a_gpio_cb) ||
        gpio_add_callback(cfg->b.port, &data->b_gpio_cb)) {
        LOG_ERR("Failed to add callbacks");
        return -EIO;
    }

    data->ab_state = roller_get_ab_state(dev);
    data->rest_state = data->ab_state == 3 ? 3 : 0;

    return 0;
}

#define ROLLER_INST(n)                                                                             \
    static struct roller_data roller_data_##n;                                                     \
    static const struct roller_config roller_cfg_##n = {                                           \
        .a = GPIO_DT_SPEC_INST_GET(n, a_gpios),                                                    \
        .b = GPIO_DT_SPEC_INST_GET(n, b_gpios),                                                    \
        .steps = DT_INST_PROP(n, steps),                                                           \
    };                                                                                             \
    DEVICE_DT_INST_DEFINE(n, roller_init, NULL, &roller_data_##n, &roller_cfg_##n, POST_KERNEL,    \
                          CONFIG_SENSOR_INIT_PRIORITY, &roller_driver_api);

DT_INST_FOREACH_STATUS_OKAY(ROLLER_INST)
