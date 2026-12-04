/*
 * W5 mods panel (SPEC §7.4): `SFT CTL ALT GUI`, left and right merged.
 * Active: uppercase pink. Inactive: lowercase gray. A pending `&sk LSHFT`
 * holds the modifier in the HID report, so it shows as active.
 * Caps lock / num lock on the right side are PLAN Phase 7.
 *
 * The explicit modifiers are read in the display callback, not in get_state:
 * ZMK runs listeners in link order, so this widget could see a keycode event
 * before ZMK's hid_listener has updated the report. The display callback runs
 * later on the display work queue, after the event is fully handled.
 */
#include <zephyr/kernel.h>

#include <dt-bindings/zmk/modifiers.h>
#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/hid.h>

#include <term_screen/palette.h>

#include "common.h"
#include "fonts.h"
#include "widgets.h"

struct mod {
    zmk_mod_flags_t mask;
    const char *on;
    const char *off;
};

static const struct mod mods[] = {
    {MOD_LSFT | MOD_RSFT, "SFT", "sft"},
    {MOD_LCTL | MOD_RCTL, "CTL", "ctl"},
    {MOD_LALT | MOD_RALT, "ALT", "alt"},
    {MOD_LGUI | MOD_RGUI, "GUI", "gui"},
};

static struct ts_panel panel;
static lv_obj_t *mods_text;

/* Nothing to carry: the callback reads the HID report itself. */
struct mods_box_state {
    uint8_t unused;
};

static struct mods_box_state get_state(const zmk_event_t *eh) {
    ARG_UNUSED(eh);
    return (struct mods_box_state){0};
}

static void update_cb(struct mods_box_state state) {
    zmk_mod_flags_t active = zmk_hid_get_explicit_mods();

    ARG_UNUSED(state);
    /* Spans alternate: mod, " ", mod, " ", ... */
    for (size_t i = 0; i < ARRAY_SIZE(mods); i++) {
        lv_span_t *span = lv_spangroup_get_child(mods_text, 2 * i);
        bool on = (active & mods[i].mask) != 0;

        lv_span_set_text_static(span, on ? mods[i].on : mods[i].off);
        lv_style_set_text_color(lv_span_get_style(span), on ? TS_PINK : TS_OVERLAY0);
    }
    ts_text_refresh(mods_text);
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_mods_box, struct mods_box_state, update_cb, get_state)
ZMK_SUBSCRIPTION(widget_mods_box, zmk_keycode_state_changed);

void ts_mods_box_init(lv_obj_t *screen) {
    ts_panel_init(&panel, screen, TS_PANEL_X, 158, TS_PANEL_W, 41, "mods");
    ts_panel_set_color(&panel, TS_SURFACE1, TS_SUBTEXT1);

    mods_text = ts_text_box(screen, TS_PANEL_X, TS_PANEL_W, 179, &meslo_26, LV_TEXT_ALIGN_CENTER);
    for (size_t i = 0; i < ARRAY_SIZE(mods); i++) {
        if (i > 0) {
            ts_run(mods_text, " ", TS_OVERLAY0);
        }
        ts_run(mods_text, mods[i].off, TS_OVERLAY0);
    }

    widget_mods_box_init();
}
