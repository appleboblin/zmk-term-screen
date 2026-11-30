/*
 * W6 tmux bar (SPEC §7.5): output badge + layer list.
 *
 * Badge: the output in use, `usb` or `bleN` (N = profile index), pink. While
 * nothing is in use (e.g. the host is asleep), the preferred output in red.
 * ZMK raises zmk_endpoint_changed on every change of the selected endpoint.
 *
 * Layer list: fixed slots for the Corne keymap (v1, SPEC §7.5). The highest
 * active layer is pink with `*`; everything is gray while OFFLINE. Latched
 * NUMPAD (`pad` peach + lock) comes with PLAN 4.2.
 */
#include <zephyr/kernel.h>

#include <stdio.h>

#include <zmk/display.h>
#include <zmk/endpoints.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>
#if IS_ENABLED(CONFIG_ZMK_BLE)
#include <zmk/events/ble_active_profile_changed.h>
#endif

#include <term_screen/palette.h>

#include "../halves.h"
#include "common.h"
#include "fonts.h"
#include "widgets.h"

/* Layer indexes in zmk-config corne.keymap. */
#define LAYER_QWERT 1

struct slot {
    const char *name;
    uint8_t layer;
    bool always; /* false: shown only while active */
};

/* After the base slot (gph/qwt), in this order. */
static const struct slot slots[] = {
    {"nr", 2, true}, {"nav", 3, true}, {"fn", 4, true}, {"pad", 5, false}, {"sys", 6, false},
};

#define SLOT_COUNT (1 + ARRAY_SIZE(slots)) /* base + slots */
#define SLOT_TEXT 8                        /* " nav*" + NUL, with room */

struct tmux_bar_state {
    /* badge */
    char badge[8];
    bool badge_ok;
    /* layer list */
    char text[SLOT_COUNT][SLOT_TEXT];
    uint8_t color[SLOT_COUNT]; /* enum slot_color */
};

enum slot_color { SLOT_GRAY, SLOT_LOWER, SLOT_HIGHEST };

static lv_obj_t *badge_bg, *badge_text, *layer_text;

static bool layer_active(uint8_t index) {
    return zmk_keymap_layer_active(zmk_keymap_layer_index_to_id(index));
}

static void badge_state(struct tmux_bar_state *state, const zmk_event_t *eh) {
    static struct zmk_endpoint_instance selected;
    static bool have_selected;
    const struct zmk_endpoint_changed *ev = eh ? as_zmk_endpoint_changed(eh) : NULL;
    struct zmk_endpoint_instance preferred = zmk_endpoint_get_preferred();
    struct zmk_endpoint_instance shown;

    if (ev != NULL) {
        selected = ev->endpoint;
        have_selected = true;
    } else if (!have_selected) {
        selected = zmk_endpoint_get_selected();
        have_selected = true;
    }

    /* In use: show it, pink. Nothing in use: show what ZMK is waiting for, red. */
    state->badge_ok = selected.transport != ZMK_TRANSPORT_NONE;
    shown = state->badge_ok ? selected : preferred;
    if (shown.transport == ZMK_TRANSPORT_BLE) {
        snprintf(state->badge, sizeof(state->badge), "ble%d", shown.ble.profile_index);
    } else {
        snprintf(state->badge, sizeof(state->badge), "usb");
    }
}

static void layer_state(struct tmux_bar_state *state) {
    bool offline = ts_halves_connected_count() == 0;
    uint8_t highest = zmk_keymap_highest_layer_active();
    bool lower = IS_ENABLED(CONFIG_TERM_SCREEN_SHOW_LOWER_LAYERS);
    bool top;

    /* Base slot: qwt while QWERTY is on, else gph. Never "lower". */
    top = !offline && highest <= LAYER_QWERT;
    snprintf(state->text[0], SLOT_TEXT, "%s%s", layer_active(LAYER_QWERT) ? "qwt" : "gph",
             top ? "*" : "");
    state->color[0] = top ? SLOT_HIGHEST : SLOT_GRAY;

    for (size_t i = 0; i < ARRAY_SIZE(slots); i++) {
        const struct slot *s = &slots[i];
        bool active = layer_active(s->layer);

        top = !offline && highest == s->layer;
        if (!s->always && !active) {
            state->text[i + 1][0] = '\0';
            continue;
        }
        snprintf(state->text[i + 1], SLOT_TEXT, " %s%s", s->name, top ? "*" : "");
        state->color[i + 1] = top                         ? SLOT_HIGHEST
                              : (!offline && active && lower) ? SLOT_LOWER
                                                              : SLOT_GRAY;
    }
}

static struct tmux_bar_state get_state(const zmk_event_t *eh) {
    struct tmux_bar_state state = {0};

    ts_halves_apply(eh);
    badge_state(&state, eh);
    layer_state(&state);
    return state;
}

static void update_cb(struct tmux_bar_state state) {
    const lv_color_t slot_colors[] = {
        [SLOT_GRAY] = TS_OVERLAY0,
        [SLOT_LOWER] = TS_TEXT,
        [SLOT_HIGHEST] = TS_PINK,
    };

    lv_obj_set_style_bg_color(badge_bg, state.badge_ok ? TS_PINK : TS_RED, LV_PART_MAIN);
    lv_span_set_text(lv_spangroup_get_child(badge_text, 0), state.badge);
    ts_text_refresh(badge_text);

    for (int i = 0; i < SLOT_COUNT; i++) {
        lv_span_t *span = lv_spangroup_get_child(layer_text, i);

        lv_span_set_text(span, state.text[i]);
        lv_style_set_text_color(lv_span_get_style(span), slot_colors[state.color[i]]);
    }
    ts_text_refresh(layer_text);
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_tmux_bar, struct tmux_bar_state, update_cb, get_state)
ZMK_SUBSCRIPTION(widget_tmux_bar, zmk_endpoint_changed);
ZMK_SUBSCRIPTION(widget_tmux_bar, zmk_layer_state_changed);
ZMK_SUBSCRIPTION(widget_tmux_bar, zmk_peripheral_battery_state_changed);
#if IS_ENABLED(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(widget_tmux_bar, zmk_ble_active_profile_changed);
#endif

void ts_tmux_bar_init(lv_obj_t *screen) {
    ts_rect(screen, 0, 216, 280, 24, TS_CRUST);
    badge_bg = ts_rect(screen, 0, 216, 56, 24, TS_PINK);

    /* Badge text centred at x = 32 (SPEC §6 W6a). */
    badge_text = ts_text_box(screen, 0, 64, 228, &meslo_bold_12, LV_TEXT_ALIGN_CENTER);
    ts_run(badge_text, "", TS_BASE);

    layer_text = ts_text(screen, 64, 228, &meslo_12);
    for (int i = 0; i < SLOT_COUNT; i++) {
        ts_run(layer_text, "", TS_OVERLAY0);
    }

    widget_tmux_bar_init();
}
