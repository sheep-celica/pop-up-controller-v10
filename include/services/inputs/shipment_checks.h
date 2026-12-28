#pragma once

#include "services/inputs/shipment_test.h"

struct ShipmentChecks : ShipmentTest {
    uint32_t changed = 0, rotated = 0;
    uint32_t last_idle = 0;
    bool armed = false, baseline = false;
    bool pending_wake = false;
    uint32_t wake_us = 0;
    static constexpr uint16_t lights = 7;

    void sample(uint32_t now, uint16_t inputs, bool low, uint8_t knob,
                uint32_t hold_ms, uint32_t knob_ms)
    {
        if (!ready || inputs != 1) pending_wake = false;
        rail = low;
        if (inputs != active) {
            // A different button needs its own released interval. Allow the
            // wake edge to precede a debounced input by up to one hold time.
            if (active != 1 || now - last_idle > hold_ms) armed = false;
            active = inputs;
            changed = now;
        }
        const uint16_t light = active & lights;
        const uint16_t buttons = active & ~lights;
        const bool stable = now - changed >= hold_ms;
        if (active == 1 && !low && stable) {
            baseline = armed = true;
            last_idle = now;
        }
        if (active == 1 && low && now - last_idle > hold_ms) baseline = armed = false;
        if (stable && !buttons && light) {
            detected |= light;
            if (light != 1 && baseline && low) wake |= light;
        }
        // A paired transmission can hold the rail low before decoding.
        // Keep the OFF gate open for that frame, but disarm local presses.
        if (light != 1) ready = false;
        else if (active == 1 && !low && stable && (wake & 6) == 6) ready = true;

        if (buttons && ready && armed && !(buttons & (buttons - 1)) && stable) {
            detected |= buttons;
            if (low) wake |= buttons;
        }
        if (!ready || position != knob) {
            position = knob;
            rotated = now;
        } else if (now - rotated >= knob_ms) {
            positions |= 1U << knob;
        }
    }

    void paired(uint8_t button, bool low, uint32_t now_us, uint32_t window_us)
    {
        if (!ready || active != 1 || button < 1 || button > 4) return;
        const uint16_t bit = 1U << (7 + button);
        detected |= bit;
        if (low || (pending_wake && now_us - wake_us <= window_us)) wake |= bit;
        pending_wake = false;
    }
};
