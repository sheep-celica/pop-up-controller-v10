#include "services/maintenance/factory_reset.h"

#include <Arduino.h>
#include <nvs_flash.h>

#include "services/logging/logging.h"
#include "services/maintenance/factory_baseline.h"

#include "services/maintenance/shipment_finalization.h"
#include "services/io/motors.h"
#include "services/pop_up_control/pop_up_control.h"

bool apply_factory_reset(ResetMode requested)
{
    FactoryBaseline baseline;
    if (is_shipment_finalization_mode() || !are_pop_ups_idle_or_timed_out()) {
        LOG("Reset rejected during shipment mode or movement.");
        return false;
    }
    const bool shipment = load_factory_baseline(baseline);
    if (requested != ResetMode::AUTO && requested != (shipment ? ResetMode::SHIPMENT : ResetMode::SETTINGS)) {
        LOG("Reset rejected: shipment baseline availability changed.");
        return false;
    }
    if (!shipment) {
        LOG("No valid shipment baseline. Resetting customer settings and learned timing only.");
        statistics_manager.flush_deferred_counters();
        if (reset_customer_settings() != ShipmentFinalizationFailure::NONE ||
            !reset_motor_stall_protection_to_defaults()) {
            LOG("Settings reset incomplete.");
            return false;
        }
        LOG("Settings reset complete. Restarting now.");
        return true;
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
    return true;
}

void factory_reset_controller()
{
    if (!apply_factory_reset(ResetMode::AUTO)) return;
    Serial.flush();
    delay(100);
    ESP.restart();
}
