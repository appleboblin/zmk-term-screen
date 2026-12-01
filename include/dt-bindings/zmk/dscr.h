/*
 * &dscr parameters: screen controls for the term_screen dongle
 * (zmk-config docs/term-screen/SPEC.md §8.3).
 */
#pragma once

#define DSCR_TOG 0 /* screen off / on; a manual off isn't undone by typing */
#define DSCR_DN 1  /* brightness down one step */
#define DSCR_UP 2  /* brightness up one step */
