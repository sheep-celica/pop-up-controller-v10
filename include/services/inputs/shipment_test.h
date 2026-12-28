#pragma once

#include <cstdint>

struct ShipmentTest {
    // Bits 0..2 OFF/HOLD/HEAD, 3..7 local buttons, 8..11 remote buttons.
    uint16_t detected = 0, wake = 0, active = 0;
    uint8_t positions = 0, position = 255;
    bool ready = false, rail = false;
};

ShipmentTest poll_shipment_test(bool restart);
bool update_shipment_test();
void start_remote_wake_trace();
void observe_paired_button(uint8_t button);
