/*
 * Simulator-only stand-ins (sim/README.md).
 *
 * native_sim has no BLE, USB or battery, so this provides the ZMK functions
 * and events the screen uses, and plays fake data on a 2 s loop so the
 * widgets have something to show. Never built for hardware.
 */
#include <zephyr/kernel.h>
#include <zephyr/fff.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/keymap.h>
#include <zmk/usb.h>

DEFINE_FFF_GLOBALS; /* for zephyr,fake-pwm */

ZMK_EVENT_IMPL(zmk_battery_state_changed);
ZMK_EVENT_IMPL(zmk_peripheral_battery_state_changed);
ZMK_EVENT_IMPL(zmk_ble_active_profile_changed);
ZMK_EVENT_IMPL(zmk_usb_conn_state_changed);

uint8_t zmk_battery_state_of_charge(void) { return 100; }
int zmk_ble_active_profile_index(void) { return 0; }
bool zmk_ble_active_profile_is_connected(void) { return false; }
bool zmk_ble_active_profile_is_open(void) { return true; }
bool zmk_usb_is_hid_ready(void) { return true; }

static void battery(uint8_t source, uint8_t pct) {
    raise_zmk_peripheral_battery_state_changed(
        (struct zmk_peripheral_battery_state_changed){.source = source, .state_of_charge = pct});
}

/* Layer numbers as in zmk-config corne.keymap (and sim/config keymap). */
static const int8_t layer_loop[] = {-1, 3, 4, 5, 2, 1};

static void tick(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(tick_work, tick);

static void tick(struct k_work *work) {
    static uint8_t step;
    static int8_t active = -1;

    if (active >= 0) {
        zmk_keymap_layer_deactivate(active, false);
    }
    active = layer_loop[step % ARRAY_SIZE(layer_loop)];
    if (active >= 0) {
        zmk_keymap_layer_activate(active, false);
    }

    battery(0, 82);
    battery(1, (uint8_t)((43 + 9 * step) % 100));
    step++;
    k_work_schedule(&tick_work, K_SECONDS(2));
}

static int sim_init(void) {
    raise_zmk_usb_conn_state_changed(
        (struct zmk_usb_conn_state_changed){.conn_state = ZMK_USB_CONN_HID});
    k_work_schedule(&tick_work, K_MSEC(500));
    return 0;
}

SYS_INIT(sim_init, APPLICATION, 99);
