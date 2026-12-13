#pragma once

// Erases all persistent controller data except the Wi-Fi unique ID, complete
// manufacturing identity, battery/motor-current calibration, and lifetime
// statistics, then restarts directly.
bool factory_reset_controller();
