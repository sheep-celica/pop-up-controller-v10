#include "services/maintenance/factory_reset.h"

#include <Arduino.h>
#include <Preferences.h>
#include <cstring>
#include <nvs_flash.h>

#include "config.h"
#include "services/utilities/utilities.h"
#include "services/logging/logging.h"
#include "services/wifi/wifi_service.h"

namespace {
    struct PreservedIdentity {
        char wifi_id[9] = {};
        bool wifi_password_stored = false;
        char wifi_password[64] = {};
        bool manufacturing_locked = false;
        char serial_number[13] = {};
        char board_serial[40] = {};
        char board_revision[24] = {};
        char car_model[40] = {};
        char manufacture_date[32] = {};
        char initial_firmware[24] = {};
        bool battery_calibrated = false;
        float battery_a = 1.0f;
        float battery_b = 0.0f;
        StatisticsCounters statistics{};
#if POPUP_CONTROLLER_BOARD_USES_DRV8243_MOTOR_DRIVER
        bool rh_current_scale_stored = false;
        bool rh_current_offset_stored = false;
        bool lh_current_scale_stored = false;
        bool lh_current_offset_stored = false;
        float rh_current_scale = 1.0f;
        float rh_current_offset_a = 0.0f;
        float lh_current_scale = 1.0f;
        float lh_current_offset_a = 0.0f;
#endif
    };

    void copy_text(char* destination, size_t size, const char* source)
    {
        if (!source) source = "";
        snprintf(destination, size, "%s", source);
    }

    bool capture_identity(PreservedIdentity& preserved)
    {
        const WifiServiceStatus wifi = get_wifi_service_status();
        if (config::features::HAS_WIFI &&
            (!wifi.unique_id || std::strlen(wifi.unique_id) != 8)) {
            LOG("Factory reset rejected: Wi-Fi identity is unavailable.");
            return false;
        }
        if (config::features::HAS_WIFI) {
            copy_text(preserved.wifi_id, sizeof(preserved.wifi_id), wifi.unique_id);
            Preferences wifi_preferences;
            if (!wifi_preferences.begin(config::wifi::IDENTITY_NAMESPACE, true)) {
                LOG("Factory reset rejected: Wi-Fi credentials are unavailable.");
                return false;
            }
            preserved.wifi_password_stored = wifi_preferences.isKey(config::wifi::PASSWORD_KEY);
            if (preserved.wifi_password_stored) {
                const String password = wifi_preferences.getString(config::wifi::PASSWORD_KEY, "");
                copy_text(preserved.wifi_password, sizeof(preserved.wifi_password), password.c_str());
            }
            wifi_preferences.end();
        }

        const ManufacturingData manufacturing = get_manufacturing_data();
        if (!manufacturing.loaded) {
            LOG("Factory reset rejected: manufacturing identity is unavailable.");
            return false;
        }
        preserved.manufacturing_locked = manufacturing.locked;
        copy_text(preserved.serial_number, sizeof(preserved.serial_number), manufacturing.serial_number);
        copy_text(preserved.board_serial, sizeof(preserved.board_serial), manufacturing.board_serial);
        copy_text(preserved.board_revision, sizeof(preserved.board_revision), manufacturing.board_revision);
        copy_text(preserved.car_model, sizeof(preserved.car_model), manufacturing.car_model);
        copy_text(preserved.manufacture_date, sizeof(preserved.manufacture_date), manufacturing.manufacture_date);
        copy_text(preserved.initial_firmware, sizeof(preserved.initial_firmware), manufacturing.initial_fw_version);

        preserved.battery_calibrated = get_battery_voltage_calibration(
            preserved.battery_a,
            preserved.battery_b);
        preserved.statistics = statistics_manager.counters();

#if POPUP_CONTROLLER_BOARD_USES_DRV8243_MOTOR_DRIVER
        Preferences motor_calibration;
        if (motor_calibration.begin(
                config::motors::drv8243::CURRENT_CALIBRATION_NAMESPACE,
                true)) {
            preserved.rh_current_scale_stored = motor_calibration.isKey(config::motors::drv8243::RH_CURRENT_SCALE_KEY);
            preserved.rh_current_offset_stored = motor_calibration.isKey(config::motors::drv8243::RH_CURRENT_OFFSET_KEY);
            preserved.lh_current_scale_stored = motor_calibration.isKey(config::motors::drv8243::LH_CURRENT_SCALE_KEY);
            preserved.lh_current_offset_stored = motor_calibration.isKey(config::motors::drv8243::LH_CURRENT_OFFSET_KEY);
            preserved.rh_current_scale = motor_calibration.getFloat(config::motors::drv8243::RH_CURRENT_SCALE_KEY, 1.0f);
            preserved.rh_current_offset_a = motor_calibration.getFloat(config::motors::drv8243::RH_CURRENT_OFFSET_KEY, 0.0f);
            preserved.lh_current_scale = motor_calibration.getFloat(config::motors::drv8243::LH_CURRENT_SCALE_KEY, 1.0f);
            preserved.lh_current_offset_a = motor_calibration.getFloat(config::motors::drv8243::LH_CURRENT_OFFSET_KEY, 0.0f);
            motor_calibration.end();
        }
#endif
        return true;
    }

    bool restore_string(Preferences& preferences, const char* key, const char* value)
    {
        if (!value[0]) return true;
        return preferences.putString(key, value) == std::strlen(value);
    }

    bool restore_identity(const PreservedIdentity& preserved)
    {
        bool wifi_ok = true;
        if (preserved.wifi_id[0]) {
            Preferences wifi;
            if (!wifi.begin(config::wifi::IDENTITY_NAMESPACE, false)) return false;
            wifi_ok = wifi.putString(config::wifi::UNIQUE_ID_KEY, preserved.wifi_id) == 8;
            wifi_ok = wifi.putBool(config::wifi::ENABLED_KEY, true) == sizeof(bool) && wifi_ok;
            if (preserved.wifi_password_stored) {
                wifi_ok = wifi.putString(config::wifi::PASSWORD_KEY, preserved.wifi_password) ==
                    std::strlen(preserved.wifi_password) && wifi_ok;
            }
            wifi.end();
        }

        Preferences manufacturing;
        if (!manufacturing.begin(config::utilities::MANUFACTURING_NAMESPACE, false)) return false;
        bool manufacturing_ok = true;
        manufacturing_ok = restore_string(manufacturing, "serial", preserved.serial_number) && manufacturing_ok;
        manufacturing_ok = restore_string(manufacturing, "brd_ser", preserved.board_serial) && manufacturing_ok;
        manufacturing_ok = restore_string(manufacturing, "brd_rev", preserved.board_revision) && manufacturing_ok;
        manufacturing_ok = restore_string(manufacturing, "car_mod", preserved.car_model) && manufacturing_ok;
        manufacturing_ok = restore_string(manufacturing, "mfg_date", preserved.manufacture_date) && manufacturing_ok;
        manufacturing_ok = restore_string(manufacturing, "init_fw", preserved.initial_firmware) && manufacturing_ok;
        if (preserved.manufacturing_locked) {
            manufacturing_ok = manufacturing.putBool("mfg_lock", true) == sizeof(bool) && manufacturing_ok;
        }
        manufacturing.end();
        bool calibration_ok = true;
        if (preserved.battery_calibrated) {
            Preferences battery_calibration;
            if (!battery_calibration.begin(config::utilities::CALIBRATION_NAMESPACE, false)) return false;
            calibration_ok =
                battery_calibration.putFloat(
                    config::utilities::calibration_keys::BAT_VOLTAGE_CONSTANT_A,
                    preserved.battery_a) == sizeof(float) &&
                battery_calibration.putFloat(
                    config::utilities::calibration_keys::BAT_VOLTAGE_CONSTANT_B,
                    preserved.battery_b) == sizeof(float);
            battery_calibration.end();
        }

#if POPUP_CONTROLLER_BOARD_USES_DRV8243_MOTOR_DRIVER
        const bool has_motor_calibration =
            preserved.rh_current_scale_stored || preserved.rh_current_offset_stored ||
            preserved.lh_current_scale_stored || preserved.lh_current_offset_stored;
        if (has_motor_calibration) {
            Preferences motor_calibration;
            if (!motor_calibration.begin(
                    config::motors::drv8243::CURRENT_CALIBRATION_NAMESPACE,
                    false)) return false;
            if (preserved.rh_current_scale_stored) {
                calibration_ok = motor_calibration.putFloat(
                    config::motors::drv8243::RH_CURRENT_SCALE_KEY,
                    preserved.rh_current_scale) == sizeof(float) && calibration_ok;
            }
            if (preserved.rh_current_offset_stored) {
                calibration_ok = motor_calibration.putFloat(
                    config::motors::drv8243::RH_CURRENT_OFFSET_KEY,
                    preserved.rh_current_offset_a) == sizeof(float) && calibration_ok;
            }
            if (preserved.lh_current_scale_stored) {
                calibration_ok = motor_calibration.putFloat(
                    config::motors::drv8243::LH_CURRENT_SCALE_KEY,
                    preserved.lh_current_scale) == sizeof(float) && calibration_ok;
            }
            if (preserved.lh_current_offset_stored) {
                calibration_ok = motor_calibration.putFloat(
                    config::motors::drv8243::LH_CURRENT_OFFSET_KEY,
                    preserved.lh_current_offset_a) == sizeof(float) && calibration_ok;
            }
            motor_calibration.end();
        }
#endif
        const bool statistics_ok = statistics_manager.restore_after_nvs_erase(preserved.statistics);
        return wifi_ok && manufacturing_ok && calibration_ok && statistics_ok;
    }
}

bool factory_reset_controller()
{
    PreservedIdentity preserved;
    if (!capture_identity(preserved)) return false;

    LOG("Factory reset: erasing controller settings while preserving identity, Wi-Fi credentials, electrical calibration, and statistics.");
    const esp_err_t deinit_result = nvs_flash_deinit();
    if (deinit_result != ESP_OK && deinit_result != ESP_ERR_NVS_NOT_INITIALIZED) {
        LOG("Factory reset failed: NVS deinit returned %ld.", static_cast<long>(deinit_result));
        return false;
    }
    const esp_err_t erase_result = nvs_flash_erase();
    if (erase_result != ESP_OK) {
        LOG("Factory reset failed: NVS erase returned %ld.", static_cast<long>(erase_result));
        return false;
    }
    const esp_err_t init_result = nvs_flash_init();
    if (init_result != ESP_OK) {
        LOG("Factory reset failed: NVS init returned %ld.", static_cast<long>(init_result));
        return false;
    }
    if (!restore_identity(preserved)) {
        LOG("Factory reset failed: preserved identity could not be fully restored.");
        return false;
    }

    LOG("Factory reset complete. Restarting now.");
    Serial.flush();
    delay(100);
    ESP.restart();
    return true;
}
