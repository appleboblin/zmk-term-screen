/*
 * &dscr: screen controls for the term_screen dongle (SPEC §8.3, D7, PLAN 5.1).
 *
 * Runs on the central, so in dongle mode it acts on the dongle wherever the
 * key is. Nothing reaches the computer (D7: not F22-F24 keycodes). Every
 * image that compiles the keymap has it; it does nothing unless the
 * term_screen shield is built in (the halves, the nice!nano dongle, and the
 * left half in standalone mode).
 */

#define DT_DRV_COMPAT zmk_behavior_term_screen

#include <zephyr/device.h>
#include <zephyr/logging/log.h>

#include <drivers/behavior.h>
#include <zmk/behavior.h>

#include <dt-bindings/zmk/dscr.h>

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#define SCREEN_CONTROLS                                                                            \
    (IS_ENABLED(CONFIG_SHIELD_TERM_SCREEN) &&                                                      \
     IS_ENABLED(CONFIG_DONGLE_SCREEN_BRIGHTNESS_KEYBOARD_CONTROL))

#if SCREEN_CONTROLS
#include <term_screen/screen.h>
#endif

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
#if SCREEN_CONTROLS
    switch (binding->param1) {
    case DSCR_TOG:
        ts_screen_toggle();
        break;
    case DSCR_DN:
        ts_screen_brightness_step(-1);
        break;
    case DSCR_UP:
        ts_screen_brightness_step(1);
        break;
    default:
        LOG_WRN("&dscr: unknown parameter %u", binding->param1);
        break;
    }
#endif
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_dscr_driver_api = {
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
    .locality = BEHAVIOR_LOCALITY_CENTRAL,
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_dscr_driver_api);

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
