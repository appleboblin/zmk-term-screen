/* W2 layer panel (SPEC §7.2). Static for PLAN 2.4: GRAPHITE, normal state. */
#include <term_screen/palette.h>

#include "common.h"
#include "fonts.h"
#include "widgets.h"

static struct ts_panel panel;

void ts_layer_box_init(lv_obj_t *screen) {
    lv_obj_t *name;

    ts_panel_init(&panel, screen, 6, 32, 268, 70, "layer");
    ts_panel_set_color(&panel, TS_PINK, TS_PINK);

    /* Centred on x = 140 (SPEC §6: panel 6..274). */
    name = ts_text_box(screen, 6, 268, 67, &meslo_40, LV_TEXT_ALIGN_CENTER);
    ts_run(name, "GRAPHITE", TS_PINK);
    ts_text_refresh(name);
}
