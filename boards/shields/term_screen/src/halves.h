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
 *
 * Sides (SPEC D8, §7.3, PLAN 4.1): the slot that sends a left-half key
 * press is the left half. A key is a left-half key if it is in the
 * zmk,term-screen node's left-positions, or, without that list, if its
 * centre is left of the middle of the keyboard's physical layout. Slot 0 is
 * left until a key is pressed; nothing is saved.
 *
 * Held keys (SPEC §8.1, PLAN 4.2): one bit per key position and source, set
 * on press and cleared on release, so applying an event twice is harmless
 * (a counter wouldn't be). A half's keys are cleared when it disconnects,
 * since its releases will never arrive.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <zmk/event_manager.h>

#ifdef CONFIG_ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS
#define TS_HALVES CONFIG_ZMK_SPLIT_BLE_CENTRAL_PERIPHERALS
#elif defined(CONFIG_TERM_SCREEN_SIM_PERIPHERALS)
#define TS_HALVES CONFIG_TERM_SCREEN_SIM_PERIPHERALS /* simulator: halves faked by sim_stubs.c */
#else
#define TS_HALVES 2
#endif

/* Update from a ZMK event if it concerns the halves (battery level, or a key
   press that shows which slot is left); NULL is ignored. */
void ts_halves_apply(const zmk_event_t *eh);

/* Battery level of a split slot, 0 when disconnected or unknown. */
uint8_t ts_halves_level(uint8_t source);

bool ts_halves_connected(uint8_t source);

/* True while any key is held, on either half (latched layers, SPEC §8.1). */
bool ts_halves_key_held(void);

/* Slot of the left half (0 until learned) and of the right half. */
uint8_t ts_halves_left_slot(void);
uint8_t ts_halves_right_slot(void);

/* Number of connected halves, 0..TS_HALVES. */
uint8_t ts_halves_connected_count(void);
