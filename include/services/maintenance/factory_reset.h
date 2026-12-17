#pragma once

enum class ResetMode { AUTO, SETTINGS, SHIPMENT };

// Reject a changed mode before writing. Success requires an immediate direct restart.
bool apply_factory_reset(ResetMode requested);
void factory_reset_controller();
