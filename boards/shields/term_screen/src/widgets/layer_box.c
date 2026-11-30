/*
 * W2 layer panel (SPEC §7.2, §8.1, §8.2).
 *
 * Normal: highest active layer's name, uppercased, pink.
 * OFFLINE: both halves disconnected (also at boot), all red.
 * Latched NUMPAD (peach + lock) comes with PLAN 4.2.
 */
#include <zephyr/kernel.h>

#include <ctype.h>
#include <stdio.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>

#include <term_screen/palette.h>

#include "../halves.h"
#include "common.h"
#include "fonts.h"
#include "widgets.h"

/* Longest name that fits the box at 40 px (24 px per character, 264 px). */
#define NAME_MAX 11

struct layer_box_state {
    bool offline;
    char name[NAME_MAX + 1];
};

static struct ts_panel panel;
static lv_obj_t *name_text;

static void update_cb(struct layer_box_state state) {
    lv_color_t color = state.offline ? TS_RED : TS_PINK;
    lv_span_t *span = lv_spangroup_get_child(name_text, 0);

    ts_panel_set_color(&panel, color, color);
    lv_span_set_text(span, state.name);
    lv_style_set_text_color(lv_span_get_style(span), color);
    ts_text_refresh(name_text);
}

static struct layer_box_state get_state(const zmk_event_t *eh) {
    struct layer_box_state state = {0};
    zmk_keymap_layer_index_t index;
    const char *name;
    size_t i;

    ts_halves_apply(eh);
    state.offline = ts_halves_connected_count() == 0;
    if (state.offline) {
        snprintf(state.name, sizeof(state.name), "OFFLINE");
        return state;
    }

    index = zmk_keymap_highest_layer_active();
    name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(index));
    if (name == NULL || name[0] == '\0') {
        snprintf(state.name, sizeof(state.name), "%u", index);
        return state;
    }
    for (i = 0; i < NAME_MAX && name[i] != '\0'; i++) {
        state.name[i] = (char)toupper((unsigned char)name[i]);
    }
    state.name[i] = '\0';
    return state;
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_layer_box, struct layer_box_state, update_cb, get_state)
ZMK_SUBSCRIPTION(widget_layer_box, zmk_layer_state_changed);
ZMK_SUBSCRIPTION(widget_layer_box, zmk_peripheral_battery_state_changed);

void ts_layer_box_init(lv_obj_t *screen) {
    ts_panel_init(&panel, screen, 6, 32, 268, 70, "layer");

    /* Centred on x = 140 (SPEC §6: panel 6..274). */
    name_text = ts_text_box(screen, 6, 268, 67, &meslo_40, LV_TEXT_ALIGN_CENTER);
    ts_run(name_text, "", TS_PINK);

    widget_layer_box_init();
}
