#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/led.h>
#include <zephyr/logging/log.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <term_screen/screen.h>
#include "widgets/widgets.h"
#include <math.h>
#include <stdlib.h>

int random0to100()
{
    return rand() % 101; // 0 to 100
}

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if CONFIG_DONGLE_SCREEN_MIN_BRIGHTNESS > CONFIG_DONGLE_SCREEN_MAX_BRIGHTNESS
#error "DONGLE_SCREEN_MIN_BRIGHTNESS must be less than or equal to DONGLE_SCREEN_MAX_BRIGHTNESS!"
#endif

#if CONFIG_DONGLE_SCREEN_DEFAULT_BRIGHTNESS + CONFIG_DONGLE_SCREEN_BRIGHTNESS_MODIFIER < CONFIG_DONGLE_SCREEN_MIN_BRIGHTNESS
#error "DONGLE_SCREEN_DEFAULT_BRIGHTNESS + MODIFIER can't be smaller than MIN brightness value!"
#endif

#if CONFIG_DONGLE_SCREEN_DEFAULT_BRIGHTNESS + CONFIG_DONGLE_SCREEN_BRIGHTNESS_MODIFIER > CONFIG_DONGLE_SCREEN_MAX_BRIGHTNESS
#error "DONGLE_SCREEN_DEFAULT_BRIGHTNESS + MODIFIER can't be greater than MAX brightness value!"
#endif

#if CONFIG_DONGLE_SCREEN_BRIGHTNESS_MODIFIER + CONFIG_DONGLE_SCREEN_MIN_BRIGHTNESS > CONFIG_DONGLE_SCREEN_MAX_BRIGHTNESS
#error "DONGLE_SCREEN_BRIGHTNESS_MODIFIER + DONGLE_SCREEN_MIN_BRIGHTNESS can't be greater than DONGLE_SCREEN_MAX_BRIGHTNESS!"
#endif

#if CONFIG_DONGLE_SCREEN_BRIGHTNESS_MODIFIER + CONFIG_DONGLE_SCREEN_MAX_BRIGHTNESS < CONFIG_DONGLE_SCREEN_MIN_BRIGHTNESS
#error "DONGLE_SCREEN_BRIGHTNESS_MODIFIER + DONGLE_SCREEN_MAX_BRIGHTNESS can't be smaller than DONGLE_SCREEN_MIN_BRIGHTNESS!"
#endif

#if CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT && (CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT_MIN_RAW_VALUE > CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT_MAX_RAW_VALUE)
#error "DONGLE_SCREEN_AMBIENT_LIGHT_MIN_RAW_VALUE can't be greater than DONGLE_SCREEN_AMBIENT_LIGHT_MAX_RAW_VALUE when DONGLE_SCREEN_AMBIENT_LIGHT is activated!"
#endif

#define BRIGHTNESS_STEP 1
#define BRIGHTNESS_DELAY_MS 2
#define BRIGHTNESS_FADE_DURATION_MS 500
#define SCREEN_IDLE_TIMEOUT_MS (CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S * 1000)
#define BRIGHTNESS_CHANGE_THRESHOLD 5

static const struct device *pwm_leds_dev = DEVICE_DT_GET_ONE(pwm_leds);
#define DISP_BL DT_NODE_CHILD_IDX(DT_NODELABEL(disp_bl))

/*
 * Time of the last key or layer event, from k_uptime_get_32(). Written by the
 * key listener and read by the idle thread, so it is an atomic 32-bit value: a
 * 64-bit one takes two accesses on this CPU and could be read half written.
 * The idle thread only needs differences of up to the timeout, and unsigned
 * subtraction stays right when the counter wraps (every 49.7 days).
 */
static atomic_t last_activity = ATOMIC_INIT(0);

static void note_activity(void) { atomic_set(&last_activity, (atomic_val_t)k_uptime_get_32()); }
static uint8_t max_brightness = CONFIG_DONGLE_SCREEN_MAX_BRIGHTNESS;
static uint8_t min_brightness = CONFIG_DONGLE_SCREEN_MIN_BRIGHTNESS;
static int8_t current_brightness = CONFIG_DONGLE_SCREEN_DEFAULT_BRIGHTNESS;

static int8_t brightness_modifier = CONFIG_DONGLE_SCREEN_BRIGHTNESS_MODIFIER;

static bool off_through_modifier = false; // Used to track if the screen was turned off through the brightness modifier

/**
 * @brief Structure to hold brightness calculation results
 */
struct brightness_result
{
    uint8_t adjusted_brightness;  // The adjusted base brightness value
    int8_t adjusted_modifier;     // The adjusted modifier value
    uint8_t effective_brightness; // Final brightness (adjusted_brightness + adjusted_modifier)
    bool was_clamped;             // Whether any clamping occurred
    bool hit_min_limit;           // Whether minimum limit was reached
    bool hit_max_limit;           // Whether maximum limit was reached
};

static uint8_t clamp_brightness(int8_t value)
{
    if (value > max_brightness)
    {
        LOG_WRN("CLAMPED: Screen brightness %d would be over %d", value, max_brightness);
        return max_brightness;
    }
    if (value < min_brightness)
    {
        LOG_WRN("CLAMPED: Screen brightness %d would be under %d", value, min_brightness);
        return min_brightness;
    }
    return value;
}

static void apply_brightness(uint8_t value)
{
    led_set_brightness(pwm_leds_dev, DISP_BL, value);
    LOG_INF("Screen brightness set to %d", value);
}

static int8_t calculate_safe_modifier_change(uint8_t base_brightness, int8_t current_modifier, int8_t desired_change)
{
    int16_t current_effective = base_brightness + current_modifier;
    int16_t desired_effective = current_effective + desired_change;

    // Determine the appropriate boundary based on direction of change
    int16_t boundary = (desired_change > 0) ? max_brightness : min_brightness;

    // Check if the desired change is within bounds
    if ((desired_change > 0 && desired_effective <= boundary) ||
        (desired_change < 0 && desired_effective >= boundary))
    {
        return desired_change; // Full change is safe
    }

    // Calculate maximum safe change toward the boundary
    int16_t safe_change = boundary - current_effective;

    // Ensure we don't return a change in the wrong direction or zero when some change is possible
    if ((desired_change > 0 && safe_change > 0) || (desired_change < 0 && safe_change < 0))
    {
        return (int8_t)safe_change;
    }

    return 0; // No safe change possible
}

/*
 * The change one brightness key makes: to the next multiple of the step up or
 * down (10, 20, … for a step of 10), so the levels stay on round numbers.
 * calculate_safe_modifier_change() then stops it at the minimum or maximum.
 * Adding the step instead went 10 → 1 (the minimum) → 11 → 21 … after going
 * all the way down.
 */
static int8_t snapped_step_change(int16_t effective, bool up)
{
    const int16_t step = CONFIG_DONGLE_SCREEN_BRIGHTNESS_STEP;
    int16_t target = up ? (effective / step + 1) * step : ((effective - 1) / step) * step;

    return (int8_t)(target - effective);
}

static struct brightness_result calculate_brightness_with_bounds(uint8_t base_brightness, int8_t modifier, bool enforce_ambient_constraints)
{
    struct brightness_result result = {0};

    // Start with clamped base brightness
    result.adjusted_brightness = clamp_brightness(base_brightness);
    result.adjusted_modifier = modifier;

    // Handle ambient light constraints by adjusting base brightness
    if (enforce_ambient_constraints)
    {
#if CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT
        int16_t effective = result.adjusted_brightness + result.adjusted_modifier;
        if (effective <= min_brightness)
        {
            // Need to increase base brightness to meet minimum
            uint8_t needed_increase = min_brightness - effective + 1; // +1 to get above minimum
            uint8_t old_brightness = result.adjusted_brightness;

            result.adjusted_brightness = clamp_brightness(result.adjusted_brightness + needed_increase);
            result.was_clamped = true;
            result.hit_min_limit = true;

            LOG_DBG("Ambient: brightness (%d) + modifier (%d) = %d below min (%d), adjusted brightness by +%d to %d, resulting in %d",
                    old_brightness, modifier, effective, min_brightness,
                    result.adjusted_brightness - old_brightness, result.adjusted_brightness,
                    result.adjusted_brightness + modifier);
        }
        else if (effective > max_brightness)
        {
            // Need to decrease base brightness to stay within maximum
            uint8_t needed_decrease = effective - max_brightness;
            uint8_t old_brightness = result.adjusted_brightness;

            if (result.adjusted_brightness >= needed_decrease)
            {
                result.adjusted_brightness -= needed_decrease;
            }
            else
            {
                result.adjusted_brightness = min_brightness;
            }

            result.was_clamped = true;
            result.hit_max_limit = true;

            LOG_DBG("Ambient: brightness (%d) + modifier (%d) = %d above max (%d), adjusted brightness by -%d to %d, resulting in %d",
                    old_brightness, modifier, effective, max_brightness,
                    old_brightness - result.adjusted_brightness, result.adjusted_brightness,
                    result.adjusted_brightness + modifier);
        }
#endif
    }

    // Recalculate effective brightness after any ambient adjustments
    result.effective_brightness = clamp_brightness(result.adjusted_brightness + result.adjusted_modifier);

    // Final boundary check
    if (result.effective_brightness <= min_brightness)
    {
        result.hit_min_limit = true;
    }
    if (result.effective_brightness >= max_brightness)
    {
        result.hit_max_limit = true;
    }

    return result;
}

static bool should_screen_turn_off(uint8_t base_brightness, int8_t modifier)
{
    return (base_brightness + modifier) < min_brightness;
}

static bool should_screen_turn_on(uint8_t base_brightness, int8_t modifier)
{
    return (base_brightness + modifier) > min_brightness;
}

// Threaded fade logic
// Contains starting and target brightness levels to be animated
struct fade_request_t
{
    uint8_t from; // Starting brightness level
    uint8_t to;   // Target brightness level
};

#define FADE_QUEUE_SIZE 4

// Message queue used to send fade requests to the fade handler thread.
// It holds up to 4 fade_request_t elements and ensures brightness updates are handled sequentially.
K_MSGQ_DEFINE(fade_msgq, sizeof(struct fade_request_t), FADE_QUEUE_SIZE, 4);

// Cubic ease-in-out function to smooth the interpolation curve.
// Provides a natural "S-curve" animation effect: starts slow, accelerates, then slows again.
// Helps avoid abrupt changes in perceived brightness.
static float ease_in_out(float t)
{
    if (t < 0.5f)
        return 4.0f * t * t * t;
    float f = -2.0f * t + 2.0f;
    return 1.0f - (f * f * f) / 2.0f;
}

// Dedicated thread responsible for handling all fade animations.
// Receives fade requests from the queue and applies brightness changes over time using easing.
void fade_thread(void)
{
    struct fade_request_t req;

    while (1)
    {
        // Wait indefinitely for the next fade request to arrive in the queue
        if (k_msgq_get(&fade_msgq, &req, K_FOREVER) == 0)
        {

            // Skip animation entirely if brightness difference is too small
            if (req.from == req.to || abs(req.to - req.from) <= 1)
            {
                apply_brightness(req.to);
                continue;
            }

            // Calculate brightness difference and use it to determine number of steps
            int diff = abs(req.to - req.from);
            int steps = CLAMP(diff * 2, 6, 32); // More steps for smoother fades over large differences

            // Set total animation time: scale with difference but clamp between 500ms and 1000ms
            int total_duration_ms = CLAMP(diff * 20, 500, 1000); // 20ms per level as baseline
            int delay_us = (total_duration_ms * 1000) / steps;   // Delay between steps in microseconds

            uint8_t last_applied = 255; // Used to prevent redundant LED updates to save performance

            // Interpolate brightness across 'steps' frames using easing
            for (int i = 0; i <= steps; i++)
            {
                float t = (float)i / steps;                                  // Normalized time in [0, 1]
                float eased = ease_in_out(t);                                // Eased time for smoother progression
                float interpolated = req.from + (req.to - req.from) * eased; // Interpolated value
                uint8_t brightness = (uint8_t)(interpolated + 0.5f);         // Rounded to nearest integer

                // Only send update if brightness actually changed
                if (brightness != last_applied)
                {
                    apply_brightness(brightness);
                    last_applied = brightness;
                }

                k_usleep(delay_us); // Sleep before next step to pace the fade
            }

            // safeguard to ensure the target value is set at the end
            if (last_applied != req.to)
            {
                apply_brightness(req.to);
            }
        }
    }
}

// Launch the fade thread with 768 bytes of stack, medium priority (6)
// 512 was too small for logging, math (float, int), small loop, few stack-local variables
// 768 is just a guess, optimization is possible, probably
K_THREAD_DEFINE(fade_tid, 768, fade_thread, NULL, NULL, NULL, 6, 0, 0);

// Function to submit a brightness fade request
// Ensures that only the most recent fade request is applied by purging the queue first for changes in between animations
static void fade_to_brightness(uint8_t from, uint8_t to)
{
    struct fade_request_t req = {.from = from, .to = to};
    k_msgq_purge(&fade_msgq);                // Clear any pending fades to avoid outdated transitions
    k_msgq_put(&fade_msgq, &req, K_NO_WAIT); // Submit the new fade request without blocking
}

void set_screen_brightness(uint8_t value, bool ambient)
{
    struct brightness_result result = calculate_brightness_with_bounds(value, brightness_modifier, ambient);

    uint8_t current_effective = clamp_brightness(current_brightness + brightness_modifier);

    fade_to_brightness(current_effective, result.effective_brightness);
    current_brightness = result.adjusted_brightness;
}

#if CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S > 0 || CONFIG_DONGLE_SCREEN_BRIGHTNESS_KEYBOARD_CONTROL
// --- Brightness logic ---
static bool screen_on = true;
// --- Screen on/off ---

#if CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S > 0
/*
 * Wakes the idle thread (below). A semaphore, not k_wakeup(): a wake that
 * arrives just before the thread starts waiting is kept, not lost, so the
 * screen can't be left on with the thread asleep for good.
 */
static K_SEM_DEFINE(idle_wake, 0, 1);
#endif

static void screen_set_on(bool on)
{
    if (on && !screen_on)
    {
        // Use unified helper to check if we need brightness adjustment
        if (should_screen_turn_off(current_brightness, brightness_modifier))
        {
            struct brightness_result result = calculate_brightness_with_bounds(current_brightness, brightness_modifier, false);
            current_brightness = result.adjusted_brightness;
            LOG_DBG("SCREEN TURN ON: Adjusted brightness to ensure screen can turn on: %d", current_brightness);
        }

        fade_to_brightness(0, clamp_brightness(current_brightness + brightness_modifier));
        screen_on = true;
        off_through_modifier = false; // Reset the flag, because the screen is turned on again
#if CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S > 0
        // The idle countdown starts again from now; the thread sleeps while the screen is off.
        note_activity();
        k_sem_give(&idle_wake);
#endif
        LOG_INF("Screen on (smooth)");
    }
    else if (!on && screen_on)
    {
        fade_to_brightness(clamp_brightness(current_brightness + brightness_modifier), 0);
        screen_on = false;
        LOG_INF("Screen off (smooth)");
    }
    else
    {
        LOG_DBG("Screen state is already %s, no action taken.", on ? "on" : "off");
    }
}

bool brightness_screen_is_on(void) { return screen_on; }

#else

bool brightness_screen_is_on(void) { return true; }

#endif

// --- Idle thread ---

#if CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S > 0

void screen_idle_thread(void)
{
    while (1)
    {
        // Count down only while the screen is on. Once it is off (idle, &dscr, or dimmed
        // to off), sleep until screen_set_on(true) wakes the thread. A screen the user
        // turned off keeps off_through_modifier, so typing doesn't wake it (SPEC §8.3).
        if (screen_on)
        {
            // Read the activity time before the clock, so a key press in between
            // can't make it later than "now" (the subtraction would wrap).
            uint32_t last = (uint32_t)atomic_get(&last_activity);
            uint32_t elapsed = k_uptime_get_32() - last;
            int64_t remaining = (int64_t)SCREEN_IDLE_TIMEOUT_MS - elapsed;

            if (remaining <= 0)
            {
                screen_set_on(false);
                /*
                 * A key press between reading last_activity and here found the
                 * screen still on and did nothing, so check again: if the
                 * clock moved, turn it back on instead of sleeping through it.
                 */
                if ((uint32_t)atomic_get(&last_activity) != last)
                {
                    screen_set_on(true);
                }
                // After turning off, sleep until next activity (key event will wake screen)
                k_sem_take(&idle_wake, K_FOREVER);
            }
            else
            {
                // Sleep exactly as long as needed until timeout or next key event
                k_sem_take(&idle_wake, K_MSEC(remaining));
            }
        }
        else
        {
            // If Screen is off, sleep forever (will be interrupted by key event)
            k_sem_take(&idle_wake, K_FOREVER);
        }
    }
}

K_THREAD_DEFINE(screen_idle_tid, 512, screen_idle_thread, NULL, NULL, NULL, 7, 0, 0);

void brightness_wake_screen_on_reconnect(void)
{
    if (!screen_on && !off_through_modifier)
    {
        LOG_INF("Peripheral reconnected, waking screen");

        screen_set_on(true); // also restarts the idle countdown
    }
    else
    {
        LOG_DBG("Peripheral reconnected but screen already on or turned off by the user");
    }
}

#endif

// --- Brightness control via keyboard ---

#if CONFIG_DONGLE_SCREEN_BRIGHTNESS_KEYBOARD_CONTROL

static void increase_brightness(void)
{
    LOG_DBG("Current brightness: %d, current modifier: %d", current_brightness, brightness_modifier);

    /*
     * Off at the minimum (DSCR_DN one press below it, or DSCR_TOG there): the
     * first press turns it back on at the minimum, so going up retraces going
     * down: off → 1 → 10 → 20 …
     */
    if (!screen_on && !should_screen_turn_on(current_brightness, brightness_modifier))
    {
        LOG_INF("Screen off at the minimum, turning it on there");
        screen_set_on(true);
        return;
    }

    int8_t safe_increase = calculate_safe_modifier_change(current_brightness, brightness_modifier,
                                                           snapped_step_change(current_brightness + brightness_modifier, true));

    if (safe_increase > 0)
    {
        brightness_modifier += safe_increase;
        LOG_DBG("Brightness modifier increased by %d to %d", safe_increase, brightness_modifier);

        if (screen_on)
        {
            set_screen_brightness(current_brightness, false);
        }
        else if (should_screen_turn_on(current_brightness, brightness_modifier))
        {
            // Changing the brightness turns an off screen on at the new level
            LOG_INF("Brightness sufficient to turn screen on");
            screen_set_on(true);
        }
    }
    else
    {
        LOG_DBG("Brightness modifier cannot be increased further (at maximum)");
    }
}

static void decrease_brightness(void)
{
    LOG_DBG("Current brightness: %d, current modifier: %d", current_brightness, brightness_modifier);

    /*
     * calculate_safe_modifier_change() stops at min_brightness, so at the
     * minimum it returns 0 and the off branch below is never reached. Handle
     * the last step here: one more press below the minimum turns the screen
     * off, like DSCR_TOG (SPEC §8.3).
     */
    if (screen_on && !should_screen_turn_on(current_brightness, brightness_modifier))
    {
        LOG_INF("Brightness at the minimum, turning screen off");
        off_through_modifier = true;
        screen_set_on(false);
        return;
    }

    int8_t safe_decrease = calculate_safe_modifier_change(current_brightness, brightness_modifier,
                                                           snapped_step_change(current_brightness + brightness_modifier, false));

    if (safe_decrease < 0)
    {                                         // safe_decrease will be negative for decreases
        brightness_modifier += safe_decrease; // Adding a negative value decreases
        LOG_DBG("Brightness modifier decreased by %d to %d", -safe_decrease, brightness_modifier);

        if (should_screen_turn_off(current_brightness, brightness_modifier))
        {
            // Below the minimum: off, and it stays off until &dscr turns it on again
            LOG_INF("Brightness too low, turning screen off");
            off_through_modifier = true;
            screen_set_on(false);
        }
        else if (screen_on)
        {
            set_screen_brightness(current_brightness, false);
        }
        else
        {
            // Changing the brightness turns an off screen on at the new level
            screen_set_on(true);
        }
    }
    else
    {
        LOG_DBG("Brightness modifier cannot be decreased further (at minimum)");
    }
}

// --- &dscr (SPEC §8.3, PLAN 5.1; include/term_screen/screen.h) ---

void ts_screen_toggle(void)
{
    if (screen_on)
    {
        off_through_modifier = true; // a manual off: typing doesn't wake it
        screen_set_on(false);
    }
    else
    {
        screen_set_on(true);
    }
}

void ts_screen_brightness_step(int dir)
{
    if (dir > 0)
    {
        increase_brightness();
    }
    else if (dir < 0)
    {
        decrease_brightness();
    }
    if (dir != 0 && screen_on)
    {
        ts_prompt_show_brightness(ts_screen_brightness_percent()); // PLAN 5.2
    }
}

uint8_t ts_screen_brightness_percent(void)
{
    return screen_on ? clamp_brightness(current_brightness + brightness_modifier) : 0;
}

#endif // CONFIG_DONGLE_SCREEN_BRIGHTNESS_KEYBOARD_CONTROL

#if CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S > 0 || CONFIG_DONGLE_SCREEN_BRIGHTNESS_KEYBOARD_CONTROL

// --- Key event listener ---

static int key_listener(const zmk_event_t *eh)
{
    /* Screen controls come from &dscr now (PLAN 5.1), not keycodes. */

#if CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S > 0
    note_activity();
    if (!screen_on && !off_through_modifier)
    {
        screen_set_on(true);
        k_sem_give(&idle_wake);
    }
#else
    // Without idle thread: turn on only a screen that wasn't turned off by
    // the user (DSCR_TOG or DSCR_DN), as the idle branch does.
    if (!screen_on && !off_through_modifier)
    {
        screen_set_on(true);
    }
#endif
    return 0;
}

ZMK_LISTENER(screen_idle, key_listener);
ZMK_SUBSCRIPTION(screen_idle, zmk_keycode_state_changed);
ZMK_SUBSCRIPTION(screen_idle, zmk_layer_state_changed);

#endif

#if IS_ENABLED(CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT)

#define AMBIENT_LIGHT_SENSOR_NODE DT_INST(0, avago_apds9960)
static const struct device *ambient_sensor = DEVICE_DT_GET(AMBIENT_LIGHT_SENSOR_NODE);

// Passe diese Werte nach deinen Messungen an!
const int32_t min_sensor = CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT_MIN_RAW_VALUE;
const int32_t max_sensor = CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT_MAX_RAW_VALUE;

static uint8_t ambient_to_brightness(int32_t sensor_value)
{
    if (sensor_value < min_sensor)
    {
        LOG_INF("Ambient sensor reading (%d) below DONGLE_SCREEN_AMBIENT_LIGHT_MIN_RAW_VALUE: (%d) Will set the sensor reading to the minimum configured.", sensor_value, CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT_MIN_RAW_VALUE);
        sensor_value = min_sensor;
    }

    if (sensor_value > max_sensor)
    {
        LOG_INF("Ambient sensor reading (%d) above DONGLE_SCREEN_AMBIENT_LIGHT_MAX_RAW_VALUE: (%d) Will set the sensor reading to the maximum configured.", sensor_value, CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT_MAX_RAW_VALUE);
        sensor_value = max_sensor;
    }

    uint8_t brightness = min_brightness +
                         ((sensor_value - min_sensor) * (max_brightness - min_brightness)) /
                             (max_sensor - min_sensor);
    return clamp_brightness(brightness);
}

static void ambient_light_thread(void)
{
    struct sensor_value val;
    uint8_t last_brightness = 0xFF; // Invalid initial value to force first update

    while (1)
    {

#ifndef CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT_TEST

        if (!device_is_ready(ambient_sensor))
        {
            LOG_ERR("Ambient light sensor not ready!");
            k_sleep(K_SECONDS(5));
            continue;
        }
        int rc = sensor_sample_fetch(ambient_sensor);
        if (rc == 0)
        {
            rc = sensor_channel_get(ambient_sensor, SENSOR_CHAN_LIGHT, &val);
            if (rc == 0)
            {
#else
        k_sleep(K_SECONDS(10));
        val.val1 = random0to100();

#endif
                uint8_t new_brightness = ambient_to_brightness(val.val1);

                if (abs(new_brightness - last_brightness) > BRIGHTNESS_CHANGE_THRESHOLD)
                {
                    struct brightness_result result = calculate_brightness_with_bounds(new_brightness, brightness_modifier, true);

                    LOG_DBG("Ambient light: %d (raw) -> brightness %d, effective (incl. modifier) %d",
                            val.val1, result.adjusted_brightness, result.effective_brightness);

                    if (result.hit_min_limit)
                    {
                        LOG_DBG("Ambient brightness at minimum limit");
                    }
                    if (result.hit_max_limit)
                    {
                        LOG_DBG("Ambient brightness at maximum limit");
                    }

                    if (screen_on)
                    {
                        set_screen_brightness(new_brightness, true);
                    }
                    else
                    {
                        // If the screen is off, just set the brightness variable
                        // to have the current ambient brightness when the screen is turned on again
                        current_brightness = result.adjusted_brightness;
                    }
                    last_brightness = new_brightness;
                }
#ifndef CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT_TEST
            }
        }
#endif                                                                              // CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT_TEST
        k_sleep(K_MSEC(CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT_EVALUATION_INTERVAL_MS)); // Adjust interval as needed
    }
}

K_THREAD_DEFINE(ambient_light_tid, 512, ambient_light_thread, NULL, NULL, NULL, 7, 0, 0);

#endif // CONFIG_DONGLE_SCREEN_AMBIENT_LIGHT

// --- Initialization ---

static int init_fixed_brightness(void)
{
    set_screen_brightness(current_brightness, false);
    note_activity();
#if CONFIG_DONGLE_SCREEN_IDLE_TIMEOUT_S > 0
    // Wake up the idle thread at boot
    k_sem_give(&idle_wake);
#else
    LOG_INF("Screen idle timeout disabled");
#endif
    return 0;
}

SYS_INIT(init_fixed_brightness, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);