/*
 * W3/W4 battery panels (SPEC §7.3).
 *
 * A dongle for a split keyboard (2 peripherals) shows `left` and `right`
 * panels, each with a 10-cell bar on line 1 and `NN%` on line 2. A dongle for
 * a keyboard that isn't split (1 peripheral, PLAN 8.3) shows one full-width
 * `battery` panel with a 20-cell bar and `NN%` on one centred line.
 *
 * Bar `[##########]`: pct * cells / 100, at least 1 when pct > 0, in the
 * level colour (green >= 50, yellow 20-49, red < 20); empty cells gray.
 * `NN%` in the text colour, red below 20. Disconnected (level 0, see
 * halves.h): red border and title, all-gray bar, red `--%`.
 *
 * Which slot is which side comes from halves.c (SPEC D8, PLAN 4.1): it
 * changes on the first key press after a half connects, so key presses
 * redraw the panels too, but only when something changed.
 */
#include <zephyr/kernel.h>

#include <stdio.h>
#include <string.h>

#include <zephyr/sys/util.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/position_state_changed.h>

#include <term_screen/palette.h>

#include "../halves.h"
#include "common.h"
#include "fonts.h"
#include "widgets.h"

#if TS_HALVES == 1
#define SIDES 1
#define CELLS 20
#else
#define SIDES 2
#define CELLS 10
#endif

/* Spans of the bar text, in order. With one panel the percentage follows the
   bar on the same line (BAR_PCT); with two it has a line of its own. */
enum { BAR_OPEN, BAR_FILLED, BAR_EMPTY, BAR_CLOSE, BAR_PCT };

struct battery_box {
    struct ts_panel panel;
    lv_obj_t *bar;
    lv_obj_t *pct; /* the text holding the percentage: its own line, or bar */
    int pct_span;
};

struct battery_state {
    uint8_t level[SIDES];
};

static struct battery_box boxes[SIDES];

static lv_color_t level_color(uint8_t pct) {
    if (pct >= 50) {
        return TS_GREEN;
    }
    return pct >= 20 ? TS_YELLOW : TS_RED;
}

static void set_span(lv_obj_t *text, int index, const char *str, lv_color_t color) {
    lv_span_t *span = lv_spangroup_get_child(text, index);

    lv_span_set_text(span, str);
    lv_style_set_text_color(lv_span_get_style(span), color);
}

static void draw(struct battery_box *box, uint8_t pct) {
    char filled[CELLS + 1], empty[CELLS + 1], text[7];
    bool connected = pct > 0;
    lv_color_t lvl = connected ? level_color(pct) : TS_SURFACE1;
    int cells = connected ? MAX(1, MIN(pct, 100) * CELLS / 100) : 0;

    memset(filled, '#', cells);
    filled[cells] = '\0';
    memset(empty, '-', CELLS - cells);
    empty[CELLS - cells] = '\0';

    if (connected) {
        snprintf(text, sizeof(text), SIDES == 1 ? "  %u%%" : "%u%%", MIN(pct, 100));
        ts_panel_set_color(&box->panel, TS_SURFACE1, TS_SUBTEXT1);
    } else {
        snprintf(text, sizeof(text), SIDES == 1 ? "  --%%" : "--%%");
        ts_panel_set_color(&box->panel, TS_RED, TS_RED);
    }

    set_span(box->bar, BAR_OPEN, "[", lvl);
    set_span(box->bar, BAR_FILLED, filled, lvl);
    set_span(box->bar, BAR_EMPTY, empty, TS_SURFACE1);
    set_span(box->bar, BAR_CLOSE, "]", lvl);
    set_span(box->pct, box->pct_span, text, (!connected || pct < 20) ? TS_RED : TS_TEXT);
    ts_text_refresh(box->bar);
    if (box->pct != box->bar) {
        ts_text_refresh(box->pct);
    }
}

static struct battery_state get_state(const zmk_event_t *eh) {
    struct battery_state state;

    ts_halves_apply(eh);
#if SIDES == 1
    state.level[0] = ts_halves_level(0);
#else
    state.level[0] = ts_halves_level(ts_halves_left_slot());
    state.level[1] = ts_halves_level(ts_halves_right_slot());
#endif
    return state;
}

static void update_cb(struct battery_state state) {
    static struct battery_state shown;
    static bool drawn;

    if (drawn && memcmp(&state, &shown, sizeof(state)) == 0) {
        return; /* most key presses change nothing here */
    }
    shown = state;
    drawn = true;
    for (int i = 0; i < SIDES; i++) {
        draw(&boxes[i], state.level[i]);
    }
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_battery_box, struct battery_state, update_cb, get_state)
ZMK_SUBSCRIPTION(widget_battery_box, zmk_peripheral_battery_state_changed);
ZMK_SUBSCRIPTION(widget_battery_box, zmk_position_state_changed);

#define BOX_Y 110
#define BOX_H 50
#define BOX_GAP 6
#define BOX_W ((TS_PANEL_W - BOX_GAP) / 2) /* left and right panels */

static void create_bar(struct battery_box *box) {
    for (int i = BAR_OPEN; i <= BAR_CLOSE; i++) {
        ts_run(box->bar, "", TS_SURFACE1);
    }
}

#if SIDES == 1
/* One full-width panel, bar and percentage on one line, centred. */
static void create(struct battery_box *box, lv_obj_t *screen) {
    ts_panel_init(&box->panel, screen, TS_PANEL_X, BOX_Y, TS_PANEL_W, BOX_H, "battery");

    box->bar = ts_text_box(screen, TS_PANEL_X, TS_PANEL_W, BOX_Y + 28, &meslo_14,
                           LV_TEXT_ALIGN_CENTER);
    create_bar(box);
    ts_run(box->bar, "", TS_TEXT);
    box->pct = box->bar;
    box->pct_span = BAR_PCT;
}

void ts_battery_box_init(lv_obj_t *screen) {
    create(&boxes[0], screen);

    widget_battery_box_init();
}
#else
static void create(struct battery_box *box, lv_obj_t *screen, int32_t x, const char *title) {
    ts_panel_init(&box->panel, screen, x, BOX_Y, BOX_W, BOX_H, title);

    box->bar = ts_text(screen, x + 8, BOX_Y + 20, &meslo_14);
    create_bar(box);
    box->pct = ts_text(screen, x + 8, BOX_Y + 37, &meslo_14);
    ts_run(box->pct, "", TS_TEXT);
    box->pct_span = 0;
}

void ts_battery_box_init(lv_obj_t *screen) {
    create(&boxes[0], screen, TS_PANEL_X, "left");
    create(&boxes[1], screen, TS_PANEL_X + BOX_W + BOX_GAP, "right");

    widget_battery_box_init();
}
#endif
