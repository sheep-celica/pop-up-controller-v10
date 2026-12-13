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
}

bool is_shipment_finalization_mode()
{
    return s_shipment_finalization_mode;
}

ShipmentFinalizationStatus get_shipment_finalization_status()
{
    return s_status;
}

bool finalize_for_shipment()
{
    if (s_shipment_finalization_mode)
    {
        return false;
    }

    if (config::features::HAS_WIFI && !has_wifi_password_configuration())
    {
        LOG("Shipment finalization rejected: a valid Wi-Fi password must be provisioned first.");
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
    }

    s_status = ShipmentFinalizationStatus::RUNNING;

    LOG("Shipment finalization started: clearing manufacturing-test data.");

    if (!error_log_manager.clear_error_log_entries())
    {
        LOG("Shipment finalization failed: could not clear the error log.");
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
    }

    if (!statistics_manager.clear_all_statistics())
    {
        LOG("Shipment finalization failed: could not clear statistical data.");
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
    }

    if (!diagnostics_clear())
    {
        LOG("Shipment finalization failed: could not clear diagnostic test records.");
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
    }

    if (!reset_illumination_fault_reporting_to_default())
    {
        LOG("Shipment finalization failed: could not reset illumination fault reporting.");
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
    }

    if (!reset_remote_input_configuration_to_defaults() ||
        !reset_remote_input_action_mapping_to_defaults())
    {
        LOG("Shipment finalization failed: could not reset remote-input configuration.");
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
    }

    if (!reset_pop_up_configuration_to_defaults())
    {
        LOG("Shipment finalization failed: could not reset pop-up configuration.");
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
    }

    if (!reset_adjustments_configuration_to_defaults())
    {
        LOG("Shipment finalization failed: could not reset user adjustments.");
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
    }

    if (!reset_power_configuration_to_default())
    {
        LOG("Shipment finalization failed: could not reset power configuration.");
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
    }

    RH_POP_UP.timing_calibration.clear();
    LH_POP_UP.timing_calibration.clear();
    const bool rh_timing_saved = RH_POP_UP.timing_calibration.save_to_preferences(RH_PREFS);
    const bool lh_timing_saved = LH_POP_UP.timing_calibration.save_to_preferences(LH_PREFS);
    if (!rh_timing_saved || !lh_timing_saved)
    {
        LOG("Shipment finalization failed: could not save cleared RH/LH pop-up timing calibration to NVS.");
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
    }

    if (config::features::HAS_WIFI && !save_wifi_enabled_configuration(true))
    {
        LOG("Shipment finalization failed: could not enable Wi-Fi for the next boot.");
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
    }

    if (!save_factory_baseline())
    {
        LOG("Shipment finalization failed: could not save and verify the factory baseline.");
        s_status = ShipmentFinalizationStatus::FAILED;
        return false;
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
