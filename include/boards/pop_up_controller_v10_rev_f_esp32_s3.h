#pragma once

#include <Arduino.h>
#include <cstdint>
#include "services/io/types/io_expander_pin.h"

#define POPUP_CONTROLLER_BOARD_USES_DRV8243_MOTOR_DRIVER 1
#define POPUP_CONTROLLER_BOARD_USES_DRV8873_MOTOR_DRIVER 1
#define POPUP_CONTROLLER_BOARD_USES_FAULT_EXPANDER 1
#define POPUP_CONTROLLER_BOARD_USES_LOCAL_TCA6408A 1
#define POPUP_CONTROLLER_BOARD_REPORTS_TEMPERATURE_SENSOR_FAULTS 0
#define POPUP_CONTROLLER_BOARD_USES_EXTERNAL_REMOTE_MODULE 1
#define POPUP_CONTROLLER_BOARD_SUPPORTS_TWO_STAGE_REMOTE_SLEEP 1
#define POPUP_CONTROLLER_FEATURE_WIFI 1
#define POPUP_CONTROLLER_FEATURE_WEB_OTA 1
#define POPUP_CONTROLLER_FEATURE_DEBUG_BUTTON 1

namespace config {
namespace board {
constexpr const char* ID = "pop-up-controller-v10-rev-f-esp32-s3";
constexpr const char* DISPLAY_NAME = "Pop-up Controller V10 Revision F ESP32-S3";
constexpr const char* HARDWARE_REVISION = "Revision F ESP32-S3";
}
namespace features {
constexpr bool HAS_AUX_OUTPUT = false;
constexpr bool HAS_AUX_INPUT = false;
constexpr bool HAS_ONBOARD_REMOTE_RECEIVER = false;
constexpr bool HAS_POWER_LATCH = false;
constexpr bool HAS_DEEP_SLEEP_WAKE = true;
constexpr bool HAS_EXTERNAL_REMOTE_EXPANDER = true;
constexpr bool HAS_DRV8243_MOTOR_DRIVER = true; // Shared modern-driver service path.
constexpr bool HAS_DRV8873_MOTOR_DRIVER = true;
constexpr bool HAS_LOCAL_IO_EXPANDER = true;
constexpr bool HAS_FAULT_EXPANDER = true;
constexpr bool HAS_LOCAL_TCA6408A = true;
constexpr bool HAS_NATIVE_BATTERY_ADC = true;
constexpr bool HAS_LED_ADJUST_POT = false;
constexpr bool HAS_SINGLE_TEMPERATURE_SENSOR = true;
constexpr bool HAS_DUAL_TEMPERATURE_SENSORS = false;
constexpr bool HAS_RH_POP_UP_OFFSET_POT = false;
constexpr bool HAS_WIFI = POPUP_CONTROLLER_FEATURE_WIFI;
constexpr bool HAS_WEB_OTA = POPUP_CONTROLLER_FEATURE_WEB_OTA;
constexpr bool HAS_DEBUG_BUTTON = POPUP_CONTROLLER_FEATURE_DEBUG_BUTTON;
constexpr bool HAS_EXTERNAL_REMOTE_MODULE = true;
}
namespace hardware {
constexpr bool MAIN_DIGITAL_LEDS_ACTIVE_LOW = true;
namespace battery_voltage {
constexpr float DIVIDER_TOP_OHMS = 1'000'000.0f;
constexpr float DIVIDER_BOTTOM_OHMS = 100'000.0f;
constexpr float DIVIDER_SCALE = 11.0f;
}
namespace temperature {
enum class SensorDriver : uint8_t { None, Lm75Compatible, Tmp112 };
constexpr bool HAS_AMBIENT_SENSOR = false;
constexpr bool HAS_HOTSPOT_SENSOR = true;
constexpr uint8_t AMBIENT_SENSOR_ADDRESS = 0x00;
constexpr uint8_t HOTSPOT_SENSOR_ADDRESS = 0x49;
constexpr SensorDriver AMBIENT_SENSOR_DRIVER = SensorDriver::None;
constexpr SensorDriver HOTSPOT_SENSOR_DRIVER = SensorDriver::Tmp112;
}
}
namespace pins {
// GPIO19 and GPIO20 are reserved for native USB D-/D+.
constexpr gpio_num_t RH_SENSE_PIN = GPIO_NUM_21;
constexpr gpio_num_t RH_MOTOR_ON_PIN = GPIO_NUM_12;
constexpr gpio_num_t RH_MOTOR_BRAKE_PIN = GPIO_NUM_35;
constexpr gpio_num_t RH_CURRENT = GPIO_NUM_5;
constexpr gpio_num_t LH_SENSE_PIN = GPIO_NUM_14;
constexpr gpio_num_t LH_MOTOR_ON_PIN = GPIO_NUM_36;
constexpr gpio_num_t LH_MOTOR_BRAKE_PIN = GPIO_NUM_48;
constexpr gpio_num_t LH_CURRENT = GPIO_NUM_4;
constexpr gpio_num_t UP_INPUT_PIN = GPIO_NUM_47;
constexpr gpio_num_t DOWN_INPUT_PIN = GPIO_NUM_13;
constexpr bool POSITION_INPUT_ACTIVE_LOW = true;
constexpr gpio_num_t BATTERY_VOLTAGE_PIN = GPIO_NUM_17;
constexpr gpio_num_t SLEEPY_EYE_KNOB_PIN = GPIO_NUM_8;
namespace buttons {
constexpr gpio_num_t SLEEPY_EYE_BUTTON_PIN = GPIO_NUM_7;
constexpr gpio_num_t RH_BUTTON_PIN = GPIO_NUM_NC;
constexpr gpio_num_t LH_BUTTON_PIN = GPIO_NUM_NC;
constexpr gpio_num_t BH_BUTTON_PIN = GPIO_NUM_NC;
constexpr gpio_num_t TOGGLE_BUTTON_PIN = GPIO_NUM_NC;
}
constexpr gpio_num_t LIGHT_SWITCH_UP_PIN = GPIO_NUM_15;
constexpr gpio_num_t LIGHT_SWITCH_HOLD_PIN = GPIO_NUM_16;
constexpr gpio_num_t ILLUMINATION_ON_PIN = GPIO_NUM_11;
namespace power {
constexpr gpio_num_t POWER_LATCH_PIN = GPIO_NUM_NC;
constexpr gpio_num_t DEEP_SLEEP_WAKE_PIN = GPIO_NUM_18;
constexpr uint32_t IDLE_TIME_TO_POWER_OFF_S = 15 * 60;
constexpr uint32_t IDLE_COUNTDOWN_LOG_STEP_S = 30;
// Optional two-stage remote sleep. Setting this false preserves the current
// single-stage approximately -54 dBm WOR behavior.
constexpr bool TWO_STAGE_REMOTE_SLEEP_ENABLED = true;
constexpr uint32_t INITIAL_REMOTE_SLEEP_DURATION_S = 12u * 60u * 60u;
constexpr uint32_t REMOTE_WAKE_EVALUATION_S = 30u;
}
namespace motor_driver { constexpr gpio_num_t SHARED_SLEEP_PIN = GPIO_NUM_10; }
namespace i2c {
constexpr uint32_t FREQUENCY_HZ = 100'000;
constexpr uint16_t TIMEOUT_MS = 10;
constexpr gpio_num_t SDA = GPIO_NUM_37;
constexpr gpio_num_t SCL = GPIO_NUM_38;
}
namespace remote_module {
constexpr uint8_t IO_EXPANDER_I2C_ADDRESS = 0x41;
constexpr uint8_t PAIR_BUTTON_PIN = 0;
constexpr uint8_t PAIR_LED_PIN = 1;
constexpr uint8_t STATUS_LED_PIN = 2;
constexpr uint8_t DEBUG_LED_PIN = 3;
constexpr bool LED_ACTIVE_HIGH = true;
constexpr bool PAIR_BUTTON_ACTIVE_LOW = true;

// CC1101 four-wire SPI interface. Revision F originally routes GDO0 to the
// shared wake rail. The validated prototype bodge and next board revision use
// GDO2 for wake/carrier sense while retaining its active-low indicator LED.
constexpr gpio_num_t CC1101_SCLK = GPIO_NUM_42;
constexpr gpio_num_t CC1101_CS = GPIO_NUM_44; // ESP32-S3 RXD0; USB CDC is used by this target.
constexpr gpio_num_t CC1101_MISO = GPIO_NUM_2; // CC1101 GDO1/SO.
constexpr gpio_num_t CC1101_MOSI = GPIO_NUM_1;
constexpr uint32_t CC1101_SPI_FREQUENCY_HZ = 1'000'000;
constexpr uint32_t CC1101_READY_TIMEOUT_US = 2'000;
constexpr uint8_t CC1101_EXPECTED_PART_NUMBER = 0x00;
constexpr uint32_t HEALTH_CHECK_INTERVAL_MS = 5'000;
constexpr float SUSPEND_ERROR_FLASH_HZ = 5.0f;
constexpr uint32_t RESTORED_STATUS_FLASH_INTERVAL_MS = 100;
constexpr uint8_t RESTORED_STATUS_FLASH_COUNT = 3;
constexpr uint32_t PAIRING_TIMEOUT_MS = 15'000;
constexpr uint32_t PAIRING_BLINK_INTERVAL_MS = 500;
constexpr uint32_t PAIRED_BLINK_INTERVAL_MS = 100;
constexpr uint8_t PAIRED_BLINK_COUNT = 4;
constexpr uint32_t PAIRING_FAILED_LED_ON_MS = 5'000;
constexpr uint32_t PAIR_BUTTON_DEBOUNCE_MS = 40;
constexpr uint32_t RECEIVED_FRAME_LED_PULSE_MS = 50;
constexpr uint32_t RECEIVED_FRAME_LED_INTERVAL_MS = 150;
// Physical keyfob buttons 1..4, confirmed from the paired EV1527 transmitter.
constexpr uint8_t BUTTON_1_CODE = 0x08;
constexpr uint8_t BUTTON_2_CODE = 0x04;
constexpr uint8_t BUTTON_3_CODE = 0x02;
constexpr uint8_t BUTTON_4_CODE = 0x01;
// Initial Wake-on-Radio target. The WOR implementation will derive the
// closest supported CC1101 EVENT0 interval from this board-level setting.
constexpr uint32_t WOR_SAMPLE_INTERVAL_MS = 1'000;
}
namespace internal_expander {
constexpr uint8_t I2C_ADDRESS = 0x20;
constexpr IoExpanderPin BATTERY_VOLTAGE_PIN = IoExpanderPin::PIN_NC;
constexpr IoExpanderPin SLEEPY_EYE_LED_PIN = IoExpanderPin::PIN_4;
constexpr IoExpanderPin POP_UP_OFFSET_POT_PIN = IoExpanderPin::PIN_NC;
constexpr IoExpanderPin LED_ADJUST_POT_PIN = IoExpanderPin::PIN_NC;
constexpr IoExpanderPin DEBUG_BUTTON_PIN = IoExpanderPin::PIN_NC;
constexpr IoExpanderPin INPUT_LED_PIN = IoExpanderPin::PIN_5;
constexpr IoExpanderPin ERROR_LED_PIN = IoExpanderPin::PIN_6;
constexpr IoExpanderPin STATUS_LED_PIN = IoExpanderPin::PIN_7;
constexpr IoExpanderPin TOGGLE_BUTTON_PIN = IoExpanderPin::PIN_0;
constexpr IoExpanderPin BH_BUTTON_PIN = IoExpanderPin::PIN_1;
constexpr IoExpanderPin LH_BUTTON_PIN = IoExpanderPin::PIN_2;
constexpr IoExpanderPin RH_BUTTON_PIN = IoExpanderPin::PIN_3;
}
namespace external_expander {
constexpr uint8_t DEFAULT_I2C_ADDRESS = 0x3C;
constexpr uint8_t FALLBACK_I2C_ADDRESS = 0x24;
constexpr uint32_t RUNTIME_PROBE_INTERVAL_MS = 100;
constexpr IoExpanderPin REMOTE_INPUT_0 = IoExpanderPin::PIN_3;
constexpr IoExpanderPin REMOTE_INPUT_1 = IoExpanderPin::PIN_2;
constexpr IoExpanderPin REMOTE_INPUT_2 = IoExpanderPin::PIN_1;
constexpr IoExpanderPin REMOTE_INPUT_3 = IoExpanderPin::PIN_0;
}
namespace fault_expander {
constexpr uint8_t I2C_ADDRESS = 0x21;
constexpr gpio_num_t INTERRUPT_PIN = GPIO_NUM_9;
constexpr bool FAULT_INPUT_ACTIVE_LOW = true;
constexpr IoExpanderPin RH_MOTOR_FAULT_PIN = IoExpanderPin::PIN_0;
constexpr IoExpanderPin LH_MOTOR_FAULT_PIN = IoExpanderPin::PIN_1;
constexpr IoExpanderPin RH_SENSE_FAULT_PIN = IoExpanderPin::PIN_2;
constexpr IoExpanderPin LH_SENSE_FAULT_PIN = IoExpanderPin::PIN_3;
constexpr IoExpanderPin ILLUMINATION_FAULT_PIN = IoExpanderPin::PIN_5;
constexpr IoExpanderPin BH_BUTTON_PIN = IoExpanderPin::PIN_NC;
constexpr IoExpanderPin TOGGLE_BUTTON_PIN = IoExpanderPin::PIN_NC;
constexpr IoExpanderPin DEBUG_BUTTON_PIN = IoExpanderPin::PIN_7;
constexpr uint32_t RUNTIME_POLL_INTERVAL_MS = 100;
}
namespace illumination {
constexpr uint32_t FREQUENCY_HZ = 1000;
constexpr uint8_t PWM_RESOLUTION_BITS = 8;
constexpr uint8_t LEDC_CHANNEL_ILLUM = 4;
constexpr float GAMMA = 2.20f;
constexpr uint32_t RAMP_TIME_MS = 2000;
constexpr uint32_t POT_REFRESH_MS_IDLE = 50;
constexpr uint8_t POT_MIN_DUTY_DELTA = 2;
}
}
}
