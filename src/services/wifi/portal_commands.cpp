#include "services/wifi/portal_commands.h"

#include "config.h"

#if POPUP_CONTROLLER_FEATURE_WIFI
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
#include "services/pop_up_control/pop_up_control.h"
#include "services/utilities/controller_status.h"
#include "services/utilities/utilities.h"
#include "services/wifi/wifi_identity.h"

namespace { QueueHandle_t s_queue = nullptr; }

bool setup_portal_commands()
{
    if (s_queue) return true;
    s_queue = xQueueCreate(8, sizeof(PortalCommand));
    return s_queue != nullptr;
}

bool enqueue_portal_command(const PortalCommand& command)
{
    return s_queue && xQueueSend(s_queue, &command, 0) == pdTRUE;
}

void process_portal_commands()
{
    if (!s_queue) return;
    PortalCommand command{};
    while (xQueueReceive(s_queue, &command, 0) == pdTRUE)
    {
        bool saved = false;
        switch (command.type)
        {
            case PortalCommandType::SET_SLEEPY_HEADLIGHTS:
                saved = set_sleepy_eye_mode_with_headlights_allowed(command.enabled); break;
            case PortalCommandType::SET_SLEEPY_OVERRIDE:
                saved = set_sleepy_eye_position_override(command.enabled, command.values8[0]); break;
            case PortalCommandType::SET_POP_UP_RUNTIME:
                saved = set_pop_up_min_state_persist_ms(command.values32[0]) &&
                        set_pop_up_sensing_delay_us(command.values32[1]); break;
            case PortalCommandType::SET_LIGHT_SWITCH_DELAYS:
                saved = set_light_switch_head_delay_ms(command.values32[0]) &&
                        set_light_switch_off_delay_ms(command.values32[1]); break;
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
            case PortalCommandType::SET_ILLUMINATION_REPORTING:
                saved = set_illumination_fault_reporting_enabled(command.enabled); break;
            case PortalCommandType::SET_STALL_PROTECTION:
                saved = are_pop_ups_idle_or_timed_out() && save_motor_stall_protection_config({command.enabled, command.values_float[0], command.values32[0], command.values32[1]}); break;
            case PortalCommandType::SET_IDLE_TIMEOUT:
                saved = set_idle_time_to_power_off_seconds(command.values32[0]); break;
            case PortalCommandType::SET_FORCED_BENCH:
                saved = save_forced_bench_mode_configuration(command.enabled); break;
            case PortalCommandType::SET_BATTERY_CALIBRATION:
                saved = write_battery_voltage_calibration(command.values_float[0], command.values_float[1]); break;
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
        }
        LOG("Portal configuration command %u %s.", static_cast<unsigned>(command.type), saved ? "saved" : "rejected");
    }
}
#else
bool setup_portal_commands() { return false; }
bool enqueue_portal_command(const PortalCommand&) { return false; }
void process_portal_commands() {}
#endif
