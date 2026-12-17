#pragma once

#include <cstdint>

#include "types/light_switch_state.h"

class WifiActivationPolicy
{
public:
    bool update(bool feature_available,
                bool bench_mode,
                bool shipment_finalization,
                bool manufacturing_override,
                LightSwitchState light_switch_state,
                uint32_t light_switch_state_duration_ms,
                bool recorder_hold = false);

    bool requested_on() const;

private:
    bool requested_on_ = false;
};
