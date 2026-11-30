/* W6 tmux bar (SPEC §7.5). Static for PLAN 2.4: usb badge, `gph* nr nav fn`. */
#include <term_screen/palette.h>

#include "common.h"
#include "fonts.h"
#include "widgets.h"

void ts_tmux_bar_init(lv_obj_t *screen) {
    lv_obj_t *badge, *layers;

    ts_rect(screen, 0, 216, 280, 24, TS_CRUST);
    ts_rect(screen, 0, 216, 56, 24, TS_PINK);

    /* Badge text centred at x = 32 (SPEC §6 W6a). */
    badge = ts_text_box(screen, 0, 64, 228, &meslo_bold_12, LV_TEXT_ALIGN_CENTER);
    ts_run(badge, "usb", TS_BASE);
    ts_text_refresh(badge);

    layers = ts_text(screen, 64, 228, &meslo_12);
    ts_run(layers, "gph*", TS_PINK);
    ts_run(layers, " nr nav fn", TS_OVERLAY0);
    ts_text_refresh(layers);
}
