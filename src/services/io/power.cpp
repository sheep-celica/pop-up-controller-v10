#include "services/diagnostics/diagnostics.h"
#include <Arduino.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <sys/time.h>

#include "services/io/power.h"
#include "services/wifi/firmware_updater.h"
#include "services/io/leds.h"
#include "services/io/motors.h"
#include "services/io/remote_module.h"
#include "services/inputs/inputs_manager.h"
#include "services/logging/logging.h"
#include "services/pop_up_control/pop_up_control.h"
#include "config.h"

#include <Preferences.h>

namespace {
    constexpr const char* kIdleTimeToPowerOffKey = "idle_s";
    constexpr const char* kPowerConfigurationKey = "config_v2";
    constexpr const char* kDeepSleepWakeCountKey = "ds_wakes";
    constexpr uint32_t kMaxIdleTimeToPowerOffSeconds = UINT32_MAX / 1000u;
    constexpr uint32_t kPowerConfigurationMagic = 0x50575232u; // PWR2

    struct PersistedPowerConfiguration {
        uint32_t magic;
        PowerConfiguration configuration;
    };

    Preferences s_power_preferences;
    bool s_power_preferences_initialized = false;
    bool s_idle_time_to_power_off_loaded = false;
    uint32_t s_idle_time_to_power_off_s = config::pins::power::IDLE_TIME_TO_POWER_OFF_S;
    PowerConfiguration s_power_configuration{};
    uint32_t s_deep_sleep_wake_count = 0;
    uint32_t s_last_idle_reset_ms = 0;
    uint32_t s_last_idle_paired_remote_frame_count = 0;
    uint32_t s_next_idle_countdown_log_s = 0;
    bool s_power_off_requested = false;
    bool s_power_latch_unsupported_logged = false;

#ifdef POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP
    constexpr uint32_t kTwoStageSleepStateMagic = 0x52534C50u; // "RSLP"

    struct TwoStageSleepState {
        uint32_t magic;
        int64_t initial_stage_deadline_us;
        bool active;
        bool long_term;
    };

    RTC_DATA_ATTR TwoStageSleepState s_two_stage_sleep_state = {};
    RTC_DATA_ATTR uint32_t s_unqualified_remote_wake_count = 0;
    bool s_remote_wake_evaluation_active = false;
    bool s_stage_transition_pending = false;
    uint32_t s_remote_wake_evaluation_started_ms = 0;

    int64_t rtc_time_us()
    {
        timeval now{};
        gettimeofday(&now, nullptr);
        return static_cast<int64_t>(now.tv_sec) * 1'000'000ll + now.tv_usec;
    }

    bool two_stage_sleep_enabled()
    {
        return s_power_configuration.two_stage_remote_sleep_enabled;
    }

    bool retained_sleep_state_valid()
    {
        return s_two_stage_sleep_state.magic == kTwoStageSleepStateMagic &&
               s_two_stage_sleep_state.active;
    }

    void clear_two_stage_sleep_session()
    {
        s_two_stage_sleep_state = {};
        s_remote_wake_evaluation_active = false;
        s_stage_transition_pending = false;
    }

    void start_two_stage_sleep_session(int64_t now_us)
    {
        s_two_stage_sleep_state = {};
        s_two_stage_sleep_state.magic = kTwoStageSleepStateMagic;
        s_two_stage_sleep_state.active = true;
        s_two_stage_sleep_state.initial_stage_deadline_us = now_us +
            static_cast<int64_t>(s_power_configuration.initial_stage_duration_s) *
                1'000'000ll;
    }
#endif

    const char* idle_power_action_name_impl()
    {
        if (config::features::HAS_POWER_LATCH) {
            return "power-off";
        }

        if (config::features::HAS_DEEP_SLEEP_WAKE) {
            return "deep-sleep";
        }

        return "shutdown";
    }

    bool is_valid_idle_time_to_power_off_seconds_impl(uint32_t idle_time_to_power_off_s)
    {
        return idle_time_to_power_off_s > 0u && idle_time_to_power_off_s <= kMaxIdleTimeToPowerOffSeconds;
    }

    PowerConfiguration default_power_configuration()
    {
        PowerConfiguration result{};
        result.idle_timeout_s = config::pins::power::IDLE_TIME_TO_POWER_OFF_S;
#ifdef POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP
        result.two_stage_remote_sleep_enabled = config::pins::power::TWO_STAGE_REMOTE_SLEEP_ENABLED;
        result.initial_stage_duration_s = config::pins::power::INITIAL_REMOTE_SLEEP_DURATION_S;
        result.wake_evaluation_s = config::pins::power::REMOTE_WAKE_EVALUATION_S;
        result.remote_radio.polling_interval_ms = config::pins::remote_module::WOR_SAMPLE_INTERVAL_MS;
#else
        result.two_stage_remote_sleep_enabled = false;
#endif
        return result;
    }

    bool valid_power_configuration_impl(const PowerConfiguration& value)
    {
        const auto threshold_valid = [](int8_t threshold) {
            return threshold >= -74 && threshold <= -54;
        };
        return is_valid_idle_time_to_power_off_seconds_impl(value.idle_timeout_s) &&
               value.initial_stage_duration_s >= 60u && value.initial_stage_duration_s <= 30u * 86400u &&
               value.wake_evaluation_s >= 1u && value.wake_evaluation_s <= 300u &&
               value.remote_radio.polling_interval_ms >= 25u && value.remote_radio.polling_interval_ms <= 1800u &&
               value.remote_radio.rx_time <= 6u &&
               threshold_valid(value.remote_radio.initial_carrier_threshold_dbm) &&
               threshold_valid(value.remote_radio.long_term_carrier_threshold_dbm) &&
               static_cast<uint8_t>(value.remote_radio.receiver_mode) <=
                   static_cast<uint8_t>(RemoteSleepReceiverMode::WakeOnRadio);
    }

    void ensure_power_preferences()
    {
        if (!s_power_preferences_initialized)
        {
            s_power_preferences.begin(config::persistence::POWER_NAMESPACE, false);
            s_power_preferences_initialized = true;
        }

        if (!s_idle_time_to_power_off_loaded)
        {
            s_power_configuration = default_power_configuration();
            PersistedPowerConfiguration stored{};
            if (s_power_preferences.getBytesLength(kPowerConfigurationKey) == sizeof(stored) &&
                s_power_preferences.getBytes(kPowerConfigurationKey, &stored, sizeof(stored)) == sizeof(stored) &&
                stored.magic == kPowerConfigurationMagic &&
                valid_power_configuration_impl(stored.configuration)) {
                s_power_configuration = stored.configuration;
            } else if (s_power_preferences.isKey(kIdleTimeToPowerOffKey)) {
                s_power_configuration.idle_timeout_s = s_power_preferences.getUInt(
                    kIdleTimeToPowerOffKey, s_power_configuration.idle_timeout_s);
            }
            if (!valid_power_configuration_impl(s_power_configuration)) {
                s_power_configuration = default_power_configuration();
            }
            s_idle_time_to_power_off_s = s_power_configuration.idle_timeout_s;
            s_idle_time_to_power_off_loaded = true;
        }
    }

    void schedule_next_idle_countdown_log(uint32_t elapsed_ms)
    {
        const uint32_t countdown_step_s = config::pins::power::IDLE_COUNTDOWN_LOG_STEP_S;
        if (countdown_step_s == 0u || s_idle_time_to_power_off_s <= countdown_step_s) {
            s_next_idle_countdown_log_s = 0;
            return;
        }

        const uint32_t elapsed_s = elapsed_ms / 1000u;
        if (elapsed_s >= s_idle_time_to_power_off_s) {
            s_next_idle_countdown_log_s = 0;
            return;
        }

        const uint32_t remaining_s = s_idle_time_to_power_off_s - elapsed_s;
        uint32_t next_log_s = (remaining_s / countdown_step_s) * countdown_step_s;

        // Keep the next milestone strictly below current remaining time so we don't log immediately.
        if (next_log_s >= remaining_s) {
            if (next_log_s > countdown_step_s) {
                next_log_s -= countdown_step_s;
            } else {
                next_log_s = 0;
            }
        }

        s_next_idle_countdown_log_s = next_log_s;
    }

    bool is_light_switch_active_raw()
    {
        // Light-switch lines are wired active-low: LOW means pressed/active.
        return digitalRead(config::pins::LIGHT_SWITCH_UP_PIN) == LOW ||
               digitalRead(config::pins::LIGHT_SWITCH_HOLD_PIN) == LOW;
    }

    void save_pop_up_timing_calibrations_before_power_off()
    {
        const bool rh_saved = RH_POP_UP.timing_calibration.save_to_preferences(RH_PREFS);
        const bool lh_saved = LH_POP_UP.timing_calibration.save_to_preferences(LH_PREFS);

        if (rh_saved && lh_saved) {
            LOG("Saved RH/LH pop-up timing calibrations to NVS.");
            return;
        }

        if (!rh_saved && !lh_saved) {
            LOG("Failed to save RH and LH pop-up timing calibrations to NVS.");
            return;
        }

        if (!rh_saved) {
            LOG("Failed to save RH pop-up timing calibration to NVS.");
        } else {
            LOG("Failed to save LH pop-up timing calibration to NVS.");
        }
    }

    void save_runtime_state_before_power_transition()
    {
        statistics_manager.flush_deferred_counters();
        error_log_manager.flush_pending();
        save_pop_up_timing_calibrations_before_power_off();

        if (save_sleepy_eye_mode_state()) {
            LOG("Saved sleepy eye mode state to NVS.");
        } else {
            LOG("Failed to save sleepy eye mode state to NVS.");
        }
    }

    void log_power_latch_unsupported_once()
    {
        if (s_power_latch_unsupported_logged) {
            return;
        }

        LOG("Power latch is not available on %s.", config::board::DISPLAY_NAME);
        s_power_latch_unsupported_logged = true;
    }

    void log_idle_threshold()
    {
        constexpr uint32_t kSecondsPerMinute = 60u;
        constexpr uint32_t kSecondsPerHour = 60u * kSecondsPerMinute;
        constexpr uint32_t kSecondsPerDay = 24u * kSecondsPerHour;

        const uint32_t days = s_idle_time_to_power_off_s / kSecondsPerDay;
        const uint32_t after_days = s_idle_time_to_power_off_s % kSecondsPerDay;
        const uint32_t hours = after_days / kSecondsPerHour;
        const uint32_t after_hours = after_days % kSecondsPerHour;
        const uint32_t minutes = after_hours / kSecondsPerMinute;
        const uint32_t seconds = after_hours % kSecondsPerMinute;

        LOG(
            "Idle %s threshold: %lu s (%lu d %lu h %lu m %lu s).",
            idle_power_action_name_impl(),
            static_cast<unsigned long>(s_idle_time_to_power_off_s),
            static_cast<unsigned long>(days),
            static_cast<unsigned long>(hours),
            static_cast<unsigned long>(minutes),
            static_cast<unsigned long>(seconds));
    }

    void prepare_pop_up_sensing_for_sleep()
    {
        pinMode(config::pins::RH_SENSE_PIN, OUTPUT);
        pinMode(config::pins::LH_SENSE_PIN, OUTPUT);
        digitalWrite(config::pins::RH_SENSE_PIN, LOW);
        digitalWrite(config::pins::LH_SENSE_PIN, LOW);
    }

    bool is_deep_sleep_supported_impl()
    {
        return config::features::HAS_DEEP_SLEEP_WAKE &&
               config::pins::power::DEEP_SLEEP_WAKE_PIN != GPIO_NUM_NC;
    }

    bool enter_deep_sleep()
    {
        const gpio_num_t wake_pin = config::pins::power::DEEP_SLEEP_WAKE_PIN;
        if (wake_pin == GPIO_NUM_NC)
        {
            LOG("Deep-sleep entry aborted: no wake pin is configured for this board.");
            s_power_off_requested = false;
            return false;
        }

        LOG("Saving data before deep sleep.");
        save_runtime_state_before_power_transition();
        s_power_off_requested = true;

        prepare_leds_for_sleep();
        prepare_motors_for_sleep();
        prepare_pop_up_sensing_for_sleep();

        RemoteSleepProfile remote_sleep_profile = RemoteSleepProfile::Standard;
        uint64_t stage_transition_wakeup_us = 0;
#ifdef POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP
        if (two_stage_sleep_enabled()) {
            const int64_t now_us = rtc_time_us();
            if (!retained_sleep_state_valid()) {
                start_two_stage_sleep_session(now_us);
            }

            const int64_t remaining_us =
                s_two_stage_sleep_state.initial_stage_deadline_us - now_us;
            if (!s_two_stage_sleep_state.long_term && remaining_us > 0) {
                remote_sleep_profile = RemoteSleepProfile::InitialRange;
                stage_transition_wakeup_us = static_cast<uint64_t>(remaining_us);
            } else {
                s_two_stage_sleep_state.long_term = true;
                remote_sleep_profile = RemoteSleepProfile::LongTerm;
            }
        }
#endif

        if (!prepare_remote_module_for_deep_sleep(
                remote_sleep_profile, s_power_configuration.remote_radio)) {
            LOG("Remote module WOR preparation unavailable; continuing with other wake sources.");
        }

        if (config::features::HAS_DRV8243_MOTOR_DRIVER)
        {
            digitalWrite(config::pins::motor_driver::SHARED_SLEEP_PIN, LOW);
            pinMode(config::pins::motor_driver::SHARED_SLEEP_PIN, OUTPUT);
        }

        pinMode(wake_pin, INPUT);

        if (stage_transition_wakeup_us > 0) {
            esp_sleep_enable_timer_wakeup(stage_transition_wakeup_us);
            LOG("Entering initial-stage deep sleep. Wake sources: GPIO %u LOW or timer in %llu s.",
                static_cast<unsigned>(wake_pin),
                static_cast<unsigned long long>(
                    (stage_transition_wakeup_us + 999'999ull) / 1'000'000ull));
        } else {
            LOG("Entering deep sleep now. Wake source: GPIO %u LOW.",
                static_cast<unsigned>(wake_pin));
        }
        Serial.flush();

        esp_sleep_enable_ext0_wakeup(wake_pin, 0);
        esp_deep_sleep_start();

        LOG("Deep-sleep entry returned unexpectedly.");
        s_power_off_requested = false;
        return false;
    }
}

bool is_valid_idle_time_to_power_off_seconds(uint32_t idle_time_to_power_off_s)
{
    return is_valid_idle_time_to_power_off_seconds_impl(idle_time_to_power_off_s);
}

const char* get_idle_power_action_name()
{
    return idle_power_action_name_impl();
}

uint32_t get_idle_time_to_power_off_seconds()
{
    ensure_power_preferences();
    return s_idle_time_to_power_off_s;
}

uint32_t get_idle_time_remaining_seconds()
{
    ensure_power_preferences();
    const uint32_t elapsed_ms = millis() - s_last_idle_reset_ms;
    const uint32_t timeout_ms = s_idle_time_to_power_off_s * 1000u;
    if (elapsed_ms >= timeout_ms) return 0u;
    return (timeout_ms - elapsed_ms + 999u) / 1000u;
}

PowerConfiguration get_power_configuration()
{
    ensure_power_preferences();
    return s_power_configuration;
}

bool is_valid_power_configuration(const PowerConfiguration& configuration)
{
    return valid_power_configuration_impl(configuration);
}

bool save_power_configuration(const PowerConfiguration& configuration)
{
    if (!valid_power_configuration_impl(configuration)) return false;
    ensure_power_preferences();
    const PersistedPowerConfiguration stored{kPowerConfigurationMagic, configuration};
    if (s_power_preferences.putBytes(
            kPowerConfigurationKey, &stored, sizeof(stored)) != sizeof(stored)) {
        return false;
    }
    s_power_configuration = configuration;
    s_idle_time_to_power_off_s = configuration.idle_timeout_s;
#ifdef POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP
    // Apply changed stage timing and profiles from a fresh session on the next sleep.
    clear_two_stage_sleep_session();
    s_unqualified_remote_wake_count = 0;
#endif
    schedule_next_idle_countdown_log(millis() - s_last_idle_reset_ms);
    return true;
}

bool set_idle_time_to_power_off_seconds(uint32_t idle_time_to_power_off_s)
{
    if (!is_valid_idle_time_to_power_off_seconds_impl(idle_time_to_power_off_s)) {
        return false;
    }

    ensure_power_preferences();

    PowerConfiguration updated = s_power_configuration;
    updated.idle_timeout_s = idle_time_to_power_off_s;
    return save_power_configuration(updated);
}

bool reset_power_configuration_to_default()
{
    ensure_power_preferences();

    if (!s_power_preferences.clear())
    {
        return false;
    }

    s_power_configuration = default_power_configuration();
    s_idle_time_to_power_off_s = s_power_configuration.idle_timeout_s;
    s_idle_time_to_power_off_loaded = true;
    schedule_next_idle_countdown_log(millis() - s_last_idle_reset_ms);
    return true;
}

void setup_power()
{
    ensure_power_preferences();
    s_deep_sleep_wake_count =
        s_power_preferences.getUInt(kDeepSleepWakeCountKey, 0);
    if (esp_reset_reason() == ESP_RST_DEEPSLEEP &&
        s_deep_sleep_wake_count < UINT32_MAX) {
        const uint32_t incremented_count = s_deep_sleep_wake_count + 1u;
        if (s_power_preferences.putUInt(
                kDeepSleepWakeCountKey, incremented_count) == sizeof(uint32_t)) {
            s_deep_sleep_wake_count = incremented_count;
        }
    }

#ifdef POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP
    if (!two_stage_sleep_enabled() || esp_reset_reason() != ESP_RST_DEEPSLEEP) {
        clear_two_stage_sleep_session();
        s_unqualified_remote_wake_count = 0;
    } else if (retained_sleep_state_valid()) {
        const esp_sleep_wakeup_cause_t wake_cause = esp_sleep_get_wakeup_cause();
        if (wake_cause == ESP_SLEEP_WAKEUP_TIMER) {
            s_stage_transition_pending = true;
        } else if (!s_two_stage_sleep_state.long_term) {
            s_remote_wake_evaluation_active = true;
            s_remote_wake_evaluation_started_ms = millis();
        }
    }
#endif
    reset_idle_time();

    if (config::features::HAS_POWER_LATCH)
    {
        // Latch power immediately in case the physical light switch briefly opens.
        digitalWrite(config::pins::power::POWER_LATCH_PIN, HIGH);
        pinMode(config::pins::power::POWER_LATCH_PIN, OUTPUT);
    }

    if (config::features::HAS_DEEP_SLEEP_WAKE &&
        config::pins::power::DEEP_SLEEP_WAKE_PIN != GPIO_NUM_NC)
    {
        pinMode(config::pins::power::DEEP_SLEEP_WAKE_PIN, INPUT);
    }

    if (config::features::HAS_POWER_LATCH || config::features::HAS_DEEP_SLEEP_WAKE)
    {
        log_idle_threshold();
    }
}

uint32_t get_deep_sleep_wake_count()
{
    return s_deep_sleep_wake_count;
}

bool is_two_stage_remote_sleep_supported()
{
#ifdef POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP
    return true;
#else
    return false;
#endif
}

bool is_two_stage_remote_sleep_enabled()
{
#ifdef POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP
    return two_stage_sleep_enabled();
#else
    return false;
#endif
}

const char* get_remote_sleep_stage_name()
{
#ifdef POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP
    if (!two_stage_sleep_enabled()) return "single_stage";
    if (!retained_sleep_state_valid()) return "inactive";
    return s_two_stage_sleep_state.long_term ? "long_term" : "initial_range";
#else
    return "unsupported";
#endif
}

uint32_t get_initial_remote_sleep_remaining_seconds()
{
#ifdef POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP
    if (!two_stage_sleep_enabled() || !retained_sleep_state_valid() ||
        s_two_stage_sleep_state.long_term) {
        return 0;
    }
    const int64_t remaining_us =
        s_two_stage_sleep_state.initial_stage_deadline_us - rtc_time_us();
    if (remaining_us <= 0) return 0;
    return static_cast<uint32_t>(
        (remaining_us + 999'999ll) / 1'000'000ll);
#else
    return 0;
#endif
}

uint32_t get_unqualified_remote_wake_count()
{
#ifdef POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP
    return s_unqualified_remote_wake_count;
#else
    return 0;
#endif
}

bool is_remote_wake_evaluation_active()
{
#ifdef POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP
    return s_remote_wake_evaluation_active;
#else
    return false;
#endif
}

void power_on()
{
    reset_idle_time();

    if (config::features::HAS_DEEP_SLEEP_WAKE && !config::features::HAS_POWER_LATCH) {
        return;
    }

    if (!config::features::HAS_POWER_LATCH) {
        log_power_latch_unsupported_once();
        return;
    }

    LOG("Latching power ON.");
    digitalWrite(config::pins::power::POWER_LATCH_PIN, HIGH);
}

void power_off()
{
    if (firmware_update_session_active())
    {
        LOG("Power off rejected during firmware update.");
        return;
    }
    if (config::features::HAS_DEEP_SLEEP_WAKE && !config::features::HAS_POWER_LATCH)
    {
        enter_deep_sleep();
        return;
    }

    LOG("Saving data before power OFF.");
    save_runtime_state_before_power_transition();
    s_power_off_requested = true;

    if (!config::features::HAS_POWER_LATCH) {
        log_power_latch_unsupported_once();
        Serial.flush();
        return;
    }

    LOG("Latching power OFF.");
    Serial.flush();  // Ensure Serial log finishes before shutdown
    
    digitalWrite(config::pins::power::POWER_LATCH_PIN, LOW);
}

bool is_deep_sleep_supported()
{
    return is_deep_sleep_supported_impl();
}

bool force_deep_sleep()
{
    if (firmware_update_session_active())
    {
        LOG("Deep sleep rejected during firmware update.");
        return false;
    }
    if (!is_deep_sleep_supported_impl())
    {
        LOG("Deep sleep is not supported on this board.");
        return false;
    }

    return enter_deep_sleep();
}

void reboot_controller()
{
    if (firmware_update_session_active())
    {
        LOG("Reboot rejected during firmware update.");
        return;
    }
    if (config::features::HAS_POWER_LATCH) {
        power_off();
        delay(100);
    } else {
        LOG("Saving data before reboot.");
        save_runtime_state_before_power_transition();
        Serial.flush();
    }

    ESP.restart();
}

void reset_idle_time()
{
    s_last_idle_reset_ms = millis();
    s_power_off_requested = false;
    schedule_next_idle_countdown_log(0);
}

void check_idle_time()
{
    if (firmware_update_session_active() || diagnostics_hold_wifi())
    {
        reset_idle_time();
        return;
    }
    if (!config::features::HAS_POWER_LATCH && !config::features::HAS_DEEP_SLEEP_WAKE) {
        return;
    }

    ensure_power_preferences();

    if (s_power_off_requested) {
        return;
    }

#ifdef POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP
    if (two_stage_sleep_enabled() &&
        (s_remote_wake_evaluation_active || s_stage_transition_pending)) {
        const bool qualified_activity =
            inputs_manager.any_input_active() ||
            get_paired_remote_frame_count() > 0;
        if (qualified_activity) {
            LOG("Two-stage remote sleep wake qualified by %s; starting a new sleep session after the next idle timeout.",
                inputs_manager.any_input_active() ? "physical input" : "paired remote");
            clear_two_stage_sleep_session();
            reset_idle_time();
            return;
        }

        if (s_stage_transition_pending) {
            LOG("Initial remote-sleep interval elapsed; entering long-term deep sleep.");
            s_stage_transition_pending = false;
            s_two_stage_sleep_state.long_term = true;
            enter_deep_sleep();
            return;
        }

        const uint32_t evaluation_ms =
            s_power_configuration.wake_evaluation_s * 1000u;
        if (millis() - s_remote_wake_evaluation_started_ms >= evaluation_ms) {
            if (s_unqualified_remote_wake_count < UINT32_MAX) {
                ++s_unqualified_remote_wake_count;
            }
            LOG("Remote wake evaluation expired after %lu s without physical input or paired remote; unqualified_wakes=%lu.",
                static_cast<unsigned long>(s_power_configuration.wake_evaluation_s),
                static_cast<unsigned long>(s_unqualified_remote_wake_count));
            s_remote_wake_evaluation_active = false;
            enter_deep_sleep();
            return;
        }

        // Keep the controller awake for the entire qualification window even
        // when the shared wake line has already returned inactive.
        return;
    }
#endif

    if (config::features::HAS_POWER_LATCH)
    {
        // While either light-switch command line is held active, keep extending idle timeout.
        if (is_light_switch_active_raw()) {
            reset_idle_time();
            return;
        }
    }

    if (config::features::HAS_DEEP_SLEEP_WAKE)
    {
        const uint32_t paired_remote_frame_count = get_paired_remote_frame_count();
        const bool paired_remote_activity =
            paired_remote_frame_count != s_last_idle_paired_remote_frame_count;
        s_last_idle_paired_remote_frame_count = paired_remote_frame_count;

        // The shared hardware wake line also carries raw CC1101 carrier
        // activity, which can pulse from noise or unpaired transmitters. Once
        // awake, qualify activity in firmware instead: stable local inputs,
        // accepted frames from the paired remote, or active pop-up movement.
        if (inputs_manager.any_input_active() || paired_remote_activity ||
            !are_pop_ups_idle_or_timed_out()) {
            reset_idle_time();
            return;
        }
    }

    const uint32_t elapsed_ms = millis() - s_last_idle_reset_ms;
    const uint32_t idle_timeout_ms = s_idle_time_to_power_off_s * 1000u;
    const uint32_t remaining_ms = (elapsed_ms < idle_timeout_ms) ? (idle_timeout_ms - elapsed_ms) : 0u;
    const uint32_t remaining_s = (remaining_ms + 999u) / 1000u; // ceil to whole seconds

    while (s_next_idle_countdown_log_s > 0u && remaining_s <= s_next_idle_countdown_log_s)
    {
        LOG(
            "Idle %s in %lu s.",
            idle_power_action_name_impl(),
            static_cast<unsigned long>(s_next_idle_countdown_log_s));

        const uint32_t countdown_step_s = config::pins::power::IDLE_COUNTDOWN_LOG_STEP_S;
        if (countdown_step_s == 0u) {
            s_next_idle_countdown_log_s = 0u;
        } else if (s_next_idle_countdown_log_s > countdown_step_s) {
            s_next_idle_countdown_log_s -= countdown_step_s;
        } else {
            s_next_idle_countdown_log_s = 0u;
        }
    }

    if (elapsed_ms >= idle_timeout_ms)
    {
        LOG(
            "Idle timeout reached after %lu s (threshold %lu s). Entering %s.",
            static_cast<unsigned long>(elapsed_ms / 1000u),
            static_cast<unsigned long>(s_idle_time_to_power_off_s),
            idle_power_action_name_impl());
        power_off();
    }
}

bool is_idle_power_off_supported()
{
    return config::features::HAS_POWER_LATCH || config::features::HAS_DEEP_SLEEP_WAKE;
}
