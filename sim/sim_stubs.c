/*
 * Simulator-only stand-ins (sim/README.md).
 *
 * native_sim has no BLE, USB or battery, so this provides the ZMK functions
 * and events the screen uses, and plays fake data on a 2 s loop so the
 * widgets have something to show. Never built for hardware.
 */
#include <zephyr/kernel.h>
#include <zephyr/drivers/display.h>
#include <zephyr/sys/crc.h>
#include <zephyr/sys/mem_stats.h>
#include <lvgl_mem.h>
#include <zephyr/fff.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <dt-bindings/zmk/keys.h>
#include <dt-bindings/zmk/modifiers.h>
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
    uint8_t left, right; /* battery of slot 0 and slot 1 */
    bool usb;    /* USB selected (badge pink) or nothing selected (red) */
    uint8_t mods; /* MOD_* held during this step (pressed through ZMK's HID) */
    int8_t press_slot; /* split slot that presses press_pos this step, -1 = none */
    uint8_t press_pos; /* sim.overlay: 0, 1 on the left half, 2, 3 on the right */
    bool hold;         /* keep press_pos held until the next step */
};

static const struct step script[] = {
    {-1, 0, 0, true, 0, -1, 0},                   /* boot: OFFLINE */
    {-1, 82, 43, true, MOD_LSFT, -1, 0},          /* GRAPHITE, gph*, SFT */
    {3, 82, 43, true, MOD_LCTL, -1, 0},           /* NAV, nav*, CTL */
    {4, 81, 43, true, 0, 1, 0},                   /* FUNCTION; slot 1 presses a left key: panels swap, 43 left */
    {5, 81, 42, true, MOD_RSFT | MOD_LGUI, 0, 3, true}, /* NUMPAD held (pad*, pink); slot 0 holds a right key: stays swapped */
    {6, 81, 42, true, MOD_RALT, 0, 1},            /* SYS; slot 0 presses a left key: back, 81 left */
    {2, 80, 0, false, 0, 1, 2},                   /* NUMROW, slot 1 gone (right panel red), host asleep */
    {1, 80, 91, true, MOD_LCTL | MOD_LALT | MOD_LSFT | MOD_LGUI, -1, 0}, /* QWERTY, all mods */
    {-1, 12, 91, true, 0, -1, 0},                 /* left low */
    {5, 12, 91, true, 0, -1, 0},                  /* NUMPAD with no key held: latched (peach + lock) */
    {-1, 12, 91, true, 0, 0, 0},                  /* base; caps word key: prompt uppercase peach */
    {-1, 12, 91, true, 0, 0, 0},                  /* caps word key again: back to normal */
    {-1, 12, 91, true, 0, 0, 1},                  /* &dscr DSCR_TOG: screen off */
    {-1, 12, 91, true, 0, 0, 1},                  /* &dscr DSCR_TOG: screen on */
    {-1, 12, 91, true, 0, 1, 2},                  /* &dscr DSCR_DN (a right-half key): one step dimmer */
    {-1, 12, 91, true, 0, 1, 3},                  /* &dscr DSCR_UP (a right-half key): one step brighter */
    /* DSCR_DN to the end: 70, 60, …, 10, 1, then off. */
    {-1, 12, 91, true, 0, 1, 2},                  /* DSCR_DN: 70 */
    {-1, 12, 91, true, 0, 1, 2},                  /* DSCR_DN: 60 */
    {-1, 12, 91, true, 0, 1, 2},                  /* DSCR_DN: 50 */
    {-1, 12, 91, true, 0, 1, 2},                  /* DSCR_DN: 40 */
    {-1, 12, 91, true, 0, 1, 2},                  /* DSCR_DN: 30 */
    {-1, 12, 91, true, 0, 1, 2},                  /* DSCR_DN: 20 */
    {-1, 12, 91, true, 0, 1, 2},                  /* DSCR_DN: 10 */
    {-1, 12, 91, true, 0, 1, 2},                  /* DSCR_DN: 1 */
    {-1, 12, 91, true, 0, 1, 2},                  /* DSCR_DN: off */
    {-1, 12, 91, true, 0, 1, 3},                  /* DSCR_UP: on at 11 */
    {-1, 12, 91, true, 0, 0, 1},                  /* DSCR_TOG: off */
    {-1, 12, 91, true, 0, 0, 0},                  /* typing while off must stay off */
    {-1, 12, 91, true, 0, 0, 1},                  /* DSCR_TOG: on */
};

/* From the shield's brightness.c (include/term_screen/screen.h). */
uint8_t ts_screen_brightness_percent(void);

/* From the shield's halves.c, to log what the battery panels show. */
uint8_t ts_halves_left_slot(void);
uint8_t ts_halves_level(uint8_t source);

static void key(int8_t slot, uint8_t position, bool pressed) {
    raise_zmk_position_state_changed((struct zmk_position_state_changed){
        .source = slot, .position = position, .state = pressed, .timestamp = k_uptime_get()});
}

/* Press (and release, unless the step holds it) this step's key. */
static void press(const struct step *st) {
    static const struct step *holding;

    if (holding != NULL) {
        key(holding->press_slot, holding->press_pos, false);
        holding = NULL;
    }
    if (st->press_slot < 0) {
        return;
    }
    key(st->press_slot, st->press_pos, true);
    if (st->hold) {
        holding = st;
    } else {
        key(st->press_slot, st->press_pos, false);
    }
}

/* Press/release modifier keys so the HID report changes like on the dongle. */
static void set_mods(uint8_t want) {
    static uint8_t held;
    static const uint32_t keys[8] = {LCTRL, LSHFT, LALT, LGUI, RCTRL, RSHFT, RALT, RGUI};

    for (int bit = 0; bit < 8; bit++) {
        bool on = want & BIT(bit), was = held & BIT(bit);

        if (on != was) {
            raise_zmk_keycode_state_changed_from_encoded(keys[bit], on, k_uptime_get());
        }
    }
    held = want;
}

static void tick(struct k_work *work);
static K_WORK_DELAYABLE_DEFINE(tick_work, tick);

/* A second checksum 1 s into each step, for things that last less than a
   step (the 1.5 s brightness feedback, PLAN 5.2). */
static uint32_t screen_crc(void);
static unsigned peek_step;
static void peek(struct k_work *work) {
    printk("sim: screen 1 s into step %u: %08x\n", peek_step, screen_crc());
}
static K_WORK_DELAYABLE_DEFINE(peek_work, peek);

/*
 * Checksum of what the screen shows, logged once per step. The simulator's
 * clock is simulated, so the same firmware gives the same checksums every
 * run: compare runs before and after a change that shouldn't change the
 * picture.
 */
static uint8_t screen_buf[280 * 240 * 2];

static uint32_t screen_crc(void) {
    const struct device *dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
    struct display_buffer_descriptor desc = {
        .buf_size = sizeof(screen_buf), .width = 280, .height = 240, .pitch = 280};

    if (display_read(dev, 0, 0, &desc, screen_buf) != 0) {
        return 0;
    }
    return crc32_ieee(screen_buf, sizeof(screen_buf));
}

/*
 * Frame dump (CONFIG_TERM_SCREEN_SIM_DUMP_STEP): the screen after that step
 * as hex lines `sim: frame <offset> <hex>`, 40 bytes each (printk cuts long
 * lines). sim/frame_to_png.py turns the log into a PNG; README screenshots
 * come from it. Call right after screen_crc(), which fills screen_buf.
 */
static void dump_frame(void) {
    for (size_t off = 0; off < sizeof(screen_buf); off += 40) {
        char hex[81];

        for (int j = 0; j < 40; j++) {
            snprintk(&hex[j * 2], 3, "%02x", screen_buf[off + j]);
        }
        printk("sim: frame %u %s\n", (unsigned)off, hex);
    }
}

static void tick(struct k_work *work) {
    static uint8_t i;
    static int8_t active = -1;
    const struct step *st = &script[i % ARRAY_SIZE(script)];

    if (i > 0) {
        /* The screen now shows the previous step. */
        struct sys_memory_stats heap;

        lvgl_heap_stats(&heap);
        printk("sim: screen after step %u: %08x\n", (unsigned)((i - 1) % ARRAY_SIZE(script)),
               screen_crc());
        if (i - 1 == CONFIG_TERM_SCREEN_SIM_DUMP_STEP) {
            dump_frame();
        }
        /* LVGL's heap is CONFIG_LV_Z_MEM_POOL_SIZE on the XIAO too: watch the peak. */
        printk("sim: lvgl heap %u B used, peak %u B, of %u B\n", (unsigned)heap.allocated_bytes,
               (unsigned)heap.max_allocated_bytes, CONFIG_LV_Z_MEM_POOL_SIZE);
    }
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
    set_mods(st->mods);
    press(st);
    printk("sim: step %u, brightness %u%%\n", (unsigned)(i % ARRAY_SIZE(script)),
           ts_screen_brightness_percent());
    printk("sim: step %u, left panel slot %u (%u%%), right panel %u%%\n",
           (unsigned)(i % ARRAY_SIZE(script)), ts_halves_left_slot(),
           ts_halves_level(ts_halves_left_slot()), ts_halves_level(1 - ts_halves_left_slot()));

    peek_step = i % ARRAY_SIZE(script);
    k_work_schedule(&peek_work, K_SECONDS(1));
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
