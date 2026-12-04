/*
 * W2 layer panel (SPEC §7.2, §8.1, §8.2).
 *
 * Normal: highest active layer's name, uppercased, pink.
 * OFFLINE: both halves disconnected (also at boot), all red.
 * Latched (PLAN 4.2): the highest layer is marked `latch` and no key is
 * held: peach, with a lock 8 px after the name, name and lock centred as a
 * group (renders/2-numpad-latched.png). The lock is its own label so
 * LOCK_DY can move it on hardware (SPEC §7.2).
 */
#include <zephyr/kernel.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/keymap.h>

#include <term_screen/palette.h>

#include "../halves.h"
#include "common.h"
#include "fonts.h"
#include "widgets.h"

/* Longest name that fits the box at 40 px (24 px per character, 240 px). */
#define LAYER_NAME_MAX 10

#define BOX_MID (TS_PANEL_X + TS_PANEL_W / 2)
#define BOX_Y 38
#define BOX_H 56
#define NAME_Y 68     /* capitals' centre */
#define LOCK_GAP 8    /* between name and lock */
#define LOCK_DY 0     /* vertical nudge for the lock, tune on hardware */

struct layer_box_state {
    bool offline;
    bool latched;
    char name[LAYER_NAME_MAX + 1];
};

static struct ts_panel panel;
static lv_obj_t *name_text;           /* centred: normal and OFFLINE */
static lv_obj_t *latch_name, *latch_lock; /* placed as a group: latched */

static void set_text(lv_obj_t *text, const char *str, lv_color_t color) {
    lv_span_t *span = lv_spangroup_get_child(text, 0);

    lv_span_set_text(span, str);
    lv_style_set_text_color(lv_span_get_style(span), color);
    ts_text_refresh(text);
}

static void update_cb(struct layer_box_state state) {
    static struct layer_box_state shown;
    static bool drawn;
    lv_color_t color = state.offline ? TS_RED : state.latched ? TS_PEACH : TS_PINK;

    if (drawn && memcmp(&state, &shown, sizeof(state)) == 0) {
        return; /* most key presses change nothing here */
    }
    shown = state;
    drawn = true;

    ts_panel_set_color(&panel, color, color);
    if (state.latched) {
        int32_t name_w = lv_text_get_width(state.name, strlen(state.name), &meslo_40, 0);
        int32_t lock_w = lv_text_get_width(TS_GLYPH_LOCK, strlen(TS_GLYPH_LOCK), &meslo_40, 0);
        int32_t x = BOX_MID - (name_w + LOCK_GAP + lock_w) / 2;

        set_text(latch_name, state.name, color);
        set_text(latch_lock, TS_GLYPH_LOCK, color);
        lv_obj_set_x(latch_name, x);
        lv_obj_set_x(latch_lock, x + name_w + LOCK_GAP);
        lv_obj_add_flag(name_text, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(latch_name, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(latch_lock, LV_OBJ_FLAG_HIDDEN);
    } else {
        set_text(name_text, state.name, color);
        lv_obj_clear_flag(name_text, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(latch_name, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(latch_lock, LV_OBJ_FLAG_HIDDEN);
    }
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
    state.latched = ts_bar_latched(index);
    name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(index));
    if (name == NULL || name[0] == '\0') {
        snprintf(state.name, sizeof(state.name), "%u", index);
        return state;
    }
    for (i = 0; i < LAYER_NAME_MAX && name[i] != '\0'; i++) {
        state.name[i] = (char)toupper((unsigned char)name[i]);
    }
    state.name[i] = '\0';
    return state;
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_layer_box, struct layer_box_state, update_cb, get_state)
ZMK_SUBSCRIPTION(widget_layer_box, zmk_layer_state_changed);
ZMK_SUBSCRIPTION(widget_layer_box, zmk_peripheral_battery_state_changed);
ZMK_SUBSCRIPTION(widget_layer_box, zmk_position_state_changed);

void ts_layer_box_init(lv_obj_t *screen) {
    ts_panel_init(&panel, screen, TS_PANEL_X, BOX_Y, TS_PANEL_W, BOX_H, "layer");

    name_text =
        ts_text_box(screen, TS_PANEL_X, TS_PANEL_W, NAME_Y, &meslo_40, LV_TEXT_ALIGN_CENTER);
    ts_run(name_text, "", TS_PINK);
    latch_name = ts_text(screen, 0, NAME_Y, &meslo_40);
    ts_run(latch_name, "", TS_PEACH);
    latch_lock = ts_text(screen, 0, NAME_Y + LOCK_DY, &meslo_40);
    ts_run(latch_lock, "", TS_PEACH);
    lv_obj_add_flag(latch_name, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(latch_lock, LV_OBJ_FLAG_HIDDEN);

    widget_layer_box_init();
}
