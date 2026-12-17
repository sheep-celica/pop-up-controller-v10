#include "services/maintenance/factory_baseline.h"

#include <Arduino.h>
#include <Preferences.h>
#include <esp_partition.h>
#include <cstddef>
#include <cstring>

#include "config.h"
#include "services/io/motors.h"
#include "services/io/remote_module.h"
#include "services/logging/logging.h"
#include "services/utilities/utilities.h"
#include "services/wifi/wifi_service.h"

namespace {
    constexpr char kPartition[] = "factory_nvs";
    constexpr char kNamespace[] = "baseline";
    constexpr char kRecordKey[] = "record";
    constexpr uint32_t kMagic = 0x46424350; // "PCBF"
    constexpr uint16_t kFormatVersion = 1;

    struct StoredFactoryBaseline {
        uint32_t magic;
        uint16_t format_version;
        uint16_t record_size;
        uint32_t checksum;
        char captured_by_firmware[24];
        char wifi_unique_id[9];
        char wifi_password[64];
        uint8_t paired_remote_present;
        uint8_t remote_module_installed;
        uint8_t battery_calibrated;
        uint8_t motor_calibrated;
        uint32_t paired_remote_id;
        float battery_a;
        float battery_b;
        float rh_current_scale;
        float rh_current_offset_a;
        float lh_current_scale;
        float lh_current_offset_a;
        uint8_t manufacturing_locked;
        uint8_t reserved[3];
        char serial_number[13];
        char board_serial[40];
        char board_revision[24];
        char car_model[40];
        char manufacture_date[32];
        char initial_firmware[24];
    };

    StoredFactoryBaseline s_loaded{};
    static_assert(sizeof(config::wifi::SSID_PREFIX) - 1 + config::wifi::UNIQUE_ID_HEX_LENGTH <=
                  config::wifi::SSID_MAX_LENGTH, "Wi-Fi SSID buffer is too small");
    char s_ssid[config::wifi::SSID_MAX_LENGTH + 1] = {};

    void copy_text(char* destination, size_t size, const char* source)
    {
        snprintf(destination, size, "%s", source ? source : "");
    }

    uint32_t checksum(const StoredFactoryBaseline& record)
    {
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&record);
        const size_t checksum_offset = offsetof(StoredFactoryBaseline, checksum);
        uint32_t value = 2166136261u;
        for (size_t i = 0; i < sizeof(record); ++i) {
            if (i >= checksum_offset && i < checksum_offset + sizeof(record.checksum)) continue;
            value = (value ^ bytes[i]) * 16777619u;
        }
        return value;
    }

    bool validate(const StoredFactoryBaseline& record)
    {
        return record.magic == kMagic &&
            record.format_version == kFormatVersion &&
            record.record_size == sizeof(record) &&
            record.checksum == checksum(record) &&
            (!config::features::HAS_WIFI || std::strlen(record.wifi_unique_id) == 8) &&
            record.manufacturing_locked != 0;
    }

    bool read_record(StoredFactoryBaseline& record)
    {
        Preferences preferences;
        if (!preferences.begin(kNamespace, true, kPartition)) return false;
        const size_t length = preferences.getBytesLength(kRecordKey);
        const size_t read = length == sizeof(record)
            ? preferences.getBytes(kRecordKey, &record, sizeof(record)) : 0;
        preferences.end();
        return read == sizeof(record) && validate(record);
    }

    bool restore_string(Preferences& preferences, const char* key, const char* value)
    {
        return value[0] == '\0' || preferences.putString(key, value) == std::strlen(value);
    }
}

bool has_factory_baseline_partition()
{
    return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS,
                                    kPartition) != nullptr;
}

bool has_factory_baseline()
{
    StoredFactoryBaseline record{};
    return read_record(record);
}

bool save_factory_baseline()
{
    StoredFactoryBaseline record{};
    record.magic = kMagic;
    record.format_version = kFormatVersion;
    record.record_size = sizeof(record);
    copy_text(record.captured_by_firmware, sizeof(record.captured_by_firmware), get_current_build_version());

    const WifiServiceStatus wifi = get_wifi_service_status();
    if (config::features::HAS_WIFI) {
        if (!wifi.unique_id || std::strlen(wifi.unique_id) != 8) return false;
        copy_text(record.wifi_unique_id, sizeof(record.wifi_unique_id), wifi.unique_id);
        Preferences wifi_preferences;
        if (!wifi_preferences.begin(config::wifi::IDENTITY_NAMESPACE, true)) return false;
        const String password = wifi_preferences.getString(config::wifi::PASSWORD_KEY, "");
        wifi_preferences.end();
        if (password.length() < config::wifi::PASSWORD_MIN_LENGTH ||
            password.length() > config::wifi::PASSWORD_MAX_LENGTH) return false;
        copy_text(record.wifi_password, sizeof(record.wifi_password), password.c_str());
    }

    record.paired_remote_present = has_paired_remote();
    record.paired_remote_id = get_paired_remote_id();
    record.remote_module_installed = is_remote_module_installed();
    record.battery_calibrated = get_battery_voltage_calibration(record.battery_a, record.battery_b);
#if POPUP_CONTROLLER_BOARD_USES_DRV8243_MOTOR_DRIVER
    record.motor_calibrated = true;
    record.rh_current_scale = RH_DRV8243_MOTOR.current_calibration_scale();
    record.rh_current_offset_a = RH_DRV8243_MOTOR.current_calibration_offset_a();
    record.lh_current_scale = LH_DRV8243_MOTOR.current_calibration_scale();
    record.lh_current_offset_a = LH_DRV8243_MOTOR.current_calibration_offset_a();
#endif

    const ManufacturingData manufacturing = get_manufacturing_data();
    if (!manufacturing.loaded || !manufacturing.locked) return false;
    record.manufacturing_locked = true;
    copy_text(record.serial_number, sizeof(record.serial_number), manufacturing.serial_number);
    copy_text(record.board_serial, sizeof(record.board_serial), manufacturing.board_serial);
    copy_text(record.board_revision, sizeof(record.board_revision), manufacturing.board_revision);
    copy_text(record.car_model, sizeof(record.car_model), manufacturing.car_model);
    copy_text(record.manufacture_date, sizeof(record.manufacture_date), manufacturing.manufacture_date);
    copy_text(record.initial_firmware, sizeof(record.initial_firmware), manufacturing.initial_fw_version);
    record.checksum = checksum(record);

    Preferences preferences;
    if (!preferences.begin(kNamespace, false, kPartition)) return false;
    const size_t written = preferences.putBytes(kRecordKey, &record, sizeof(record));
    preferences.end();
    if (written != sizeof(record)) return false;

    StoredFactoryBaseline verified{};
    return read_record(verified) && std::memcmp(&record, &verified, sizeof(record)) == 0;
}

bool load_factory_baseline(FactoryBaseline& baseline)
{
    baseline = {};
    if (!read_record(s_loaded)) return false;
    snprintf(s_ssid, sizeof(s_ssid), "%s%s", config::wifi::SSID_PREFIX, s_loaded.wifi_unique_id);
    baseline.valid = true;
    baseline.format_version = s_loaded.format_version;
    baseline.captured_by_firmware = s_loaded.captured_by_firmware;
    baseline.wifi_unique_id = s_loaded.wifi_unique_id;
    baseline.wifi_ssid = s_ssid;
    baseline.wifi_password = s_loaded.wifi_password;
    baseline.paired_remote_present = s_loaded.paired_remote_present;
    baseline.paired_remote_id = s_loaded.paired_remote_id;
    baseline.remote_module_installed = s_loaded.remote_module_installed;
    baseline.battery_calibrated = s_loaded.battery_calibrated;
    baseline.battery_a = s_loaded.battery_a;
    baseline.battery_b = s_loaded.battery_b;
    baseline.motor_calibrated = s_loaded.motor_calibrated;
    baseline.rh_current_scale = s_loaded.rh_current_scale;
    baseline.rh_current_offset_a = s_loaded.rh_current_offset_a;
    baseline.lh_current_scale = s_loaded.lh_current_scale;
    baseline.lh_current_offset_a = s_loaded.lh_current_offset_a;
    baseline.manufacturing_locked = s_loaded.manufacturing_locked;
    baseline.serial_number = s_loaded.serial_number;
    baseline.board_serial = s_loaded.board_serial;
    baseline.board_revision = s_loaded.board_revision;
    baseline.car_model = s_loaded.car_model;
    baseline.manufacture_date = s_loaded.manufacture_date;
    baseline.initial_firmware = s_loaded.initial_firmware;
    return true;
}

bool restore_factory_baseline(const FactoryBaseline& baseline)
{
    if (!baseline.valid) return false;
    bool ok = true;
    if (config::features::HAS_WIFI) {
        Preferences wifi;
        if (!wifi.begin(config::wifi::IDENTITY_NAMESPACE, false)) return false;
        ok = wifi.putString(config::wifi::UNIQUE_ID_KEY, baseline.wifi_unique_id) == 8 && ok;
        ok = wifi.putString(config::wifi::PASSWORD_KEY, baseline.wifi_password) ==
            std::strlen(baseline.wifi_password) && ok;
        ok = wifi.putBool(config::wifi::ENABLED_KEY, true) == sizeof(bool) && ok;
        wifi.end();
    }

    Preferences manufacturing;
    if (!manufacturing.begin(config::utilities::MANUFACTURING_NAMESPACE, false)) return false;
    ok = restore_string(manufacturing, "serial", baseline.serial_number) && ok;
    ok = restore_string(manufacturing, "brd_ser", baseline.board_serial) && ok;
    ok = restore_string(manufacturing, "brd_rev", baseline.board_revision) && ok;
    ok = restore_string(manufacturing, "car_mod", baseline.car_model) && ok;
    ok = restore_string(manufacturing, "mfg_date", baseline.manufacture_date) && ok;
    ok = restore_string(manufacturing, "init_fw", baseline.initial_firmware) && ok;
    ok = manufacturing.putBool("mfg_lock", baseline.manufacturing_locked) == sizeof(bool) && ok;
    manufacturing.end();

    if (baseline.battery_calibrated) {
        Preferences calibration;
        if (!calibration.begin(config::utilities::CALIBRATION_NAMESPACE, false)) return false;
        ok = calibration.putFloat(config::utilities::calibration_keys::BAT_VOLTAGE_CONSTANT_A,
            baseline.battery_a) == sizeof(float) && ok;
        ok = calibration.putFloat(config::utilities::calibration_keys::BAT_VOLTAGE_CONSTANT_B,
            baseline.battery_b) == sizeof(float) && ok;
        calibration.end();
    }
#if POPUP_CONTROLLER_BOARD_USES_DRV8243_MOTOR_DRIVER
    if (baseline.motor_calibrated) {
        Preferences motors;
        if (!motors.begin(config::motors::drv8243::CURRENT_CALIBRATION_NAMESPACE, false)) return false;
        ok = motors.putFloat(config::motors::drv8243::RH_CURRENT_SCALE_KEY, baseline.rh_current_scale) == sizeof(float) && ok;
        ok = motors.putFloat(config::motors::drv8243::RH_CURRENT_OFFSET_KEY, baseline.rh_current_offset_a) == sizeof(float) && ok;
        ok = motors.putFloat(config::motors::drv8243::LH_CURRENT_SCALE_KEY, baseline.lh_current_scale) == sizeof(float) && ok;
        ok = motors.putFloat(config::motors::drv8243::LH_CURRENT_OFFSET_KEY, baseline.lh_current_offset_a) == sizeof(float) && ok;
        motors.end();
    }
#endif
#ifdef POPUP_CONTROLLER_BOARD_USES_EXTERNAL_REMOTE_MODULE
    Preferences remote;
    if (!remote.begin(config::persistence::REMOTE_RADIO_NAMESPACE, false)) return false;
    ok = remote.putBool("installed", baseline.remote_module_installed) == sizeof(bool) && ok;
    if (baseline.paired_remote_present) {
        ok = remote.putUInt("ev1527_id", baseline.paired_remote_id) == sizeof(uint32_t) && ok;
    }
    remote.end();
#endif
    return ok;
}
