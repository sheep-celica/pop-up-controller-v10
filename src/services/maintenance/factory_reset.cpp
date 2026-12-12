#include "services/maintenance/factory_reset.h"

#include <Arduino.h>
#include <Preferences.h>
#include <cstring>
#include <nvs_flash.h>

#include "config.h"
#include "services/logging/logging.h"
#include "services/wifi/wifi_service.h"

namespace {
    struct PreservedIdentity {
        char wifi_id[9] = {};
        bool manufacturing_locked = false;
        char serial_number[13] = {};
        char board_serial[40] = {};
        char board_revision[24] = {};
        char car_model[40] = {};
        char manufacture_date[32] = {};
        char initial_firmware[24] = {};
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
        return wifi_ok && manufacturing_ok;
    }
}

bool factory_reset_controller()
{
    PreservedIdentity preserved;
    if (!capture_identity(preserved)) return false;

    LOG("Factory reset: erasing controller settings while preserving identity.");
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
