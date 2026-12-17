#pragma once

#include "config.h"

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
