#include <zephyr/sys/atomic.h>

#include <zmk/events/battery_state_changed.h>

#include "halves.h"

/* One byte per slot; atomic so listeners on different threads can't tear it. */
static atomic_t levels[TS_HALVES];

void ts_halves_apply(const zmk_event_t *eh) {
    const struct zmk_peripheral_battery_state_changed *ev;

    if (eh == NULL) {
        return;
    }
    ev = as_zmk_peripheral_battery_state_changed(eh);
    if (ev != NULL && ev->source < TS_HALVES) {
        atomic_set(&levels[ev->source], ev->state_of_charge);
    }
}

uint8_t ts_halves_level(uint8_t source) {
    return source < TS_HALVES ? (uint8_t)atomic_get(&levels[source]) : 0;
}

bool ts_halves_connected(uint8_t source) { return ts_halves_level(source) > 0; }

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
