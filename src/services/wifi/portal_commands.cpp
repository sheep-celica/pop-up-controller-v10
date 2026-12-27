#include "services/wifi/portal_commands.h"

#include "config.h"

#if POPUP_CONTROLLER_FEATURE_WIFI
#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#include "services/inputs/remote_input_pins.h"
#include "services/inputs/remote_input_actions.h"
#include "services/io/remote_module.h"
#include "services/io/io_expanders.h"
#include "services/io/leds.h"
#include "services/io/motors.h"
#include "services/io/power.h"
#include "services/logging/logging.h"
#include "services/maintenance/factory_reset.h"
#include "services/maintenance/shipment_finalization.h"
#include "services/adjustments/adjustments.h"
#include "services/pop_up_control/pop_up_control.h"
#include "services/utilities/controller_status.h"
#include "services/utilities/utilities.h"
#include "services/wifi/wifi_identity.h"

namespace {
    std::atomic<PortalResetStatus> s_reset{PortalResetStatus::IDLE};
    QueueHandle_t s_queue = nullptr;
    portMUX_TYPE s_motor_calibration_lock = portMUX_INITIALIZER_UNLOCKED;
    PortalMotorCalibrationState s_motor_calibration_state{};

    void set_motor_calibration_state(const PortalMotorCalibrationState& state)
    {
        portENTER_CRITICAL(&s_motor_calibration_lock);
        s_motor_calibration_state = state;
        portEXIT_CRITICAL(&s_motor_calibration_lock);
    }
}

// The HTTP task waits for the main loop to finish NVS writes before replying.
PortalResetStatus request_portal_reset(bool shipment)
{
    if (s_reset == PortalResetStatus::PENDING || s_reset == PortalResetStatus::COMPLETE)
        return PortalResetStatus::PENDING;
    PortalCommand command{};
    command.type = PortalCommandType::FACTORY_RESET;
    command.enabled = shipment;
    s_reset = PortalResetStatus::PENDING;
    if (!enqueue_portal_command(command)) {
        s_reset = PortalResetStatus::IDLE;
        return PortalResetStatus::IDLE;
    }
    const uint32_t start = millis();
    while (s_reset == PortalResetStatus::PENDING && millis() - start < config::utilities::PORTAL_RESET_WAIT_MS)
        delay(10);
    return s_reset.load();
}

bool setup_portal_commands()
{
    if (s_queue) return true;
    s_queue = xQueueCreate(8, sizeof(PortalCommand));
    return s_queue != nullptr;
}

bool enqueue_portal_command(const PortalCommand& command)
{
    if (is_shipment_finalization_mode()) return false;
    return s_queue && xQueueSend(s_queue, &command, 0) == pdTRUE;
}

PortalMotorCalibrationState get_portal_motor_calibration_state()
{
    PortalMotorCalibrationState state;
    portENTER_CRITICAL(&s_motor_calibration_lock);
    state = s_motor_calibration_state;
    portEXIT_CRITICAL(&s_motor_calibration_lock);
    return state;
}

bool mark_portal_motor_calibration_queued(MotorCalibrationScope scope, uint32_t duration_ms)
{
    PortalMotorCalibrationState state = get_portal_motor_calibration_state();
    if (state.status == PortalMotorCalibrationStatus::QUEUED ||
        state.status == PortalMotorCalibrationStatus::RUNNING) return false;
    state.status = PortalMotorCalibrationStatus::QUEUED;
    state.scope = scope;
    state.result = {};
    state.result.duration_ms = duration_ms;
    ++state.revision;
    set_motor_calibration_state(state);
    return true;
}

void cancel_portal_motor_calibration_queue()
{
    PortalMotorCalibrationState state = get_portal_motor_calibration_state();
    if (state.status != PortalMotorCalibrationStatus::QUEUED) return;
    state.status = PortalMotorCalibrationStatus::FAILED;
    ++state.revision;
    set_motor_calibration_state(state);
}

void process_portal_commands()
{
    if (!s_queue) return;
    // Let the HTTP response leave before restarting, without blocking the main loop.
    static bool reboot_pending = false;
    static uint32_t reboot_requested_ms = 0;
    if (reboot_pending && millis() - reboot_requested_ms >= config::utilities::PORTAL_REBOOT_DELAY_MS)
    {
        reboot_pending = false;
        reboot_controller();
    }
    PortalCommand command{};
    while (xQueueReceive(s_queue, &command, 0) == pdTRUE)
    {
        bool saved = false;
        switch (command.type)
        {
            case PortalCommandType::SET_SLEEPY_HEADLIGHTS:
                saved = set_sleepy_eye_mode_with_headlights_allowed(command.enabled); break;
            case PortalCommandType::SET_SLEEPY_OVERRIDE:
                // Disabled position controls are omitted when saving other pop-up settings.
                saved = set_sleepy_eye_position_override(command.enabled,
                    command.enabled ? command.values8[0] : get_sleepy_eye_position_override()); break;
            case PortalCommandType::SET_POP_UP_RUNTIME:
                saved = set_pop_up_min_state_persist_ms(command.values32[0]) &&
                        set_pop_up_sensing_delay_us(command.values32[1]) &&
                        set_wink_queue_settings(command.enabled, command.values8[0]); break;
            case PortalCommandType::SET_POP_UP_TIMEOUT:
                saved = are_pop_ups_idle_or_timed_out() && set_pop_up_timeout_ms(command.values32[0]); break;
            case PortalCommandType::SET_LIGHT_SWITCH_DELAYS:
                saved = set_light_switch_head_delay_ms(command.values32[0]) &&
                        set_light_switch_off_delay_ms(command.values32[1]); break;
            case PortalCommandType::SET_ALIGNMENT:
            case PortalCommandType::SET_BRIGHTNESS: {
                auto settings = get_adjustments_configuration();
                if (command.type == PortalCommandType::SET_ALIGNMENT) {
                    settings.lh_sleepy_eye_offset_ms = static_cast<int16_t>(command.values32[1]);
                    if (command.values8[1]) settings.rh_software = command.enabled;
                    if (!command.values8[1] || command.enabled)
                        settings.rh_sleepy_eye_offset_ms = static_cast<int16_t>(command.values32[0]);
                } else {
                    if (command.values8[1]) settings.led_software = command.enabled;
                    if (!command.values8[1] || command.enabled)
                        settings.illumination_brightness_percent = command.values8[0];
                }
                saved = save_adjustments_configuration(settings);
                break;
            }
            case PortalCommandType::SET_REMOTE_HEADLIGHTS:
                saved = set_remote_inputs_with_headlights_allowed(command.enabled); break;
            case PortalCommandType::SET_REMOTE_MAPPING:
                saved = set_remote_input_pin_mapping({command.values8[0], command.values8[1], command.values8[2], command.values8[3]}); break;
            case PortalCommandType::SET_REMOTE_ACTIONS:
                saved = set_remote_input_action_mapping({{
                    static_cast<RemoteInputAction>(command.values8[0]),
                    static_cast<RemoteInputAction>(command.values8[1]),
                    static_cast<RemoteInputAction>(command.values8[2]),
                    static_cast<RemoteInputAction>(command.values8[3])}}); break;
            case PortalCommandType::START_REMOTE_PAIRING:
                saved = start_remote_module_pairing(); break;
            case PortalCommandType::SET_REMOTE_MODULE_INSTALLED:
                saved = set_remote_module_installed(command.enabled); break;
            case PortalCommandType::PREVIEW_ILLUMINATION:
                preview_illumination(command.values8[0], command.enabled);
                continue; // RAM only, no configuration save.
            case PortalCommandType::SET_ILLUMINATION_REPORTING:
                saved = set_illumination_fault_reporting_enabled(command.enabled); break;
            case PortalCommandType::SET_STALL_PROTECTION:
                saved = are_pop_ups_idle_or_timed_out() && save_motor_stall_protection_config({command.enabled, command.values_float[0], command.values32[0], command.values32[1]}); break;
            case PortalCommandType::SET_POWER_CONFIGURATION: {
                if (!is_two_stage_remote_sleep_supported()) {
                    saved = set_idle_time_to_power_off_seconds(command.values32[0]);
                    break;
                }
                PowerConfiguration configuration{};
                configuration.idle_timeout_s = command.values32[0];
                configuration.initial_stage_duration_s = command.values32[1];
                configuration.wake_evaluation_s = command.values32[2];
                configuration.remote_radio.polling_interval_ms = command.values32[3];
                configuration.remote_radio.receiver_mode =
                    static_cast<RemoteSleepReceiverMode>(command.values8[0]);
                configuration.remote_radio.rx_time = command.values8[1];
                configuration.remote_radio.calibrate_every_fourth_wake = command.values8[2] != 0;
                configuration.two_stage_remote_sleep_enabled = command.values8[3] != 0;
                configuration.remote_radio.initial_carrier_threshold_dbm =
                    static_cast<int8_t>(command.values8[4]);
                configuration.remote_radio.long_term_carrier_threshold_dbm =
                    static_cast<int8_t>(command.values8[5]);
                saved = save_power_configuration(configuration);
                break;
            }
            case PortalCommandType::SET_BATTERY_CALIBRATION:
                saved = write_battery_voltage_calibration(command.values_float[0], command.values_float[1]); break;
            case PortalCommandType::RUN_MOTOR_CURRENT_CALIBRATION: {
                PortalMotorCalibrationState state = get_portal_motor_calibration_state();
                state.status = PortalMotorCalibrationStatus::RUNNING;
                set_motor_calibration_state(state);
                MotorCurrentCalibrationResult result{};
                const MotorCalibrationScope scope = static_cast<MotorCalibrationScope>(command.values8[0]);
                saved = are_pop_ups_idle_or_timed_out() &&
                    calibrate_motor_current(
                        scope,
                        command.values32[0],
                        scope == MotorCalibrationScope::RH ? &result : nullptr,
                        scope == MotorCalibrationScope::LH ? &result : nullptr);
                if (!saved && !result.reason) result.reason = "pop_ups_not_idle";
                state = get_portal_motor_calibration_state();
                state.scope = scope;
                state.result = result;
                state.status = saved ? PortalMotorCalibrationStatus::COMPLETE : PortalMotorCalibrationStatus::FAILED;
                ++state.revision;
                set_motor_calibration_state(state);
                break;
            }
            case PortalCommandType::SAVE_MOTOR_CURRENT_CALIBRATION:
                saved = are_pop_ups_idle_or_timed_out() &&
                    save_motor_current_calibration(MotorCalibrationScope::RH, command.values_float[0], 0.0f) &&
                    save_motor_current_calibration(MotorCalibrationScope::LH, command.values_float[1], 0.0f);
                break;
            case PortalCommandType::SAVE_TIMING_CALIBRATION: {
                if (command.enabled) {
                    RH_POP_UP.timing_calibration.clear();
                    LH_POP_UP.timing_calibration.clear();
                } else {
                    constexpr uint8_t bucket_count =
                        config::pop_up::timing_calibration::MAX_BATTERY_VOLTAGE_DV -
                        config::pop_up::timing_calibration::MIN_BATTERY_VOLTAGE_DV + 1;
                    for (uint8_t index = 0; index < bucket_count; ++index) {
                        const float voltage = static_cast<float>(
                            config::pop_up::timing_calibration::MIN_BATTERY_VOLTAGE_DV + index) / 10.0f;
                        if ((command.values64[0] & (UINT64_C(1) << index)) != 0)
                            (void)RH_POP_UP.timing_calibration.remove_sample(voltage);
                        if ((command.values64[1] & (UINT64_C(1) << index)) != 0)
                            (void)LH_POP_UP.timing_calibration.remove_sample(voltage);
                    }
                }
                const bool rh_saved = RH_POP_UP.timing_calibration.save_to_preferences(RH_PREFS);
                const bool lh_saved = LH_POP_UP.timing_calibration.save_to_preferences(LH_PREFS);
                saved = rh_saved && lh_saved;
                break;
            }
            case PortalCommandType::SAVE_MANUFACTURING_IDENTITY:
                saved = save_manufacture_data_once(
                    command.manufacture_date,
                    command.product_serial,
                    command.board_serial,
                    command.board_revision,
                    command.intended_car);
                break;
            case PortalCommandType::SET_WIFI_ENABLED:
                saved = save_wifi_enabled_configuration(command.enabled); break;
            case PortalCommandType::SET_WIFI_PASSWORD:
                saved = save_wifi_password_configuration(command.text); break;
            case PortalCommandType::CLEAR_ERRORS:
                saved = error_log_manager.clear_error_log_entries();
                if (saved) {
                    RH_POP_UP.reset_timeout();
                    LH_POP_UP.reset_timeout();
                    clear_motor_stall_faults();
                    set_led_state(LedId::ERROR_LED, false);
                }
                break;
            case PortalCommandType::REBOOT:
                if (!reboot_pending) reboot_requested_ms = millis();
                reboot_pending = true;
                continue;
            case PortalCommandType::FACTORY_RESET:
                saved = apply_factory_reset(command.enabled ? ResetMode::SHIPMENT : ResetMode::SETTINGS);
                s_reset = saved ? PortalResetStatus::COMPLETE : PortalResetStatus::FAILED;
                if (saved) {
                    Serial.flush();
                    delay(config::utilities::PORTAL_REBOOT_DELAY_MS);
                    ESP.restart();
                }
                break;
            case PortalCommandType::FINALIZE_FOR_SHIPMENT:
                saved = finalize_for_shipment();
                break;
        }
        LOG("Portal configuration command %u %s.", static_cast<unsigned>(command.type), saved ? "saved" : "rejected");
    }
}
#else
bool setup_portal_commands() { return false; }
bool enqueue_portal_command(const PortalCommand&) { return false; }
void process_portal_commands() {}
PortalMotorCalibrationState get_portal_motor_calibration_state() { return {}; }
bool mark_portal_motor_calibration_queued(MotorCalibrationScope, uint32_t) { return false; }
void cancel_portal_motor_calibration_queue() {}
#endif
