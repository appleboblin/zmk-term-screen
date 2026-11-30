/*
 * What the dongle knows about the two halves (SPEC §7.3, §8.2).
 *
 * ZMK raises no connect/disconnect event on the central, so connection comes
 * from peripheral battery events (owner decision, Nov 30): ZMK sends level 0
 * for a half's slot when it disconnects, and its real level once connected
 * and read. A half reporting a true 0 % counts as disconnected.
 *
 * Widgets call ts_halves_apply(eh) at the start of their get_state function,
 * so the state is current whatever order ZMK runs the listeners in. Applying
 * the same event twice is harmless.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <zmk/event_manager.h>

#ifdef CONFIG_ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS
#define TS_HALVES CONFIG_ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS
#else
#define TS_HALVES 2 /* simulator: no split, halves faked by sim_stubs.c */
#endif

/* Update from a ZMK event if it concerns the halves; NULL is ignored. */
void ts_halves_apply(const zmk_event_t *eh);

/* Battery level of a split slot, 0 when disconnected or unknown. */
uint8_t ts_halves_level(uint8_t source);

bool ts_halves_connected(uint8_t source);

/* Number of connected halves, 0..TS_HALVES. */
uint8_t ts_halves_connected_count(void);
