#include <string.h>

#include <term_screen/palette.h>

#include "common.h"
#include "fonts.h"

/*
 * Distance from the top of a line box to the centre of the capitals, rounded
 * like the reference renders. Fonts without 'H' (the bold badge font, SPEC §5)
 * use '0', which has the same height in Meslo.
 */
static int32_t cap_mid_offset(const lv_font_t *font) {
    lv_font_glyph_dsc_t g;
    int32_t ascent = font->line_height - font->base_line;
    int32_t cap = 0;

    if (lv_font_get_glyph_dsc(font, &g, 'H', 0) || lv_font_get_glyph_dsc(font, &g, '0', 0)) {
        cap = g.box_h + g.ofs_y;
    }
    return ascent - cap / 2;
}

static lv_obj_t *new_text(lv_obj_t *parent, const lv_font_t *font) {
    lv_obj_t *text = lv_spangroup_create(parent);

    lv_obj_remove_style_all(text);
    lv_obj_set_style_text_font(text, font, LV_PART_MAIN);
    lv_obj_remove_flag(text, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return text;
}

lv_obj_t *ts_text(lv_obj_t *parent, int32_t x, int32_t y_mid, const lv_font_t *font) {
    lv_obj_t *text = new_text(parent, font);

    lv_spangroup_set_mode(text, LV_SPAN_MODE_EXPAND);
    lv_obj_set_pos(text, x, y_mid - cap_mid_offset(font));
    return text;
}

lv_obj_t *ts_text_box(lv_obj_t *parent, int32_t x, int32_t w, int32_t y_mid, const lv_font_t *font,
                      lv_text_align_t align) {
    lv_obj_t *text = new_text(parent, font);

    lv_spangroup_set_mode(text, LV_SPAN_MODE_FIXED);
    lv_spangroup_set_align(text, align);
    lv_obj_set_size(text, w, font->line_height);
    lv_obj_set_pos(text, x, y_mid - cap_mid_offset(font));
    return text;
}

lv_span_t *ts_run(lv_obj_t *text, const char *str, lv_color_t color) {
    lv_span_t *span = lv_spangroup_new_span(text);

    lv_span_set_text(span, str);
    lv_style_set_text_color(lv_span_get_style(span), color);
    return span;
}

void ts_text_refresh(lv_obj_t *text) { lv_spangroup_refr_mode(text); }

lv_obj_t *ts_rect(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h, lv_color_t color) {
    lv_obj_t *rect = lv_obj_create(parent);

    lv_obj_remove_style_all(rect);
    lv_obj_remove_flag(rect, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(rect, x, y);
    lv_obj_set_size(rect, w, h);
    lv_obj_set_style_bg_color(rect, color, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(rect, LV_OPA_COVER, LV_PART_MAIN);
    return rect;
}

void ts_panel_init(struct ts_panel *panel, lv_obj_t *parent, int32_t x, int32_t y, int32_t w,
                   int32_t h, const char *title) {
    const lv_font_t *font = &meslo_12;
    int32_t tw = lv_text_get_width(title, strlen(title), font, 0);

    panel->box = lv_obj_create(parent);
    lv_obj_remove_style_all(panel->box);
    lv_obj_remove_flag(panel->box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(panel->box, x, y);
    lv_obj_set_size(panel->box, w, h);
    lv_obj_set_style_radius(panel->box, 3, LV_PART_MAIN);
    lv_obj_set_style_border_width(panel->box, 1, LV_PART_MAIN);
    lv_obj_set_style_border_opa(panel->box, LV_OPA_COVER, LV_PART_MAIN);

    /* Base-coloured patch over the border, 4 px either side of the title. */
    ts_rect(parent, x + 8, y - 6, tw + 9, 13, TS_BASE);
    panel->title = ts_text(parent, x + 12, y, font);
    ts_run(panel->title, title, TS_SUBTEXT1);
}

void ts_panel_set_color(struct ts_panel *panel, lv_color_t border, lv_color_t title) {
    lv_obj_set_style_border_color(panel->box, border, LV_PART_MAIN);
    lv_style_set_text_color(lv_span_get_style(lv_spangroup_get_child(panel->title, 0)), title);
    ts_text_refresh(panel->title);
}
