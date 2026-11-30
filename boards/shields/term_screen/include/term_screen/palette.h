/*
 * Catppuccin Macchiato, pink accent (SPEC §4). Every widget colour comes from
 * here; no raw hex elsewhere (PLAN 2.3).
 *
 * Hex values are the source of truth. LVGL converts them to RGB565 by
 * truncating each channel (lv_color_to_u16), so base, crust, subtext1 and
 * yellow come out one step lower than the rounded values in SPEC §4 and the
 * reference renders (e.g. base 0x2127, not 0x2147). Not visible in practice.
 */
#pragma once

#include <lvgl.h>

/*                                           role (SPEC §4)                       */
#define TS_BASE      lv_color_hex(0x24273a) /* screen, behind panel titles         */
#define TS_CRUST     lv_color_hex(0x181926) /* tmux bar                            */
#define TS_TEXT      lv_color_hex(0xcad3f5) /* values, `status`, `brightness NN%`  */
#define TS_SUBTEXT1  lv_color_hex(0xb8c0e0) /* inactive panel titles               */
#define TS_SUBTEXT0  lv_color_hex(0xa5adcb) /* prompt `@`                          */
#define TS_OVERLAY0  lv_color_hex(0x6e738d) /* inactive mods and layers            */
#define TS_SURFACE1  lv_color_hex(0x494d64) /* inactive borders, empty bar cells   */
#define TS_PINK      lv_color_hex(0xf5bde6) /* accent: user/host, layer, badge     */
#define TS_ROSEWATER lv_color_hex(0xf4dbd6) /* cursor                              */
#define TS_BLUE      lv_color_hex(0x8aadf4) /* path `~`                            */
#define TS_GREEN     lv_color_hex(0xa6da95) /* `❯` ok, battery >= 50 %             */
#define TS_YELLOW    lv_color_hex(0xeed49f) /* battery 20-49 %                     */
#define TS_RED       lv_color_hex(0xed8796) /* error, < 20 %, disconnected, OFFLINE */
#define TS_PEACH     lv_color_hex(0xf5a97f) /* sticky: caps word, latched NUMPAD   */
