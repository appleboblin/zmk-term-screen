/*
 * W6 tmux bar (SPEC §7.5): output badge + layer list.
 *
 * Badge: the output in use, `usb` or `bleN` (N = profile index), pink. While
 * nothing is in use (e.g. the host is asleep), the preferred output in red.
 * ZMK raises zmk_endpoint_changed on every change of the selected endpoint.
 *
 * Layer list (SPEC §7.5, PLAN 8.1): the slots come from the bar node of the
 * zmk,term-screen node in the keymap, in order. A slot shows the label of
 * its first active layer (the last label when none is active), and is hidden
 * while inactive if only-while-active is set. The slot holding the highest
 * active layer is pink with `*`; everything is gray while OFFLINE. A slot
 * with layer 0 (the base layer, always on) is never shown as "lower".
 * Without a bar node (PLAN 8.2, owner Nov 30), each layer gets a slot
 * labelled with the shortest start of its name, lowercased, that tells it
 * apart from the other layers' names (3 to 6 letters: NumRow and Numpad
 * become `numr` and `nump`; names alike for 6 letters get their layer
 * number). Layers are shown in keymap order while they
 * fit in the bar; the rest appear only while active.
 *
 * Latched (SPEC §8.1, PLAN 4.2): a slot marked `latch` whose layer is on
 * while no key is held (sticky, num-word or toggled) is peach with a lock
 * and no `*`. ts_bar_latched() tells the layer box the same.
 */
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <zmk/display.h>
#include <zmk/endpoints.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/keymap.h>
#if IS_ENABLED(CONFIG_ZMK_BLE)
#include <zmk/events/ble_active_profile_changed.h>
#endif

#include <term_screen/palette.h>

#include "../halves.h"
#include "common.h"
#include "fonts.h"
#include "widgets.h"

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

struct slot {
    const uint8_t *layers;
    const char *const *labels;
    uint8_t len;
    bool only_while_active;
    bool latch;
};

#define LABEL_MAX 6
#define BAR_CHARS 24 /* 168 px of bar at 7 px per character (SPEC §6 W6) */
#define SLOT_TEXT (1 + LABEL_MAX + 1 + sizeof(TS_GLYPH_LOCK)) /* " label" + " lock" or "*", NUL */

#define TS_CONFIG DT_COMPAT_GET_ANY_STATUS_OKAY(zmk_term_screen)
#define BAR_NODE DT_CHILD(TS_CONFIG, bar)

#if DT_NODE_EXISTS(BAR_NODE)

#define LABEL_FITS(node, prop, idx)                                                                \
    BUILD_ASSERT(sizeof(DT_PROP_BY_IDX(node, prop, idx)) <= LABEL_MAX + 1,                         \
                 "term-screen bar: labels are at most 6 characters");
#define LAYER_EXISTS(node, prop, idx)                                                              \
    BUILD_ASSERT(DT_PROP_BY_IDX(node, prop, idx) < ZMK_KEYMAP_LAYERS_LEN,                          \
                 "term-screen bar: layer index past the keymap's last layer");
#define SLOT_ARRAYS(node)                                                                          \
    BUILD_ASSERT(DT_PROP_LEN(node, layers) == DT_PROP_LEN(node, labels),                           \
                 "term-screen bar: give each slot one label per layer");                         \
    DT_FOREACH_PROP_ELEM(node, labels, LABEL_FITS)                                                 \
    DT_FOREACH_PROP_ELEM(node, layers, LAYER_EXISTS)                                               \
    static const uint8_t UTIL_CAT(slot_layers_, DT_DEP_ORD(node))[] = DT_PROP(node, layers);      \
    static const char *const UTIL_CAT(slot_labels_, DT_DEP_ORD(node))[] = DT_PROP(node, labels);
#define SLOT_ENTRY(node)                                                                           \
    {                                                                                              \
        .layers = UTIL_CAT(slot_layers_, DT_DEP_ORD(node)),                                        \
        .labels = UTIL_CAT(slot_labels_, DT_DEP_ORD(node)),                                        \
        .len = DT_PROP_LEN(node, layers),                                                          \
        .only_while_active = DT_PROP(node, only_while_active),                                     \
        .latch = DT_PROP(node, latch),                                                             \
    },

DT_FOREACH_CHILD(BAR_NODE, SLOT_ARRAYS)

static const struct slot slots[] = {DT_FOREACH_CHILD(BAR_NODE, SLOT_ENTRY)};

#define SLOT_COUNT ARRAY_SIZE(slots)

/* Warn at boot if the configured slots can need more than the bar holds.
   A latch adds " lock", so use two spare characters. */
static void slots_init(void) {
    size_t worst = 0;

    for (size_t i = 0; i < SLOT_COUNT; i++) {
        size_t longest = 0;

        for (int j = 0; j < slots[i].len; j++) {
            size_t len = strlen(slots[i].labels[j]);

            if (len > longest) {
                longest = len;
            }
        }
        worst += (i ? 1 : 0) + longest;
    }
    if (worst + 2 > BAR_CHARS) {
        LOG_WRN("term-screen bar: slots can need %u characters; %u fit, so the end may clip",
                (unsigned)worst + 2, (unsigned)BAR_CHARS);
    }
}

#else /* no bar node: one slot per layer */

#define SLOT_COUNT ZMK_KEYMAP_LAYERS_LEN
#define LABEL_MIN 3

static uint8_t auto_layers[SLOT_COUNT];
static char auto_text[SLOT_COUNT][LABEL_MAX + 1];
static const char *auto_labels[SLOT_COUNT];
static struct slot slots[SLOT_COUNT];

/* The layer's name lowercased, or its number when it has none. */
static void layer_word(int layer, char *dst, size_t size) {
    const char *name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(layer));
    size_t n = 0;

    if (name == NULL || name[0] == '\0') {
        snprintf(dst, size, "%d", layer);
        return;
    }
    for (; n < size - 1 && name[n] != '\0'; n++) {
        dst[n] = (char)tolower((unsigned char)name[n]);
    }
    dst[n] = '\0';
}

/* Do two words start the same way over their first n letters? (A shorter
   word counts as its whole self: "nav" and "navi" differ at 4.) */
static bool same_start(const char *a, const char *b, size_t n) { return strncmp(a, b, n) == 0; }

static void slots_init(void) {
    char words[SLOT_COUNT][LABEL_MAX + 1];
    int used = 0;

    for (int i = 0; i < SLOT_COUNT; i++) {
        layer_word(i, words[i], sizeof(words[i]));
    }
    for (int i = 0; i < SLOT_COUNT; i++) {
        size_t n = LABEL_MIN;
        int width;

        bool unique = false;

        /* Shortest start that no other layer's name shares. */
        for (; n <= LABEL_MAX && !unique; n++) {
            unique = true;
            for (int j = 0; j < SLOT_COUNT && unique; j++) {
                unique = j == i || !same_start(words[i], words[j], n);
            }
        }
        n--;
        if (unique) {
            strncpy(auto_text[i], words[i], n);
            auto_text[i][MIN(n, strlen(words[i]))] = '\0';
        } else {
            /* Same first 6 letters as another layer ("Gaming", "Gaming2"): use its number. */
            snprintf(auto_text[i], sizeof(auto_text[i]), "%d", i);
        }

        auto_layers[i] = i;
        auto_labels[i] = auto_text[i];
        slots[i] = (struct slot){.layers = &auto_layers[i], .labels = &auto_labels[i], .len = 1};

        /* Shown all the time while it fits, with room for the `*`. */
        width = (used > 0 ? 1 : 0) + (int)strlen(auto_text[i]);
        if (i == 0 || used + width + 1 <= BAR_CHARS) {
            used += width;
        } else {
            slots[i].only_while_active = true;
        }
    }
}

#endif

struct tmux_bar_state {
    /* badge */
    char badge[8];
    bool badge_ok;
    /* layer list */
    char text[SLOT_COUNT][SLOT_TEXT];
    uint8_t color[SLOT_COUNT]; /* enum slot_color */
};

enum slot_color { SLOT_GRAY, SLOT_LOWER, SLOT_HIGHEST, SLOT_LATCHED };

static lv_obj_t *badge_bg, *badge_text, *layer_text;

static bool layer_active(uint8_t index) {
    return zmk_keymap_layer_active(zmk_keymap_layer_index_to_id(index));
}

bool ts_bar_latched(uint8_t layer) {
    if (!layer_active(layer) || ts_halves_key_held()) {
        return false;
    }
    for (size_t i = 0; i < SLOT_COUNT; i++) {
        for (int j = 0; slots[i].latch && j < slots[i].len; j++) {
            if (slots[i].layers[j] == layer) {
                return true;
            }
        }
    }
    return false;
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
    bool first = true;

    for (size_t i = 0; i < SLOT_COUNT; i++) {
        const struct slot *s = &slots[i];
        const char *label = s->labels[s->len - 1];
        bool active = false, top = false, base = false, latched = false;

        for (int j = s->len - 1; j >= 0; j--) {
            if (layer_active(s->layers[j])) {
                active = true;
                label = s->labels[j]; /* ends on the first active one */
                latched = s->latch && ts_bar_latched(s->layers[j]);
            }
            top |= s->layers[j] == highest;
            base |= s->layers[j] == 0;
        }
        top &= !offline;
        latched &= !offline;
        if (s->only_while_active && !active) {
            state->text[i][0] = '\0';
            continue;
        }
        snprintf(state->text[i], SLOT_TEXT, "%s%s%s", first ? "" : " ", label,
                 latched ? " " TS_GLYPH_LOCK : top ? "*" : "");
        first = false;
        state->color[i] = latched                               ? SLOT_LATCHED
                          : top                                 ? SLOT_HIGHEST
                          : (!offline && active && lower && !base) ? SLOT_LOWER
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
        [SLOT_LATCHED] = TS_PEACH,
    };
    static struct tmux_bar_state shown;
    static bool drawn;

    if (drawn && memcmp(&state, &shown, sizeof(state)) == 0) {
        return; /* most key presses change nothing here */
    }
    shown = state;
    drawn = true;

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
ZMK_SUBSCRIPTION(widget_tmux_bar, zmk_position_state_changed);
#if IS_ENABLED(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(widget_tmux_bar, zmk_ble_active_profile_changed);
#endif

#define BAR_MID 219 /* centre of the badge and the layer list */
#define BADGE_X (TS_TEXT_X + 4)
#define BADGE_W 56

void ts_tmux_bar_init(lv_obj_t *screen) {
    /* The bar runs to the bottom edge; its contents stay clear of the corners. */
    ts_rect(screen, 0, 206, 280, 34, TS_CRUST);
    badge_bg = ts_rect(screen, BADGE_X, BAR_MID - 10, BADGE_W, 20, TS_PINK);
    lv_obj_set_style_radius(badge_bg, 3, LV_PART_MAIN);

    badge_text =
        ts_text_box(screen, BADGE_X, BADGE_W, BAR_MID, &meslo_bold_18, LV_TEXT_ALIGN_CENTER);
    ts_run(badge_text, "", TS_BASE);

    slots_init();
    layer_text = ts_text(screen, BADGE_X + BADGE_W + 10, BAR_MID, &meslo_12);
    for (int i = 0; i < SLOT_COUNT; i++) {
        ts_run(layer_text, "", TS_OVERLAY0);
    }

    widget_tmux_bar_init();
}
