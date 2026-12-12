#pragma once

// Erases all persistent controller data except the Wi-Fi unique ID, complete
// manufacturing identity, and battery/motor-current calibration, then restarts directly.
bool factory_reset_controller();
