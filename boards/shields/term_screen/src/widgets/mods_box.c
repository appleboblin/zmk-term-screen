/* W5 mods panel (SPEC §7.4). Static for PLAN 2.4: SFT active. */
#include <term_screen/palette.h>

#include "common.h"
#include "fonts.h"
#include "widgets.h"

static struct ts_panel panel;

void ts_mods_box_init(lv_obj_t *screen) {
    lv_obj_t *mods;

    ts_panel_init(&panel, screen, 6, 174, 268, 30, "mods");
    ts_panel_set_color(&panel, TS_SURFACE1, TS_SUBTEXT1);

    mods = ts_text(screen, 14, 190, &meslo_14);
    ts_run(mods, "SFT", TS_PINK);
    ts_run(mods, " ctl alt gui", TS_OVERLAY0);
    ts_text_refresh(mods);
}
