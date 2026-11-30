/*
 * Copyright (c) 2024 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <stdbool.h>

/**
 * @brief Wake the screen when a peripheral reconnects
 * Called by battery widget when it detects a peripheral reconnection
 */
void brightness_wake_screen_on_reconnect(void);

/**
 * @brief Whether the screen is on (not turned off by idle or the toggle key).
 * Used to pause animations such as the prompt cursor while the screen is off.
 */
bool brightness_screen_is_on(void);
