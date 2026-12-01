/*
 * Screen controls for &dscr (SPEC §8.3), implemented in the shield's
 * brightness.c. Only linked when the term_screen shield is built in.
 */
#pragma once

#include <stdint.h>

/* Screen off / on. A screen turned off this way stays off while typing. */
void ts_screen_toggle(void);

/* Brightness one step up (dir > 0) or down (dir < 0). */
void ts_screen_brightness_step(int dir);

/* Current brightness in percent, 0 while the screen is off. */
uint8_t ts_screen_brightness_percent(void);
