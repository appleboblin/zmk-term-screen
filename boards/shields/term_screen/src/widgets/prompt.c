/*
 * W1 prompt (SPEC §7.1, §8.2): `[user][@][host] ~ ❯ status█`.
 *
 * - host: TERM_SCREEN_PROMPT_HOST, or ZMK_KEYBOARD_NAME lowercased with
 *   spaces -> '-'; hidden with TERM_SCREEN_PROMPT_SHOW_HOST=n.
 * - user: TERM_SCREEN_PROMPT_USER (default empty); `@` only with both.
 * - user + host over 16 characters is cut with `…` (the build warns, see
 *   CMakeLists.txt).
 * - `❯` green while both halves are connected, red otherwise (PLAN 3.6).
 * - Cursor blinks 500 ms on / 500 ms off, paused while the screen is off.
 *
 * Brightness feedback (`brightness NN%`, PLAN 5.2) and caps word (PLAN 4.3)
 * come later.
 */
#include <zephyr/kernel.h>

#include <ctype.h>
#include <string.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>

#include <term_screen/palette.h>

#include "../brightness.h"
#include "../halves.h"
#include "common.h"
#include "fonts.h"
#include "widgets.h"

#define NAME_MAX 16 /* user + host, characters (SPEC §7.1) */
#define ELLIPSIS "\xE2\x80\xA6" /* … U+2026 */
#define BLINK_MS 500

/* Spans of the prompt, in order. */
enum { P_USER, P_AT, P_HOST, P_GAP, P_PATH, P_SPACE, P_ARROW, P_CMD, P_CURSOR, P_COUNT };

static lv_obj_t *prompt;
static bool cursor_shown = true;

/* Copy at most n characters of src, then … if it was longer. */
static void cut(char *dst, size_t size, const char *src, size_t n) {
    size_t len = strlen(src);

    if (len <= n) {
        strncpy(dst, src, size - 1);
        dst[size - 1] = '\0';
        return;
    }
    n = MIN(n - 1, size - sizeof(ELLIPSIS)); /* the … takes one character */
    memcpy(dst, src, n);
    memcpy(dst + n, ELLIPSIS, sizeof(ELLIPSIS));
}

static void host_name(char *dst, size_t size) {
    const char *src = CONFIG_TERM_SCREEN_PROMPT_HOST;
    size_t i;

    if (!IS_ENABLED(CONFIG_TERM_SCREEN_PROMPT_SHOW_HOST)) {
        dst[0] = '\0';
        return;
    }
    if (src[0] != '\0') {
        strncpy(dst, src, size - 1);
        dst[size - 1] = '\0';
        return;
    }
    src = CONFIG_ZMK_KEYBOARD_NAME;
    for (i = 0; i < size - 1 && src[i] != '\0'; i++) {
        dst[i] = src[i] == ' ' ? '-' : (char)tolower((unsigned char)src[i]);
    }
    dst[i] = '\0';
}

static void set_span(int index, const char *str, lv_color_t color) {
    lv_span_t *span = lv_spangroup_get_child(prompt, index);

    lv_span_set_text(span, str);
    lv_style_set_text_color(lv_span_get_style(span), color);
}

static void blink_cb(lv_timer_t *timer) {
    ARG_UNUSED(timer);

    if (!brightness_screen_is_on()) {
        return; /* paused; resumes where it was */
    }
    cursor_shown = !cursor_shown;
    lv_style_set_text_color(lv_span_get_style(lv_spangroup_get_child(prompt, P_CURSOR)),
                            cursor_shown ? TS_ROSEWATER : TS_BASE);
    ts_text_refresh(prompt);
}

/* --- ❯ colour from the halves' connection (PLAN 3.6) --- */

struct prompt_state {
    bool connected; /* both halves */
};

static struct prompt_state get_state(const zmk_event_t *eh) {
    ts_halves_apply(eh);
    return (struct prompt_state){.connected = ts_halves_connected_count() == TS_HALVES};
}

static void update_cb(struct prompt_state state) {
    lv_style_set_text_color(lv_span_get_style(lv_spangroup_get_child(prompt, P_ARROW)),
                            state.connected ? TS_GREEN : TS_RED);
    ts_text_refresh(prompt);
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_prompt, struct prompt_state, update_cb, get_state)
ZMK_SUBSCRIPTION(widget_prompt, zmk_peripheral_battery_state_changed);

void ts_prompt_init(lv_obj_t *screen) {
    /* Room for 16 characters, a 3-byte …, and NUL. */
    char user[NAME_MAX + 4], host[NAME_MAX + 4], full_host[64];
    size_t user_len;

    cut(user, sizeof(user), CONFIG_TERM_SCREEN_PROMPT_USER, NAME_MAX);
    user_len = strlen(CONFIG_TERM_SCREEN_PROMPT_USER);
    host_name(full_host, sizeof(full_host));
    if (user_len >= NAME_MAX) {
        host[0] = '\0'; /* the user alone fills the 16 characters */
    } else {
        cut(host, sizeof(host), full_host, NAME_MAX - user_len);
    }

    prompt = ts_text(screen, 20, 13, &meslo_14);
    for (int i = 0; i < P_COUNT; i++) {
        ts_run(prompt, "", TS_TEXT);
    }
    set_span(P_USER, user, TS_PINK);
    set_span(P_AT, (user[0] != '\0' && host[0] != '\0') ? "@" : "", TS_SUBTEXT0);
    set_span(P_HOST, host, TS_PINK);
    set_span(P_GAP, (user[0] != '\0' || host[0] != '\0') ? " " : "", TS_TEXT);
    set_span(P_PATH, "~", TS_BLUE);
    set_span(P_SPACE, " ", TS_TEXT);
    set_span(P_ARROW, TS_GLYPH_PROMPT, TS_RED);
    set_span(P_CMD, " status", TS_TEXT);
    set_span(P_CURSOR, TS_GLYPH_CURSOR, TS_ROSEWATER);
    ts_text_refresh(prompt);

    lv_timer_create(blink_cb, BLINK_MS, NULL);
    widget_prompt_init();
}
