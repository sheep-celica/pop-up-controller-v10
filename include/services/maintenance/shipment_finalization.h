#pragma once

// Returns true after the shipment-finalization command has completed.
// This state is intentionally RAM-only and is cleared by reboot.
bool is_shipment_finalization_mode();

enum class ShipmentFinalizationStatus : unsigned char
{
    IDLE,
    RUNNING,
    SUCCEEDED,
    FAILED,
};

enum class ShipmentFinalizationFailure : unsigned char
{
    NONE,
    ALREADY_ACTIVE,
    WIFI_PASSWORD,
    ERROR_LOG,
    STATISTICS,
    DIAGNOSTICS,
    ILLUMINATION_FAULT_CONFIGURATION,
    REMOTE_INPUT_CONFIGURATION,
    POP_UP_CONFIGURATION,
    USER_ADJUSTMENTS,
    POWER_CONFIGURATION,
    TIMING_CALIBRATION,
    WIFI_ENABLE,
    FACTORY_BASELINE,
    MISSING_FACTORY_PARTITION,
};

ShipmentFinalizationStatus get_shipment_finalization_status();
ShipmentFinalizationFailure get_shipment_finalization_failure();
const char* get_shipment_finalization_failure_message();

// Reset only customer settings and learned timing. Leave service records intact.
ShipmentFinalizationFailure reset_customer_settings();

// Clears manufacturing-test data while preserving manufacturing identity and
// electrical calibration and provisioned Wi-Fi identity. Clears learned pop-up
// timing calibration. Enters read-only maintenance
// mode only if every reset operation succeeds.
bool finalize_for_shipment();
