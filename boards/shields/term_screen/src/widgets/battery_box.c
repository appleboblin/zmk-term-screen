/* W3/W4 battery panels (SPEC §7.3). Static for PLAN 2.4: left 82 %, right 43 %. */
#include <stdio.h>
#include <string.h>

#include <zephyr/sys/util.h>

#include <term_screen/palette.h>

#include "common.h"
#include "fonts.h"
#include "widgets.h"

#define CELLS 10

struct battery_box {
    struct ts_panel panel;
    lv_obj_t *bar;
    lv_obj_t *pct;
};

static struct battery_box boxes[2];

static lv_color_t level_color(uint8_t pct) {
    if (pct >= 50) {
        return TS_GREEN;
    }
    return pct >= 20 ? TS_YELLOW : TS_RED;
}

static void draw(struct battery_box *box, lv_obj_t *screen, int32_t x, const char *title,
                 uint8_t pct) {
    const int32_t y = 112;
    lv_color_t lvl = level_color(pct);
    int cells = pct > 0 ? MAX(1, pct / 10) : 0;
    char filled[CELLS + 1], empty[CELLS + 1], text[5];

    memset(filled, '#', cells);
    filled[cells] = '\0';
    memset(empty, '-', CELLS - cells);
    empty[CELLS - cells] = '\0';
    snprintf(text, sizeof(text), "%u%%", pct);

    ts_panel_init(&box->panel, screen, x, y, 131, 52, title);
    ts_panel_set_color(&box->panel, TS_SURFACE1, TS_SUBTEXT1);

    box->bar = ts_text(screen, x + 8, y + 21, &meslo_14);
    ts_run(box->bar, "[", lvl);
    ts_run(box->bar, filled, lvl);
    ts_run(box->bar, empty, TS_SURFACE1);
    ts_run(box->bar, "]", lvl);
    ts_text_refresh(box->bar);

    box->pct = ts_text(screen, x + 8, y + 38, &meslo_14);
    ts_run(box->pct, text, pct < 20 ? TS_RED : TS_TEXT);
    ts_text_refresh(box->pct);
}

void ts_battery_box_init(lv_obj_t *screen) {
    draw(&boxes[0], screen, 6, "left", 82);
    draw(&boxes[1], screen, 143, "right", 43);
}
