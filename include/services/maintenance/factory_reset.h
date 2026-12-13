#pragma once

// Erases all persistent controller data except the Wi-Fi unique ID/password, complete
// manufacturing identity, battery/motor-current calibration, and lifetime
// statistics. Wi-Fi is re-enabled, then the controller restarts directly.
bool factory_reset_controller();
