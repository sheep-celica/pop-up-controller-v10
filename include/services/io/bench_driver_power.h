#pragma once

#include "config.h"

// A USB-only DRV8873 may assert nFAULT without motor supply. Keep movement
// inhibited while asserted, but count only powered time toward a latched fault.
inline bool defer_driver_fault(bool bench_mode, float volts, uint32_t& active_since_ms)
{
    if (!bench_mode || !(volts < config::motors::drv8243::BENCH_POWER_OFF_V)) return false;
    active_since_ms = 0;
    return true;
}

// Require two consecutive samples for either edge. A persistent fault on a
// powered board must never cause repeated resets of the shared driver pair.
class BenchDriverPower {
public:
    bool sample(float volts)
    {
        const bool transition = powered_
            ? volts < config::motors::drv8243::BENCH_POWER_OFF_V
            : volts >= config::utilities::BENCH_MODE_MAX_BATTERY_V;
        if (transition && pending_) {
            powered_ = !powered_;
            pending_ = false;
            return powered_;
        }
        pending_ = transition;
        return false;
    }

    bool ready() const { return powered_ && !pending_; }

private:
    bool powered_ = false;
    bool pending_ = false;
};
