/*
 * term_screen status screen: places W1-W6 (SPEC §6).
 */
#include <term_screen/palette.h>

#include "custom_status_screen.h"
#include "widgets/widgets.h"

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);

    lv_obj_set_style_bg_color(screen, TS_BASE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    ts_prompt_init(screen);
    ts_layer_box_init(screen);
    ts_battery_box_init(screen);
    ts_mods_box_init(screen);
    ts_tmux_bar_init(screen);

    return screen;
}
