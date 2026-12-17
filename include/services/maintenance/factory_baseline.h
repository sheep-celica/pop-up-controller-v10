#pragma once

#include <cstdint>

struct FactoryBaseline {
    bool valid = false;
    uint16_t format_version = 0;
    const char* captured_by_firmware = "";
    const char* wifi_unique_id = "";
    const char* wifi_ssid = "";
    const char* wifi_password = "";
    bool paired_remote_present = false;
    uint32_t paired_remote_id = 0;
    bool remote_module_installed = false;
    bool battery_calibrated = false;
    float battery_a = 1.0f;
    float battery_b = 0.0f;
    bool motor_calibrated = false;
    float rh_current_scale = 1.0f;
    float rh_current_offset_a = 0.0f;
    float lh_current_scale = 1.0f;
    float lh_current_offset_a = 0.0f;
    bool manufacturing_locked = false;
    const char* serial_number = "";
    const char* board_serial = "";
    const char* board_revision = "";
    const char* car_model = "";
    const char* manufacture_date = "";
    const char* initial_firmware = "";
};

// Capture the shipment state in the NVS partition labelled "factory_nvs".
// The write is read back and checksummed before success is reported.
bool has_factory_baseline_partition();
bool has_factory_baseline();
bool save_factory_baseline();

// Load and validate the immutable shipment baseline.
bool load_factory_baseline(FactoryBaseline& baseline);

// Restore a previously validated baseline into the normal NVS partition.
bool restore_factory_baseline(const FactoryBaseline& baseline);
