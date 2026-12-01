#include <zephyr/sys/atomic.h>

#include <zmk/events/battery_state_changed.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/matrix.h>
#include <zmk/physical_layouts.h>

#include "brightness.h"
#include "halves.h"

/* One byte per slot; atomic so listeners on different threads can't tear it. */
static atomic_t levels[TS_HALVES];
static atomic_t left_slot;

/* Held key positions per source: the halves' slots, then the dongle's own keys. */
#define HELD_SOURCES (TS_HALVES + 1)
static atomic_t held[HELD_SOURCES][ATOMIC_BITMAP_SIZE(ZMK_KEYMAP_LEN)];

static void apply_held(const struct zmk_position_state_changed *ev) {
    int src = ev->source < TS_HALVES ? ev->source : TS_HALVES;

    if (ev->position >= ZMK_KEYMAP_LEN) {
        return;
    }
    if (ev->state) {
        atomic_set_bit(held[src], ev->position);
    } else {
        atomic_clear_bit(held[src], ev->position);
    }
}

static void clear_held(uint8_t source) {
    for (size_t i = 0; i < ARRAY_SIZE(held[source]); i++) {
        atomic_set(&held[source][i], 0);
    }
}

bool ts_halves_key_held(void) {
    for (int src = 0; src < HELD_SOURCES; src++) {
        for (size_t i = 0; i < ARRAY_SIZE(held[src]); i++) {
            if (atomic_get(&held[src][i]) != 0) {
                return true;
            }
        }
    }
    return false;
}

#define TS_CONFIG DT_COMPAT_GET_ANY_STATUS_OKAY(zmk_term_screen)

#if DT_NODE_HAS_PROP(TS_CONFIG, left_positions)
static const uint32_t left_positions[] = DT_PROP(TS_CONFIG, left_positions);

/* 1 = left-half key, 0 = right, -1 = can't tell. */
static int key_side(uint32_t position) {
    for (size_t i = 0; i < ARRAY_SIZE(left_positions); i++) {
        if (left_positions[i] == position) {
            return 1;
        }
    }
    return 0;
}
#else
/* From the physical layout: is the key's centre left of the layout's middle? */
static int key_side(uint32_t position) {
    const struct zmk_physical_layout *const *layouts;
    size_t count = zmk_physical_layouts_get_list(&layouts);
    int selected = zmk_physical_layouts_get_selected();
    const struct zmk_physical_layout *layout;
    int32_t lo = INT32_MAX, hi = INT32_MIN;

    if (selected < 0 || (size_t)selected >= count) {
        return -1;
    }
    layout = layouts[selected];
    if (position >= layout->keys_len) {
        return -1;
    }
    for (size_t i = 0; i < layout->keys_len; i++) {
        lo = MIN(lo, layout->keys[i].x);
        hi = MAX(hi, layout->keys[i].x + layout->keys[i].width);
    }
    /* Centres and middle doubled, to stay in whole numbers. */
    return 2 * layout->keys[position].x + layout->keys[position].width < lo + hi;
}
#endif

static void apply_position(const struct zmk_position_state_changed *ev) {
    int side;

    if (TS_HALVES != 2 || !ev->state || ev->source >= TS_HALVES) {
        return; /* one half only, a release, or a key of the dongle itself */
    }
    side = key_side(ev->position);
    if (side >= 0) {
        atomic_set(&left_slot, side ? ev->source : 1 - ev->source);
    }
}

void ts_halves_apply(const zmk_event_t *eh) {
    const struct zmk_peripheral_battery_state_changed *ev;
    const struct zmk_position_state_changed *pos;
    atomic_val_t old;

    if (eh == NULL) {
        return;
    }
    pos = as_zmk_position_state_changed(eh);
    if (pos != NULL) {
        apply_held(pos);
        apply_position(pos);
        return;
    }
    ev = as_zmk_peripheral_battery_state_changed(eh);
    if (ev == NULL || ev->source >= TS_HALVES) {
        return;
    }
    old = atomic_set(&levels[ev->source], ev->state_of_charge);
    if (ev->state_of_charge == 0) {
        clear_held(ev->source); /* disconnected: its releases won't arrive */
    }

    /*
     * A half came back: wake the screen, as YADS's battery widget did (PLAN
     * 3.4). atomic_set returns the old level, so only the first caller to
     * apply this event sees the 0 -> >0 change.
     */
#if CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S > 0
    if (old == 0 && ev->state_of_charge > 0) {
        brightness_wake_screen_on_reconnect();
    }
#else
    ARG_UNUSED(old);
#endif
}

uint8_t ts_halves_level(uint8_t source) {
    return source < TS_HALVES ? (uint8_t)atomic_get(&levels[source]) : 0;
}

bool ts_halves_connected(uint8_t source) { return ts_halves_level(source) > 0; }

uint8_t ts_halves_left_slot(void) { return (uint8_t)atomic_get(&left_slot); }

uint8_t ts_halves_right_slot(void) { return TS_HALVES == 2 ? 1 - ts_halves_left_slot() : 1; }

uint8_t ts_halves_connected_count(void) {
    uint8_t n = 0;

    for (uint8_t i = 0; i < TS_HALVES; i++) {
        n += ts_halves_connected(i);
    }
    return n;
}

/* Also listen on our own, so events before the display is up are kept. */
static int halves_listener(const zmk_event_t *eh) {
    ts_halves_apply(eh);
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(term_screen_halves, halves_listener);
ZMK_SUBSCRIPTION(term_screen_halves, zmk_peripheral_battery_state_changed);
ZMK_SUBSCRIPTION(term_screen_halves, zmk_position_state_changed);
