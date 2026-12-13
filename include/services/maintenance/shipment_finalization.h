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

ShipmentFinalizationStatus get_shipment_finalization_status();

// Clears manufacturing-test data while preserving manufacturing identity and
// electrical calibration and provisioned Wi-Fi identity. Clears learned pop-up
// timing calibration. Enters read-only maintenance
// mode only if every reset operation succeeds.
bool finalize_for_shipment();
