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
 * - Caps word (SPEC §7.1, §8.5, PLAN 4.3): the line is uppercase and peach,
 *   except `❯` (keeps its colour) and `█`.
 *
 * - Brightness feedback (SPEC §7.1, §8.3, PLAN 5.2): after &dscr steps the
 *   brightness, `status` reads `brightness NN%` for 1.5 s, or `bri NN%` when
 *   the whole line would pass 30 characters. brightness.c calls
 *   ts_prompt_show_brightness() from the event thread; the text changes on
 *   ZMK's display work queue, like the widget listeners' updates.
 *
 * SPEC D9: ZMK raises no event for caps word, so this reads the private
 * `struct behavior_caps_word_data { bool active; }` of every caps word
 * instance (ZMK 4de3133, app/src/behaviors/behavior_caps_word.c). Re-check
 * that struct whenever zmk-config moves its ZMK pin, and switch to an event
 * if upstream adds one. It is read in the display callback, after ZMK has
 * handled the key, as the mods row does with the HID report (PLAN 3.5).
 */
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/events/position_state_changed.h>

#include <term_screen/palette.h>

#include "../brightness.h"
#include "../halves.h"
#include "common.h"
#include "fonts.h"
#include "widgets.h"

#define PROMPT_NAME_MAX 16 /* user + host, characters (SPEC §7.1) */
#define ELLIPSIS "\xE2\x80\xA6" /* … U+2026 */
#define PROMPT_BYTES_MAX (PROMPT_NAME_MAX * 4 + sizeof(ELLIPSIS)) /* UTF-8 worst case */
#define BLINK_MS 500

/* Spans of the prompt, in order. */
enum { P_USER, P_AT, P_HOST, P_GAP, P_PATH, P_SPACE, P_ARROW, P_CMD, P_CURSOR, P_COUNT };

static lv_obj_t *prompt;
static bool cursor_shown = true;
static bool caps_shown;

#define PROMPT_LINE_MAX 30  /* characters, SPEC §5 width budget */
#define FEEDBACK_MS 1500
static size_t prefix_len;   /* characters before the command: "user@host ~ ❯" */
static atomic_t feedback_pct = ATOMIC_INIT(-1); /* -1: no feedback showing */

static void show_cmd(void);

/* The line's text and colour, normal and in caps word, set up once. */
#define TEXT_MAX PROMPT_BYTES_MAX
static char normal_text[P_COUNT][TEXT_MAX], caps_text[P_COUNT][TEXT_MAX];
static lv_color_t normal_color[P_COUNT];

/* --- caps word (SPEC D9) --- */

struct caps_word_data_d9 { /* = struct behavior_caps_word_data, ZMK 4de3133 */
    bool active;
};

#define CAPS_WORD_DEV(node) DEVICE_DT_GET(node),
static const struct device *const caps_words[] = {
    DT_FOREACH_STATUS_OKAY(zmk_behavior_caps_word, CAPS_WORD_DEV)};

static bool caps_word_active(void) {
    for (size_t i = 0; i < ARRAY_SIZE(caps_words); i++) {
        if (((const struct caps_word_data_d9 *)caps_words[i]->data)->active) {
            return true;
        }
    }
    return false;
}

/* Characters in a UTF-8 string (… and ❯ count as one). */
static size_t chars(const char *s) {
    size_t n = 0;

    for (; *s != '\0'; s++) {
        n += ((*s & 0xC0) != 0x80);
    }
    return n;
}

static void upper(char *dst, const char *src) {
    size_t i;

    for (i = 0; i < TEXT_MAX - 1 && src[i] != '\0'; i++) {
        dst[i] = (char)toupper((unsigned char)src[i]); /* leaves … and ❯ bytes alone */
    }
    dst[i] = '\0';
}

/* Bytes in the UTF-8 character starting with c (1 for an invalid lead). */
static size_t utf8_char_bytes(unsigned char c) {
    if ((c & 0x80) == 0) {
        return 1;
    }
    if ((c & 0xE0) == 0xC0) {
        return 2;
    }
    if ((c & 0xF0) == 0xE0) {
        return 3;
    }
    if ((c & 0xF8) == 0xF0) {
        return 4;
    }
    return 1;
}

/* Copy at most n characters of src, then … if it was longer. */
static void cut(char *dst, size_t size, const char *src, size_t n) {
    size_t count = chars(src);
    size_t keep, bytes = 0, seen = 0;

    if (count <= n) {
        strncpy(dst, src, size - 1);
        dst[size - 1] = '\0';
        return;
    }

    keep = n > 0 ? n - 1 : 0; /* the … takes one character */
    while (src[bytes] != '\0' && seen < keep) {
        size_t step = utf8_char_bytes((unsigned char)src[bytes]);

        if (bytes + step + sizeof(ELLIPSIS) > size) {
            break;
        }
        bytes += step;
        seen++;
    }
    memcpy(dst, src, bytes);
    memcpy(dst + bytes, ELLIPSIS, sizeof(ELLIPSIS));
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
    static int shown_connected = -1, shown_caps = -1;
    bool caps = caps_word_active();

    if (state.connected == shown_connected && caps == shown_caps) {
        return; /* most key presses change nothing here */
    }
    if (caps != shown_caps) {
        for (int i = 0; i < P_COUNT; i++) {
            if (i == P_ARROW || i == P_CURSOR || i == P_CMD) {
                continue; /* arrow and cursor keep their colours; show_cmd() below */
            }
            set_span(i, caps ? caps_text[i] : normal_text[i], caps ? TS_PEACH : normal_color[i]);
        }
        caps_shown = caps;
        show_cmd();
    }
    shown_connected = state.connected;
    shown_caps = caps;
    lv_style_set_text_color(lv_span_get_style(lv_spangroup_get_child(prompt, P_ARROW)),
                            state.connected ? TS_GREEN : TS_RED);
    ts_text_refresh(prompt);
}

/* --- brightness feedback (PLAN 5.2) --- */

/* The command span: `status`, or the brightness for a moment; caps word
   makes it uppercase and peach. Display thread only. */
static void show_cmd(void) {
    char text[TEXT_MAX], caps[TEXT_MAX];
    atomic_val_t pct = atomic_get(&feedback_pct);

    if (pct < 0) {
        strncpy(text, normal_text[P_CMD], sizeof(text) - 1);
        text[sizeof(text) - 1] = '\0';
    } else {
        snprintf(text, sizeof(text), " brightness %d%%", (int)pct);
        if (prefix_len + chars(text) + 1 > PROMPT_LINE_MAX) { /* + 1: the cursor */
            snprintf(text, sizeof(text), " bri %d%%", (int)pct);
        }
    }
    if (caps_shown) {
        upper(caps, text);
        set_span(P_CMD, caps, TS_PEACH);
    } else {
        set_span(P_CMD, text, normal_color[P_CMD]);
    }
    ts_text_refresh(prompt);
}

static void feedback_show_cb(struct k_work *work) { show_cmd(); }
static K_WORK_DEFINE(feedback_show, feedback_show_cb);

static void feedback_end_cb(struct k_work *work) {
    atomic_set(&feedback_pct, -1);
    show_cmd();
}
static K_WORK_DELAYABLE_DEFINE(feedback_end, feedback_end_cb);

void ts_prompt_show_brightness(uint8_t pct) {
    atomic_set(&feedback_pct, pct);
    k_work_submit_to_queue(zmk_display_work_q(), &feedback_show);
    k_work_reschedule_for_queue(zmk_display_work_q(), &feedback_end, K_MSEC(FEEDBACK_MS));
}

ZMK_DISPLAY_WIDGET_LISTENER(widget_prompt, struct prompt_state, update_cb, get_state)
ZMK_SUBSCRIPTION(widget_prompt, zmk_peripheral_battery_state_changed);
/* Caps word turns on with a key press and off on a key press or keycode. */
ZMK_SUBSCRIPTION(widget_prompt, zmk_position_state_changed);
ZMK_SUBSCRIPTION(widget_prompt, zmk_keycode_state_changed);

void ts_prompt_init(lv_obj_t *screen) {
    /* Room for 16 characters, a 3-byte … and NUL, even at 4 bytes each. */
    char user[PROMPT_BYTES_MAX], host[PROMPT_BYTES_MAX], full_host[PROMPT_BYTES_MAX];
    size_t user_len;

    cut(user, sizeof(user), CONFIG_TERM_SCREEN_PROMPT_USER, PROMPT_NAME_MAX);
    user_len = chars(CONFIG_TERM_SCREEN_PROMPT_USER);
    host_name(full_host, sizeof(full_host));
    if (user_len >= PROMPT_NAME_MAX) {
        host[0] = '\0'; /* the user alone fills the 16 characters */
    } else {
        cut(host, sizeof(host), full_host, PROMPT_NAME_MAX - user_len);
    }

    prompt = ts_text(screen, TS_TEXT_X, 20, &meslo_14);
    for (int i = 0; i < P_COUNT; i++) {
        ts_run(prompt, "", TS_TEXT);
    }
    {
        const struct {
            const char *text;
            lv_color_t color;
        } parts[P_COUNT] = {
            [P_USER] = {user, TS_PINK},
            [P_AT] = {(user[0] != '\0' && host[0] != '\0') ? "@" : "", TS_SUBTEXT0},
            [P_HOST] = {host, TS_PINK},
            [P_GAP] = {(user[0] != '\0' || host[0] != '\0') ? " " : "", TS_TEXT},
            [P_PATH] = {"~", TS_BLUE},
            [P_SPACE] = {" ", TS_TEXT},
            [P_ARROW] = {TS_GLYPH_PROMPT, TS_RED},
            [P_CMD] = {" status", TS_TEXT},
            [P_CURSOR] = {TS_GLYPH_CURSOR, TS_ROSEWATER},
        };

        for (int i = 0; i < P_COUNT; i++) {
            strncpy(normal_text[i], parts[i].text, TEXT_MAX - 1);
            upper(caps_text[i], parts[i].text);
            normal_color[i] = parts[i].color;
            set_span(i, normal_text[i], normal_color[i]);
            if (i < P_CMD) {
                prefix_len += chars(normal_text[i]);
            }
        }
    }
    ts_text_refresh(prompt);

    lv_timer_create(blink_cb, BLINK_MS, NULL);
    widget_prompt_init();
}
