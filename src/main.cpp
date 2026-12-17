#include <Arduino.h>

#include "config.h"
#include "services/commands/commands.h"
#include "services/diagnostics/diagnostics.h"
#include "services/inputs/inputs_manager.h"
#include "services/inputs/light_switch_service.h"
#include "services/inputs/register_inputs.h"
#include "services/inputs/logic/debug_button.h"
#include "services/inputs/remote_input_actions.h"
#include "services/io/i2c_bus.h"
#include "services/io/io_expanders.h"
#include "services/io/leds.h"
#include "services/io/motors.h"
#include "services/io/power.h"
#include "services/io/remote_module.h"
#include "services/logging/logging.h"
#include "services/maintenance/shipment_finalization.h"
#include "services/pop_up_control/pop_up_control.h"
#include "services/utilities/controller_status.h"
#include "services/utilities/temperature.h"
#include "services/utilities/utilities.h"
#include "services/wifi/wifi_service.h"

#ifndef BUILD_VERSION
#define BUILD_VERSION "dev"
#endif

#ifndef BUILD_TIMESTAMP
#define BUILD_TIMESTAMP "unknown"
#endif

namespace {
    void set_shared_sleep_pin_high_early()
    {
        if (!config::features::HAS_DRV8243_MOTOR_DRIVER)
        {
            return;
        }

        digitalWrite(config::pins::motor_driver::SHARED_SLEEP_PIN, HIGH);
        pinMode(config::pins::motor_driver::SHARED_SLEEP_PIN, OUTPUT);
    }

    void setup_shared_sleep_pin()
    {
        if (!config::features::HAS_DRV8243_MOTOR_DRIVER)
        {
            return;
        }

        set_shared_sleep_pin_high_early();
        LOG("Shared SLEEP/nSLEEP GPIO %u set HIGH.", static_cast<unsigned>(config::pins::motor_driver::SHARED_SLEEP_PIN));
    }
}

void setup()
{
    setup_power();
    set_shared_sleep_pin_high_early();

    Serial.begin(115200);

    initialize_logging(BUILD_VERSION, BUILD_TIMESTAMP);
    LOG("Running %s firmware (%s).", config::board::HARDWARE_REVISION, config::board::ID);

    setup_shared_sleep_pin();
    setup_i2c_bus();
    setup_remote_module();
    setup_io_expanders();
    setup_pop_ups();
    setup_leds();
    restore_sleepy_eye_mode_indicator();
    register_inputs();

    const float battery_voltage = read_battery_voltage();
    const bool bench_mode_enabled = initialize_controller_bench_mode(battery_voltage);
    log_startup_summary(battery_voltage, bench_mode_enabled);
    setup_temperature();
    setup_wifi_service();

    LOG("Firmware startup complete.");
}

void loop()
{
    const uint32_t now_ms = millis();

    update_external_expander_runtime_state();
    if (is_controller_bench_mode_enabled())
    {
        update_bench_motor_power(now_ms);
    }
    update_fault_expander_runtime_state();
    inputs_manager.sample_inputs(now_ms);
    if (config::features::HAS_DEBUG_BUTTON)
    {
        debug_button_update(now_ms);
    }

    if (is_shipment_finalization_mode())
    {
        update_wifi_service(false, true, LightSwitchState::OFF, 0);
        update_commands();
        return;
    }

    update_remote_module();
    diagnostics_update();
    update_wifi_service(
        is_controller_bench_mode_enabled(),
        false,
        get_light_switch_state(),
        get_light_switch_state_time(now_ms));
    if (!is_controller_bench_mode_enabled())
    {
        inputs_manager.run_tasks(now_ms);
        update_remote_module_inputs();
        update_pop_ups();
        update_remote_input_registration();
        check_idle_time();
    }

    update_bench_mode_led_indicator(now_ms);
    update_leds();
    statistics_manager.update_runtime(are_pop_ups_idle_or_timed_out());
    update_commands();
}
