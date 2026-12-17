#include "services/wifi/wifi_activation_policy.h"

#include "config/wifi_config.h"

bool WifiActivationPolicy::update(bool feature_available,
                                  bool bench_mode,
                                  bool shipment_finalization,
                                  bool manufacturing_override,
                                  LightSwitchState light_switch_state,
                                  uint32_t light_switch_state_duration_ms,
                                  bool recorder_hold)
{
    if (!feature_available)
    {
        requested_on_ = false;
    }
    else if (shipment_finalization)
    {
        // Keep an already-running manufacturing portal available for final
        // inspection and export. Shipment mode never starts Wi-Fi by itself.
    }
    else if (bench_mode || manufacturing_override || (recorder_hold && requested_on_))
    {
        requested_on_ = true;
    }
    else if (!requested_on_)
    {
        if (light_switch_state == LightSwitchState::OFF &&
            light_switch_state_duration_ms >= config::wifi::NORMAL_MODE_START_DELAY_MS)
        {
            requested_on_ = true;
        }
    }
    else if (light_switch_state != LightSwitchState::OFF &&
             light_switch_state_duration_ms >= config::wifi::NORMAL_MODE_STOP_DELAY_MS)
    {
        requested_on_ = false;
    }

    return requested_on_;
}

bool WifiActivationPolicy::requested_on() const { return requested_on_; }
