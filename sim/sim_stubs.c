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
#include <zmk/events/endpoint_changed.h>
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

/*
 * Fake data script, one step every 2 s, looping. Layer numbers as in
 * zmk-config corne.keymap (and sim/config keymap); -1 = base only.
 * Battery 0 = that half disconnected (what ZMK sends on disconnect).
 */
struct step {
    int8_t layer;
    uint8_t left, right;
    bool usb; /* USB selected (badge pink) or nothing selected (red) */
};

static const struct step script[] = {
    {-1, 0, 0, true},    /* boot: OFFLINE */
    {-1, 82, 43, true},  /* both connected: GRAPHITE, gph* */
    {3, 82, 43, true},   /* NAV, nav* */
    {4, 81, 43, true},   /* FUNCTION, fn* */
    {5, 81, 42, true},   /* NUMPAD, pad* appears */
    {6, 81, 42, true},   /* SYS, sys* appears */
    {2, 80, 0, false},   /* NUMROW, right half gone, host asleep (red usb) */
    {1, 80, 91, true},   /* QWERTY: qwt*, right back */
    {-1, 12, 91, true},  /* left low */
};

static void tick(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(tick_work, tick);

static void tick(struct k_work *work) {
    static uint8_t i;
    static int8_t active = -1;
    const struct step *st = &script[i % ARRAY_SIZE(script)];

    if (active >= 0) {
        zmk_keymap_layer_deactivate(active, false);
    }
    active = st->layer;
    if (active >= 0) {
        zmk_keymap_layer_activate(active, false);
    }
    battery(0, st->left);
    battery(1, st->right);
    raise_zmk_endpoint_changed((struct zmk_endpoint_changed){
        .endpoint = {.transport = st->usb ? ZMK_TRANSPORT_USB : ZMK_TRANSPORT_NONE}});

    i++;
    k_work_schedule(&tick_work, K_SECONDS(2));
}

static int sim_init(void) {
    raise_zmk_usb_conn_state_changed(
        (struct zmk_usb_conn_state_changed){.conn_state = ZMK_USB_CONN_HID});
    k_work_schedule(&tick_work, K_NO_WAIT);
    return 0;
}

SYS_INIT(sim_init, APPLICATION, 99);
