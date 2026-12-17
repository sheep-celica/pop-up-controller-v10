#include "services/maintenance/shipment_finalization.h"

#include "config.h"

#include "services/io/io_expanders.h"
#include "services/io/leds.h"
#include "services/io/motors.h"
#include "services/inputs/remote_input_pins.h"
#include "services/inputs/remote_input_actions.h"
#include "services/diagnostics/diagnostics.h"
#include "services/logging/logging.h"
#include "services/pop_up_control/pop_up_control.h"
#include "services/io/power.h"
#include "services/wifi/wifi_identity.h"
#include "services/maintenance/factory_baseline.h"
#include "services/adjustments/adjustments.h"

namespace {
    bool s_shipment_finalization_mode = false;
    volatile ShipmentFinalizationStatus s_status = ShipmentFinalizationStatus::IDLE;
    volatile ShipmentFinalizationFailure s_failure = ShipmentFinalizationFailure::NONE;

    bool fail(ShipmentFinalizationFailure failure)
    {
        s_failure = failure;
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
    }
}

bool is_shipment_finalization_mode()
{
    return s_shipment_finalization_mode;
}

ShipmentFinalizationStatus get_shipment_finalization_status()
{
    return s_status;
}

ShipmentFinalizationFailure get_shipment_finalization_failure()
{
    return s_failure;
}

const char* get_shipment_finalization_failure_message()
{
    switch (s_failure)
    {
        case ShipmentFinalizationFailure::ALREADY_ACTIVE: return "Shipment mode is already active.";
        case ShipmentFinalizationFailure::WIFI_PASSWORD: return "Could not generate and save the controller Wi-Fi password.";
        case ShipmentFinalizationFailure::ERROR_LOG: return "Could not clear the error log.";
        case ShipmentFinalizationFailure::STATISTICS: return "Could not clear statistical data.";
        case ShipmentFinalizationFailure::DIAGNOSTICS: return "Could not clear diagnostic test records.";
        case ShipmentFinalizationFailure::ILLUMINATION_FAULT_CONFIGURATION: return "Could not reset illumination fault reporting.";
        case ShipmentFinalizationFailure::REMOTE_INPUT_CONFIGURATION: return "Could not reset remote-input configuration.";
        case ShipmentFinalizationFailure::POP_UP_CONFIGURATION: return "Could not reset pop-up configuration.";
        case ShipmentFinalizationFailure::USER_ADJUSTMENTS: return "Could not reset user adjustments.";
        case ShipmentFinalizationFailure::POWER_CONFIGURATION: return "Could not reset power configuration.";
        case ShipmentFinalizationFailure::TIMING_CALIBRATION: return "Could not save the cleared pop-up timing calibration.";
        case ShipmentFinalizationFailure::WIFI_ENABLE: return "Could not enable Wi-Fi for the next boot.";
        case ShipmentFinalizationFailure::MISSING_FACTORY_PARTITION:
            return "Missing factory_nvs partition. Upload firmware and the partition table over USB without erasing flash. OTA cannot update the partition table.";
        case ShipmentFinalizationFailure::FACTORY_BASELINE: return "Could not save and verify the factory baseline.";
        default: return "";
    }
}

ShipmentFinalizationFailure reset_customer_settings()
{
    if (!reset_illumination_fault_reporting_to_default())
    {
        LOG("Settings reset failed: could not reset illumination fault reporting.");
        return ShipmentFinalizationFailure::ILLUMINATION_FAULT_CONFIGURATION;
    }

    if (!reset_remote_input_configuration_to_defaults() ||
        !reset_remote_input_action_mapping_to_defaults())
    {
        LOG("Settings reset failed: could not reset remote-input configuration.");
        return ShipmentFinalizationFailure::REMOTE_INPUT_CONFIGURATION;
    }

    if (!reset_pop_up_configuration_to_defaults())
    {
        LOG("Settings reset failed: could not reset pop-up configuration.");
        return ShipmentFinalizationFailure::POP_UP_CONFIGURATION;
    }

    if (!reset_adjustments_configuration_to_defaults())
    {
        LOG("Settings reset failed: could not reset user adjustments.");
        return ShipmentFinalizationFailure::USER_ADJUSTMENTS;
    }

    if (!reset_power_configuration_to_default())
    {
        LOG("Settings reset failed: could not reset power configuration.");
        return ShipmentFinalizationFailure::POWER_CONFIGURATION;
    }

    RH_POP_UP.timing_calibration.clear();
    LH_POP_UP.timing_calibration.clear();
    const bool rh_timing_saved = RH_POP_UP.timing_calibration.save_to_preferences(RH_PREFS);
    const bool lh_timing_saved = LH_POP_UP.timing_calibration.save_to_preferences(LH_PREFS);
    if (!rh_timing_saved || !lh_timing_saved)
    {
        LOG("Settings reset failed: could not save cleared RH/LH pop-up timing calibration to NVS.");
        return ShipmentFinalizationFailure::TIMING_CALIBRATION;
    }

    if (config::features::HAS_WIFI && !save_wifi_enabled_configuration(true))
    {
        LOG("Settings reset failed: could not enable Wi-Fi for the next boot.");
        return ShipmentFinalizationFailure::WIFI_ENABLE;
    }

    return ShipmentFinalizationFailure::NONE;
}

bool finalize_for_shipment()
{
    if (s_shipment_finalization_mode)
    {
        return fail(ShipmentFinalizationFailure::ALREADY_ACTIVE);
    }

    if (!has_factory_baseline_partition())
    {
        fail(ShipmentFinalizationFailure::MISSING_FACTORY_PARTITION);
        LOG("Shipment finalization failed: %s", get_shipment_finalization_failure_message());
        return false;
    }

    if (!diagnostics_clear()) return fail(ShipmentFinalizationFailure::DIAGNOSTICS);
    s_failure = ShipmentFinalizationFailure::NONE;
    if (config::features::HAS_WIFI)
    {
        bool generated = false;
        if (!ensure_wifi_password_configuration(&generated))
        {
            LOG("Shipment finalization failed: could not generate and save a Wi-Fi password.");
            return fail(ShipmentFinalizationFailure::WIFI_PASSWORD);
        }
        if (generated) LOG("Shipment finalization generated and saved a unique Wi-Fi password.");
    }

    s_status = ShipmentFinalizationStatus::RUNNING;

    LOG("Shipment finalization started: clearing manufacturing-test data.");

    if (!error_log_manager.clear_error_log_entries())
    {
        LOG("Shipment finalization failed: could not clear the error log.");
        return fail(ShipmentFinalizationFailure::ERROR_LOG);
    }

    if (!statistics_manager.clear_all_statistics())
    {
        LOG("Shipment finalization failed: could not clear statistical data.");
        return fail(ShipmentFinalizationFailure::STATISTICS);
    }

    if (!diagnostics_clear_legacy())
    {
        LOG("Shipment finalization failed: could not clear diagnostic test records.");
        return fail(ShipmentFinalizationFailure::DIAGNOSTICS);
    }

    const auto failure = reset_customer_settings();
    if (failure != ShipmentFinalizationFailure::NONE) return fail(failure);

    if (!save_factory_baseline())
    {
        LOG("Shipment finalization failed: could not save and verify the factory baseline.");
        return fail(ShipmentFinalizationFailure::FACTORY_BASELINE);
    }

    RH_POP_UP.reset_timeout();
    LH_POP_UP.reset_timeout();
    clear_motor_stall_faults();
    set_led_state(LedId::ERROR_LED, false);

    s_shipment_finalization_mode = true;
    s_status = ShipmentFinalizationStatus::SUCCEEDED;

    LOG("Shipment finalization succeeded.");
    LOG("Factory baseline saved: manufacturing data, paired remote, Wi-Fi identity/password, battery calibration, and motor calibration.");
    LOG("Cleared: errors, diagnostics, all statistics, manufacturing-test configuration, and RH/LH pop-up timing calibration.");
    LOG("Read-only maintenance mode active. Disconnect power when inspection is complete.");
    return true;
}
