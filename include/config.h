#pragma once

#include <cstdint>
#include <Arduino.h>
#include "board_config.h"
#include "config/wifi_config.h"


namespace config 
{
    namespace sleepy_knob {
        constexpr int S3_THRESHOLDS[] = {2991, 1560, 1075, 821, 663, 553};
        constexpr int CLASSIC_THRESHOLDS[] = {2989, 1543, 1028, 755, 590, 473};
#if defined(CONFIG_IDF_TARGET_ESP32S3) || defined(POPUP_CONTROLLER_BOARD_REV_E_ESP32_S3) || defined(POPUP_CONTROLLER_BOARD_REV_F_ESP32_S3)
        static constexpr auto& THRESHOLDS = S3_THRESHOLDS;
#else
        static constexpr auto& THRESHOLDS = CLASSIC_THRESHOLDS;
#endif
    }

    namespace shipment_test {
        constexpr uint32_t REMOTE_WAKE_US = 250000;
        constexpr uint32_t TRACE_MS = 10000;
        constexpr unsigned TRACE_FRAMES = 24;
        constexpr unsigned KNOB_BATCHES = 16;
        constexpr uint32_t LEASE_MS = 5000;
        constexpr uint32_t SAMPLE_MS = 25;
        constexpr uint32_t HOLD_MS = 100;
        constexpr uint32_t KNOB_MS = 200;
    }

    namespace wifi {
#if defined(POPUP_CONTROLLER_BOARD_REV_E) || defined(POPUP_CONTROLLER_BOARD_REV_E_ESP32_S3)
        constexpr int8_t MAX_TX_POWER_QUARTER_DBM = 16.5 * 4;
#else
        constexpr int8_t MAX_TX_POWER_QUARTER_DBM = 0; // Keep the driver default.
#endif
#ifdef POPUP_CONTROLLER_WIFI_BENCH_DIAGNOSTICS
        constexpr uint32_t BENCH_START_DELAY_MS = 2000;
#endif
    }

    constexpr uint32_t REMOTE_INPUT_SAMPLE_MS = 10;
    constexpr uint32_t REMOTE_INPUT_DEBOUNCE_MS = 20;
    constexpr uint32_t REMOTE_BUTTON_RELEASE_GAP_MS = 250;

    // --------- Pop-up configuration ---------- 
    namespace pop_up
    {
        constexpr uint8_t  DEFAULT_QUEUED_WINKS             = 2;
        constexpr bool     DEFAULT_WINK_QUEUE_ENABLED       = true;
        constexpr uint8_t  MAX_QUEUED_WINKS                 = 5;
        constexpr uint32_t TIMEOUT_MS                       = 2500;
        constexpr uint32_t TIMEOUT_MIN_MS                   = 1000;
        constexpr uint32_t TIMEOUT_MAX_MS                   = 5000;
        constexpr uint32_t FORCE_POLL_PERIOD_MS             = 5000;
        constexpr uint32_t SENSING_DELAY_US                 = 1000;
        constexpr uint32_t MIN_STATE_PERSIST_MS             = 5;
        constexpr bool     ACTIVE_LOW_DRIVE                 = false;
        constexpr uint32_t DELAY_TO_GO_DOWN_MS              = 200;
        constexpr uint32_t DELAY_TO_GO_UP_MS                = 100;
        constexpr uint32_t LIGHT_SWITCH_DELAY_MIN_MS        = 100;
        constexpr uint32_t LIGHT_SWITCH_DELAY_MAX_MS        = 5000;
        constexpr int16_t  SLEEPY_EYE_OFFSET_MAX_MS         = 50;
        constexpr uint8_t  SLEEPY_EYE_POSITION_MIN          = 0;
        constexpr uint8_t  SLEEPY_EYE_POSITION_MAX          = 6;
        constexpr uint8_t  DEFAULT_SLEEPY_EYE_POSITION_OVERRIDE = 3;

        namespace timing_calibration
        {
            constexpr uint16_t    MIN_BATTERY_VOLTAGE_DV    = 110;      // 11.0 V
            constexpr uint16_t    MAX_BATTERY_VOLTAGE_DV    = 150;      // 15.0 V
            constexpr uint16_t    MIN_DOWN_TIME_MS          = 300;
            constexpr uint16_t    MAX_DOWN_TIME_MS          = 1000;
            constexpr uint16_t    DEFAULT_DOWN_TIME_MS      = 600;
            constexpr const char* PREFERENCES_KEY           = "dt_tbl"; // use separate Preferences namespaces per pop-up
        }

        namespace braking
        {
            constexpr uint32_t FREQUENCY_HZ                 = 20'000;
            constexpr uint8_t  LEDC_CHANNEL_RH              = 0;
            constexpr uint8_t  LEDC_CHANNEL_LH              = 1;
            constexpr uint8_t  PWM_RESOLUTION_BITS          = 10;
            constexpr float    TARGET_DUTY_CYCLE_RATIO      = 1.00f;
            constexpr uint32_t BRAKING_TIME_US              = 0;
            constexpr uint32_t STEP_PERIOD_US               = 250;
            constexpr uint32_t HOLD_TIME_MS                 = 3000; //200;
            constexpr uint32_t DEAD_TIME_MS                 = 10;
        }
    }

    namespace utilities
    {
        constexpr uint32_t PORTAL_RESET_WAIT_MS = 10000;
        constexpr uint32_t PORTAL_REBOOT_DELAY_MS = 500;
        constexpr uint32_t FAULT_QUALIFICATION_MS             = 200;
        namespace diagnostics
        {
            constexpr const char* NAMESPACE = "diag_tests";
            constexpr uint32_t RECORD_MS = 30000;
            constexpr uint32_t GRACE_MS = 60000;
            constexpr uint16_t MAX_EVENTS = 1024;
        }
        constexpr const char*   ERROR_LOG_NAMESPACE             = "error_log";
        constexpr const char*   STATISTICAL_LOG_NAMESPACE       = "statistics";
        constexpr const char*   MANUFACTURING_NAMESPACE         = "mfg_data";
        constexpr const char*   CALIBRATION_NAMESPACE           = "calibrations";
        constexpr const char*   FAULT_CONFIGURATION_NAMESPACE   = "fault_cfg";
        constexpr uint8_t       BATTERY_VOLTAGE_AVERAGE_SAMPLES = 8;
        constexpr uint8_t       BATTERY_TIMING_PROFILE_RUNS     = 8;
        constexpr float         BENCH_MODE_MAX_BATTERY_V        = 7.0f;  // Below this, treat supply as USB/bench rather than car battery.

        namespace error_history
        {
            constexpr const char* FORMAT_KEY = "grouped";
            constexpr const char* GROUP_KEYS[] = {"grp0", "grp1", "grp2", "grp3", "grp4", "grp5", "grp6", "grp7"};
        }

        namespace statistics
        {
            constexpr uint32_t MOTOR_STATS_FLUSH_MS = 30'000;
            constexpr uint32_t RETRY_MS = 5'000;
            // Total runtime counter is persisted at this interval to reduce flash wear.
            constexpr uint32_t RUNTIME_FLUSH_SECONDS            = 600; // 10 minutes
        }
        
        namespace calibration_keys
        {
            constexpr const char* BAT_VOLTAGE_CONSTANT_A        = "bat_v_a";
            constexpr const char* BAT_VOLTAGE_CONSTANT_B        = "bat_v_b";

        }
    }

    namespace persistence
    {
        constexpr const char* ADJUSTMENTS_NAMESPACE     = "adjustments";
        constexpr const char* SLEEPY_EYE_NAMESPACE       = "sleepy_cfg";
        constexpr const char* WINK_QUEUE_KEY             = "wink_queue";
        constexpr const char* POP_UP_RUNTIME_NAMESPACE   = "popup_cfg";
        constexpr const char* POWER_NAMESPACE            = "power_cfg";
        constexpr const char* REMOTE_INPUT_NAMESPACE     = "remote_in";
        constexpr const char* REMOTE_ACTION_NAMESPACE    = "remote_action";
        constexpr const char* REMOTE_RADIO_NAMESPACE     = "remote_radio";
    }

    namespace adjustments
    {
        constexpr const char* LED_SOFTWARE_KEY = "led_software";
        constexpr const char* RH_SOFTWARE_KEY = "rh_software";
        constexpr uint32_t POT_SAMPLE_INTERVAL_MS = 500;
        constexpr uint32_t ILLUMINATION_PREVIEW_MS = 5000;
        constexpr uint8_t DEFAULT_ILLUMINATION_BRIGHTNESS_PERCENT = 100;
        constexpr uint8_t MIN_ILLUMINATION_BRIGHTNESS_PERCENT = 0;
        constexpr uint8_t MAX_ILLUMINATION_BRIGHTNESS_PERCENT = 100;
        constexpr int16_t DEFAULT_SLEEPY_EYE_OFFSET_MS = 0;
    }

    namespace motors
    {
        namespace drv8243
        {
            constexpr uint32_t BENCH_POWER_POLL_MS              = 50;
            constexpr float BENCH_POWER_OFF_V                  = 5.0f;
            constexpr uint32_t PWM_FREQUENCY_HZ                 = 1000;
            constexpr uint8_t  PWM_RESOLUTION_BITS              = 8;
            constexpr uint8_t  LEDC_CHANNEL_RH                  = 2;
            constexpr uint8_t  LEDC_CHANNEL_LH                  = 3;

            constexpr uint32_t NSLEEP_RESET_PULSE_US            = 30;
            constexpr uint32_t DRIVER_READY_DELAY_MS            = 2;

            constexpr float ADC_REFERENCE_V                     = 3.3f;
            constexpr float ADC_MAX_RAW                         = 4095.0f;
            constexpr float IPROPI_SCALING_A_PER_A              = 3070.0f;
            constexpr float IPROPI_TO_GND_OHMS                  = 1000.0f;
            constexpr float IPROPI_TO_ADC_OHMS                  = 22000.0f;
            constexpr float ADC_TO_GND_OHMS                     = 22000.0f;

            constexpr bool SAFE_START_ENABLED                   = true;
            constexpr float SAFE_START_DUTY_PERCENT             = 100.0f;
            constexpr uint32_t SAFE_START_DURATION_MS           = 200;

            constexpr float STALL_CURRENT_A                     = 5.0f;
            constexpr uint32_t STALL_DURATION_MS                = 200;
            constexpr uint32_t STALL_STARTUP_BLANKING_MS        = 200;
            constexpr bool     STALL_PROTECTION_ENABLED         = true;
            constexpr float    STALL_MIN_CURRENT_A              = 0.5f;
            constexpr float    STALL_MAX_CURRENT_A              = 20.0f;
            constexpr uint32_t STALL_MIN_DURATION_MS            = 1;
            constexpr uint32_t STALL_MAX_DURATION_MS            = 2500;
            constexpr uint32_t STALL_MAX_STARTUP_BLANKING_MS    = 2500;
            constexpr const char* STALL_CONFIG_NAMESPACE        = "motor_stall";
            constexpr const char* STALL_CONFIG_KEY              = "config";

            constexpr const char* CURRENT_CALIBRATION_NAMESPACE = "motor_cal";
            constexpr const char* RH_CURRENT_SCALE_KEY         = "rh_scale";
            constexpr const char* RH_CURRENT_OFFSET_KEY        = "rh_off";
            constexpr const char* LH_CURRENT_SCALE_KEY         = "lh_scale";
            constexpr const char* LH_CURRENT_OFFSET_KEY        = "lh_off";
            constexpr uint32_t CALIBRATION_DURATION_MS          = 1500;
            constexpr uint32_t CALIBRATION_SAMPLE_PERIOD_MS     = 100;
            constexpr uint32_t CALIBRATION_SETTLE_MS            = 100;
            constexpr uint32_t CURRENT_TEST_DURATION_MS         = 2000;
            constexpr uint32_t CURRENT_TEST_MAX_DURATION_MS     = 10000;
            constexpr uint32_t CURRENT_TEST_SAMPLE_PERIOD_MS    = 1;
            constexpr uint32_t CURRENT_TEST_REPORT_PERIOD_MS    = 100;
        }

        namespace drv8873
        {
            constexpr uint32_t PWM_FREQUENCY_HZ                 = 1000;
            constexpr uint8_t  PWM_RESOLUTION_BITS              = 8;
            constexpr uint8_t  LEDC_CHANNEL_RH                  = 2;
            constexpr uint8_t  LEDC_CHANNEL_LH                  = 3;
            constexpr uint32_t NSLEEP_RESET_PULSE_US            = 30;
            constexpr uint32_t DRIVER_READY_DELAY_MS            = 2;
            constexpr float ADC_REFERENCE_V                     = 3.3f;
            constexpr float ADC_MAX_RAW                         = 4095.0f;
            constexpr float IPROPI_SCALING_A_PER_A              = 1100.0f;
            constexpr float IPROPI_TO_GND_OHMS                  = 330.0f;
            constexpr float IPROPI_TO_ADC_OHMS                  = 22100.0f;
            constexpr float ADC_TO_GND_OHMS                     = 22100.0f;
            constexpr bool SAFE_START_ENABLED                   = true;
            constexpr float SAFE_START_DUTY_PERCENT             = 100.0f;
            constexpr uint32_t SAFE_START_DURATION_MS           = 200;
            constexpr float STALL_CURRENT_A                     = 5.0f;
            constexpr uint32_t STALL_DURATION_MS                = 200;
            constexpr uint32_t STALL_STARTUP_BLANKING_MS        = 200;
            constexpr bool STALL_PROTECTION_ENABLED             = true;
        }
    }
}
