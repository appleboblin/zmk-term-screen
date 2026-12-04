/*
 * Drawing helpers shared by the term_screen widgets (SPEC §6, §7).
 */
#pragma once

#include <lvgl.h>

/* UTF-8 for the non-ASCII glyphs in the generated fonts (SPEC §5). */
#define TS_GLYPH_PROMPT "\xE2\x9D\xAF" /* ❯ U+276F */
#define TS_GLYPH_CURSOR "\xE2\x96\x88" /* █ U+2588 */
#define TS_GLYPH_DOT    "\xC2\xB7"     /* · U+00B7 */
#define TS_GLYPH_VBAR   "\xE2\x94\x82" /* │ U+2502 */
#define TS_GLYPH_LOCK   "\xEF\x80\xA3" /* nf-fa-lock U+F023 */

/*
 * A one-line text object made of coloured runs (an LVGL spangroup).
 * Placed like the reference renders: x is the left edge of the first glyph,
 * y_mid the vertical centre of the capitals.
 */
lv_obj_t *ts_text(lv_obj_t *parent, int32_t x, int32_t y_mid, const lv_font_t *font);

/*
 * Same, but in a box [x, x + w) with the text aligned in it
 * (LV_TEXT_ALIGN_CENTER or LV_TEXT_ALIGN_RIGHT).
 */
lv_obj_t *ts_text_box(lv_obj_t *parent, int32_t x, int32_t w, int32_t y_mid, const lv_font_t *font,
                      lv_text_align_t align);

/* Append a coloured run to a ts_text object. The text is copied. */
lv_span_t *ts_run(lv_obj_t *text, const char *str, lv_color_t color);

/* Apply changes made to runs after creation. */
void ts_text_refresh(lv_obj_t *text);

/* A filled rectangle with no border. */
lv_obj_t *ts_rect(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t color);

/*
 * The panel's corners are rounded by about 41 px (SPEC §3), so text in the top
 * and bottom rows starts at TS_TEXT_X, which also lines up with panel titles.
 */
#define TS_PANEL_X 10
#define TS_PANEL_W 260
#define TS_TEXT_X (TS_PANEL_X + 12)

/*
 * A bordered panel (1 px border, 3 px radius) with its title on the top
 * border at x + 12, on a base-coloured patch (SPEC §6). The title is a
 * child of `parent`, so it isn't clipped by the panel.
 */
struct ts_panel {
    lv_obj_t *box;
    lv_obj_t *title;
};

void ts_panel_init(struct ts_panel *panel, lv_obj_t *parent, int32_t x, int32_t y, int32_t w,
                   int32_t h, const char *title);
void ts_panel_set_color(struct ts_panel *panel, lv_color_t border, lv_color_t title);
