#include "services/io/leds.h"
#include "services/io/io_expanders.h"
#include "services/pop_up_control/pop_up_control.h"
#include <Arduino.h>
#include <math.h>
#include "services/logging/logging.h"
#include "services/adjustments/adjustments.h"

// Illumination LEDC channel is configured in `config.h` under pins::illumination::LEDC_CHANNEL_ILLUM

struct DigitalLedBlinkState {
    bool steady_on = false;          // requested steady state when not blinking
    bool actual_on = false;          // last state written to hardware
    bool blinking = false;
    uint32_t remaining_toggles = 0;  // one blink = two toggles
    uint32_t half_period_ms = 0;
    unsigned long last_toggle_ms = 0;
};

static constexpr uint8_t kDigitalLedCount = 4;
static DigitalLedBlinkState s_digital_leds[kDigitalLedCount];
static const LedId kDigitalLedIds[kDigitalLedCount] = {
    LedId::STATUS_LED,
    LedId::INPUT_LED,
    LedId::ERROR_LED,
    LedId::SLEEPY_EYE_STATUS
};

static bool s_startup_lamp_test_active = false;
static unsigned long s_startup_lamp_test_end_ms = 0;
static constexpr float kStartupErrorBlinkHz = 2.0f;
static bool s_startup_error_blink_active = false;

// Ramping state for illumination PWM
static uint32_t s_current_duty = 0; // current duty written to LEDC
static uint32_t s_target_duty = 0;  // desired duty we are ramping to
static uint32_t s_ramp_start_duty = 0;
static unsigned long s_ramp_start_ms = 0;
static unsigned long s_last_pot_sample_ms = 0;
static bool s_ramping = false;
static bool s_requested_on = false; // logical ON/OFF target requested by API (default OFF)
static bool s_preview_active = false;
static uint32_t s_preview_started_ms = 0;
static uint8_t s_preview_percent = 0;
static bool s_preview_use_pot = false;
static bool s_diagnostic_override = false;

void set_diagnostic_illumination_override(bool enabled)
{
    if (s_diagnostic_override && !enabled) {
        // Restore the latest requested brightness without pulsing through a stale duty.
        s_ramping = false;
        s_current_duty = s_target_duty;
        ledcWrite(config::pins::illumination::LEDC_CHANNEL_ILLUM, s_current_duty);
    }
    s_diagnostic_override = enabled;
}

static uint8_t ledIdToPin(LedId led);
static bool ledIsActiveLow(LedId led);

static uint8_t ledIndex(LedId led)
{
    switch (led) {
        case LedId::STATUS_LED:        return 0;
        case LedId::INPUT_LED:         return 1;
        case LedId::ERROR_LED:         return 2;
        case LedId::SLEEPY_EYE_STATUS: return 3;
    }
    return 0;
}

static bool are_pop_up_targets_idle()
{
    return RH_POP_UP.get_target() == PopUpState::IDLE &&
           LH_POP_UP.get_target() == PopUpState::IDLE;
}

static uint32_t read_illumination_pot_target_duty(float* out_volts, float* out_ratio, float* out_adjusted)
{
#if POPUP_CONTROLLER_BOARD_USES_LOCAL_TCA6408A
    const float volts = (s_preview_active ? s_preview_percent :
        get_adjustments_configuration().illumination_brightness_percent) * 3.3f / 100.0f;
#else
    const auto settings = get_adjustments_configuration();
    const bool software = s_preview_active ? !s_preview_use_pot : settings.led_software;
    const float volts = software
        ? (s_preview_active ? s_preview_percent : settings.illumination_brightness_percent) * 3.3f / 100.0f
        : read_brightness_pot_volts();
#endif

    // ADS default AVDD is 3.3V; clamp and compute ratio
    const float avdd = 3.3f;
    float ratio = 0.0f;
    if (volts > 0.0f) ratio = volts / avdd;
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;

    // Apply perceptual gamma correction so the pot feels roughly linear to the human eye
    float adjusted = 0.0f;
    if (ratio > 0.0f) {
        const float inv_gamma = 1.0f / config::pins::illumination::GAMMA;
        adjusted = powf(ratio, inv_gamma);
        if (adjusted < 0.0f) adjusted = 0.0f;
        if (adjusted > 1.0f) adjusted = 1.0f;
    }

    const uint32_t max_duty = (1u << config::pins::illumination::PWM_RESOLUTION_BITS) - 1u;
    const uint32_t duty = (uint32_t)lroundf(adjusted * (float)max_duty);

    if (out_volts) *out_volts = volts;
    if (out_ratio) *out_ratio = ratio;
    if (out_adjusted) *out_adjusted = adjusted;

    return duty;
}

static void start_illumination_ramp(uint32_t duty, unsigned long now_ms)
{
    s_target_duty = duty;
    s_ramp_start_duty = s_current_duty;
    s_ramp_start_ms = now_ms;
    s_ramping = (s_current_duty != s_target_duty);
}

static void write_digital_led(LedId led, bool on)
{
    const uint8_t idx = ledIndex(led);
    s_digital_leds[idx].actual_on = on;

    const bool raw_level = ledIsActiveLow(led) ? !on : on;
    (void)write_local_expander_pin(static_cast<IoExpanderPin>(ledIdToPin(led)), raw_level);
}

static void end_startup_lamp_test(unsigned long now)
{
    s_startup_lamp_test_active = false;

    for (uint8_t i = 0; i < kDigitalLedCount; ++i) {
        DigitalLedBlinkState& st = s_digital_leds[i];
        const LedId led = kDigitalLedIds[i];

        if (st.blinking && st.half_period_ms > 0) {
            // Make queued blink requests start immediately after the lamp test ends.
            st.last_toggle_ms = now - st.half_period_ms;
            continue;
        }

        write_digital_led(led, st.steady_on);
    }

    const uint32_t stored_error_count = error_log_manager.get_error_count();
    const uint32_t scheduled_blinks = (stored_error_count > 0u) ? (stored_error_count + 1u) : 0u;
    LOG(
        "Startup error LED blink schedule count: %lu (stored errors: %lu).",
        static_cast<unsigned long>(scheduled_blinks),
        static_cast<unsigned long>(stored_error_count));

    if (scheduled_blinks > 0)
    {
        s_startup_error_blink_active = true;
        s_digital_leds[ledIndex(LedId::ERROR_LED)].steady_on = false;
        blink_led(LedId::ERROR_LED, scheduled_blinks, kStartupErrorBlinkHz);
    }
    else
    {
        s_startup_error_blink_active = false;
    }
}

static void stop_blink_and_restore(LedId led)
{
    const uint8_t idx = ledIndex(led);
    DigitalLedBlinkState& st = s_digital_leds[idx];
    st.blinking = false;
    st.remaining_toggles = 0;
    st.half_period_ms = 0;
    write_digital_led(led, st.steady_on);
}

static void update_blink_state(LedId led, unsigned long now)
{
    DigitalLedBlinkState& st = s_digital_leds[ledIndex(led)];
    if (!st.blinking || st.half_period_ms == 0) {
        return;
    }

    while (st.blinking && (now - st.last_toggle_ms) >= st.half_period_ms) {
        st.last_toggle_ms += st.half_period_ms;

        if (st.remaining_toggles == 0) {
            stop_blink_and_restore(led);
            return;
        }

        write_digital_led(led, !st.actual_on);
        st.remaining_toggles--;

        if (st.remaining_toggles == 0) {
            stop_blink_and_restore(led);
            return;
        }
    }
}

void setup_leds()
{
#if !POPUP_CONTROLLER_BOARD_USES_LOCAL_TCA6408A
    // Ensure digital outputs are configured for the internal expander LEDs
    internal_ads.setDigitalOutput(static_cast<uint8_t>(config::pins::internal_expander::STATUS_LED_PIN), true);
    internal_ads.setDigitalOutput(static_cast<uint8_t>(config::pins::internal_expander::INPUT_LED_PIN), true);
    internal_ads.setDigitalOutput(static_cast<uint8_t>(config::pins::internal_expander::ERROR_LED_PIN), true);
    internal_ads.setDigitalOutput(static_cast<uint8_t>(config::pins::internal_expander::SLEEPY_EYE_LED_PIN), true);

    // Apply the cached pin config to the ADS7138 so the pin modes take effect
    (void)internal_ads.applyPinConfig();
#endif

    for (uint8_t i = 0; i < kDigitalLedCount; ++i) {
        s_digital_leds[i] = {};
    }

    // Default steady-state behavior:
    // - Status LED stays ON when idle
    // - Other LEDs stay OFF when idle
    s_digital_leds[ledIndex(LedId::STATUS_LED)].steady_on = true;

    // Error blink startup flow is scheduled when the lamp test ends.
    s_startup_error_blink_active = false;

    // Startup lamp test: force all digital LEDs on for 2 seconds (non-blocking)
    for (uint8_t i = 0; i < kDigitalLedCount; ++i) {
        write_digital_led(kDigitalLedIds[i], true);
    }
    s_startup_lamp_test_active = true;
    s_startup_lamp_test_end_ms = millis() + 2000UL;

    // Setup LEDC for illumination PWM using illumination-specific params
    const double actual_freq = ledcSetup(config::pins::illumination::LEDC_CHANNEL_ILLUM,
                                         config::pins::illumination::FREQUENCY_HZ,
                                         config::pins::illumination::PWM_RESOLUTION_BITS);
    (void)actual_freq; // keep compiler quiet if unused
    ledcAttachPin(config::pins::ILLUMINATION_ON_PIN, config::pins::illumination::LEDC_CHANNEL_ILLUM);
    ledcWrite(config::pins::illumination::LEDC_CHANNEL_ILLUM, 0);

    // initialize ramping state
    s_current_duty = 0;
    s_target_duty = 0;
    s_ramp_start_duty = 0;
    s_ramp_start_ms = millis();
    s_last_pot_sample_ms = s_ramp_start_ms;
    s_ramping = false;
    s_requested_on = false;
    s_preview_active = false;
}

static uint8_t ledIdToPin(LedId led)
{
    switch (led) {
        case LedId::STATUS_LED:        return static_cast<uint8_t>(config::pins::internal_expander::STATUS_LED_PIN);
        case LedId::INPUT_LED:         return static_cast<uint8_t>(config::pins::internal_expander::INPUT_LED_PIN);
        case LedId::ERROR_LED:         return static_cast<uint8_t>(config::pins::internal_expander::ERROR_LED_PIN);
        case LedId::SLEEPY_EYE_STATUS: return static_cast<uint8_t>(config::pins::internal_expander::SLEEPY_EYE_LED_PIN);
    }
    return static_cast<uint8_t>(config::pins::internal_expander::STATUS_LED_PIN);
}

static bool ledIsActiveLow(LedId led)
{
    switch (led) {
        case LedId::STATUS_LED:
        case LedId::INPUT_LED:
        case LedId::ERROR_LED:
            return config::hardware::MAIN_DIGITAL_LEDS_ACTIVE_LOW;
        case LedId::SLEEPY_EYE_STATUS:
            return false;
    }

    return false;
}

void set_led_state(LedId led, bool on)
{
    DigitalLedBlinkState& st = s_digital_leds[ledIndex(led)];
    st.steady_on = on;

    // Explicit state writes override any queued blinking.
    st.blinking = false;
    st.remaining_toggles = 0;
    st.half_period_ms = 0;

    if (s_startup_lamp_test_active) {
        return;
    }

    write_digital_led(led, on);
}

void blink_led(LedId led, uint32_t times, float frequency_hz)
{
    if (times == 0 || frequency_hz <= 0.0f) {
        return;
    }

    uint32_t half_period_ms = (uint32_t)lroundf(500.0f / frequency_hz);
    if (half_period_ms == 0) {
        half_period_ms = 1;
    }

    DigitalLedBlinkState& st = s_digital_leds[ledIndex(led)];
    const uint32_t add_toggles = times * 2u;

    if (st.blinking) {
        // Accumulate more blinks and apply the latest frequency to upcoming toggles.
        if (UINT32_MAX - st.remaining_toggles < add_toggles) {
            st.remaining_toggles = UINT32_MAX;
        } else {
            st.remaining_toggles += add_toggles;
        }
        st.half_period_ms = half_period_ms;
        return;
    }

    st.blinking = true;
    st.half_period_ms = half_period_ms;
    st.last_toggle_ms = millis();
    st.remaining_toggles = add_toggles;

    if (s_startup_lamp_test_active) {
        return;
    }

    // Start immediately by toggling once, then continue in update_leds().
    write_digital_led(led, !st.actual_on);
    if (st.remaining_toggles > 0) {
        st.remaining_toggles--;
    }

    if (st.remaining_toggles == 0) {
        stop_blink_and_restore(led);
    }
}

void preview_illumination(uint8_t percent, bool use_pot)
{
    if (s_diagnostic_override || !are_pop_up_targets_idle()) return;

    const bool was_on = s_preview_active || s_requested_on;
    s_preview_active = true;
    s_preview_started_ms = millis();
    s_preview_percent = percent;
    s_preview_use_pot = use_pot;
    const uint32_t duty = read_illumination_pot_target_duty(nullptr, nullptr, nullptr);
    s_last_pot_sample_ms = s_preview_started_ms;
    if (!was_on) {
        start_illumination_ramp(duty, s_preview_started_ms);
    } else {
        // Slider changes, including 0%, must bypass the pot deadband.
        s_ramping = false;
        s_current_duty = s_target_duty = duty;
        ledcWrite(config::pins::illumination::LEDC_CHANNEL_ILLUM, duty);
    }
}

void turn_on_illumination()
{
    // If already requested ON, do nothing
    if (s_requested_on) return;

    s_requested_on = true;
    if (s_preview_active) return;
    float volts = 0.0f;
    float ratio = 0.0f;
    float adjusted = 0.0f;
    const uint32_t duty = read_illumination_pot_target_duty(&volts, &ratio, &adjusted);
    LOG("Turning ON illumination. pot volts=%.3f, ratio=%.3f, adjusted=%.3f, target duty=%u", volts, ratio, adjusted, duty);

    // Start ramping to the new target duty
    const unsigned long now = millis();
    start_illumination_ramp(duty, now);
    s_last_pot_sample_ms = now;
}

void turn_off_illumination()
{
    // If already requested OFF, do nothing
    if (!s_requested_on) return;
    LOG("Turning OFF illumination.");
    s_requested_on = false;
    if (s_preview_active) return;

    // Start ramping down to zero from current duty
    start_illumination_ramp(0, millis());
}

void prepare_leds_for_sleep()
{
    s_startup_lamp_test_active = false;
    s_startup_error_blink_active = false;

    for (uint8_t i = 0; i < kDigitalLedCount; ++i)
    {
        DigitalLedBlinkState& st = s_digital_leds[i];
        st.steady_on = false;
        st.blinking = false;
        st.remaining_toggles = 0;
        st.half_period_ms = 0;
        write_digital_led(kDigitalLedIds[i], false);
    }

    s_requested_on = false;
    s_preview_active = false;
    s_ramping = false;
    s_target_duty = 0;
    s_ramp_start_duty = 0;
    s_current_duty = 0;
    ledcWrite(config::pins::illumination::LEDC_CHANNEL_ILLUM, 0);
}

void update_leds()
{
    unsigned long now = millis();

    if (s_startup_lamp_test_active && (int32_t)(now - s_startup_lamp_test_end_ms) >= 0) {
        end_startup_lamp_test(now);
        // end_startup_lamp_test() can schedule blinks and stamp timestamps using a newer millis().
        // Refresh `now` to prevent unsigned underflow in update_blink_state().
        now = millis();
    }

    if (!s_startup_lamp_test_active) {
        update_blink_state(LedId::STATUS_LED, now);
        update_blink_state(LedId::INPUT_LED, now);
        update_blink_state(LedId::ERROR_LED, now);
        update_blink_state(LedId::SLEEPY_EYE_STATUS, now);

        if (s_startup_error_blink_active &&
            !s_digital_leds[ledIndex(LedId::ERROR_LED)].blinking)
        {
            s_startup_error_blink_active = false;
            const bool keep_error_led_on = has_error_reported_since_boot();
            LOG("Startup error LED blink completed. keep_on=%s", keep_error_led_on ? "true" : "false");
            set_led_state(LedId::ERROR_LED, keep_error_led_on);
        }
    }

    if (s_preview_active && (s_diagnostic_override ||
        now - s_preview_started_ms >= config::adjustments::ILLUMINATION_PREVIEW_MS)) {
        s_preview_active = false;
        const uint32_t duty = s_requested_on ? read_illumination_pot_target_duty(nullptr, nullptr, nullptr) : 0;
        start_illumination_ramp(duty, now);
        s_last_pot_sample_ms = now;
    }

    if (s_diagnostic_override) {
        const uint32_t max_duty = (1u << config::pins::illumination::PWM_RESOLUTION_BITS) - 1u;
        ledcWrite(config::pins::illumination::LEDC_CHANNEL_ILLUM, max_duty);
        return;
    }

    // Live illumination updates are only allowed when both pop-ups are idle.
    if ((s_requested_on || s_preview_active) && are_pop_up_targets_idle()) {
        const uint32_t refresh_ms = config::pins::illumination::POT_REFRESH_MS_IDLE;
        if (refresh_ms == 0 || (now - s_last_pot_sample_ms) >= refresh_ms) {
            s_last_pot_sample_ms = now;

            float volts = 0.0f;
            float ratio = 0.0f;
            float adjusted = 0.0f;
            const uint32_t duty = read_illumination_pot_target_duty(&volts, &ratio, &adjusted);

            const int32_t delta = (int32_t)duty - (int32_t)s_target_duty;
            const uint32_t abs_delta = (delta < 0) ? (uint32_t)(-delta) : (uint32_t)delta;
            if (abs_delta >= config::pins::illumination::POT_MIN_DUTY_DELTA) {
                LOG("Illumination pot updated while IDLE. volts=%.3f, ratio=%.3f, adjusted=%.3f, target duty=%u (prev %u)",
                    volts, ratio, adjusted, duty, s_target_duty);
                // Potentiometer tuning should feel immediate. Keep ramps exclusively
                // for illumination ON/OFF transitions.
                s_current_duty = duty;
                s_target_duty = duty;
                s_ramp_start_duty = duty;
                s_ramp_start_ms = now;
                s_ramping = false;
                ledcWrite(config::pins::illumination::LEDC_CHANNEL_ILLUM, duty);
            }
        }
    }

    if (!s_ramping) return;

    const uint32_t ramp_ms = config::pins::illumination::RAMP_TIME_MS;
    if (ramp_ms == 0) {
        s_current_duty = s_target_duty;
        ledcWrite(config::pins::illumination::LEDC_CHANNEL_ILLUM, s_current_duty);
        s_ramping = false;
        return;
    }

    const unsigned long elapsed = now - s_ramp_start_ms;
    if (elapsed >= ramp_ms) {
        s_current_duty = s_target_duty;
        ledcWrite(config::pins::illumination::LEDC_CHANNEL_ILLUM, s_current_duty);
        s_ramping = false;
        return;
    }

    // Use elapsed time since ramp start so integer duty rounding cannot stall near zero.
    const int32_t ramp_span = (int32_t)s_target_duty - (int32_t)s_ramp_start_duty;
    const float progress = (float)elapsed / (float)ramp_ms;
    float new_duty_f = (float)s_ramp_start_duty + progress * (float)ramp_span;

    uint32_t new_duty = (uint32_t)lroundf(new_duty_f);
    if (ramp_span > 0 && new_duty > s_target_duty) new_duty = s_target_duty;
    if (ramp_span < 0 && new_duty < s_target_duty) new_duty = s_target_duty;

    if (new_duty != s_current_duty) {
        s_current_duty = new_duty;
        ledcWrite(config::pins::illumination::LEDC_CHANNEL_ILLUM, s_current_duty);
    }

    if (s_current_duty == s_target_duty) s_ramping = false;
}
