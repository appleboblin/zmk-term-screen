/*
 * term_screen widgets W1-W6 (SPEC §6, §7). PLAN 2.4: static, showing the
 * reference render's state 1; Phase 3 adds live data.
 */
#pragma once

#include <lvgl.h>

void ts_prompt_init(lv_obj_t *screen);    /* W1 */
void ts_layer_box_init(lv_obj_t *screen); /* W2 */
void ts_battery_box_init(lv_obj_t *screen); /* W3 left, W4 right */
void ts_mods_box_init(lv_obj_t *screen);  /* W5 */
void ts_tmux_bar_init(lv_obj_t *screen);  /* W6 */

/* Show `brightness NN%` in the prompt for a moment (PLAN 5.2). Any thread. */
void ts_prompt_show_brightness(uint8_t pct);

/* Is this layer latched: on while no key is held, and marked `latch` in the bar? */
bool ts_bar_latched(uint8_t layer);
