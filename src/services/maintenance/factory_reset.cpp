#include "services/maintenance/factory_reset.h"

#include <Arduino.h>
#include <nvs_flash.h>

#include "services/logging/logging.h"
#include "services/maintenance/factory_baseline.h"

bool factory_reset_controller()
{
    FactoryBaseline baseline;
    if (!load_factory_baseline(baseline)) {
        LOG("Factory reset rejected: no valid shipment factory baseline is available.");
        return false;
    }
    const StatisticsCounters preserved_statistics = statistics_manager.counters();

    LOG("Factory reset: erasing operational NVS, restoring the shipment baseline, and preserving lifetime statistics.");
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
    if (!restore_factory_baseline(baseline)) {
        LOG("Factory reset failed: the shipment baseline could not be fully restored.");
        return false;
    }
    if (!statistics_manager.restore_after_nvs_erase(preserved_statistics)) {
        LOG("Factory reset failed: lifetime statistics could not be restored.");
        return false;
    }

    LOG("Factory reset complete. Shipment identity, pairing, and electrical calibration restored; lifetime statistics preserved. Restarting now.");
    Serial.flush();
    delay(100);
    ESP.restart();
    return true;
}
