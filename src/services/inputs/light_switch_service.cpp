#include "services/inputs/light_switch_service.h"

#include <algorithm>

#include "services/inputs/logic/light_switch_hold.h"
#include "services/inputs/logic/light_switch_up.h"

LightSwitchState get_light_switch_state()
{
    if (light_switch_up.is_high()) return LightSwitchState::HEAD;
    if (light_switch_hold.is_high()) return LightSwitchState::HOLD;
    return LightSwitchState::OFF;
}

bool is_light_switch_active()
{
    return get_light_switch_state() != LightSwitchState::OFF;
}

bool is_light_switch_off_for(uint32_t duration_ms, uint32_t now_ms)
{
    return get_light_switch_state() == LightSwitchState::OFF &&
           light_switch_up.stable_state_time(now_ms) >= duration_ms &&
           light_switch_hold.stable_state_time(now_ms) >= duration_ms;
}

bool is_light_switch_active_for(uint32_t duration_ms, uint32_t now_ms)
{
    if (get_light_switch_state() == LightSwitchState::HEAD)
        return light_switch_up.stable_state_time(now_ms) >= duration_ms;
    if (get_light_switch_state() == LightSwitchState::HOLD)
        return light_switch_hold.stable_state_time(now_ms) >= duration_ms;
    return false;
}

uint32_t get_light_switch_state_time(uint32_t now_ms)
{
    if (get_light_switch_state() == LightSwitchState::HEAD)
        return light_switch_up.stable_state_time(now_ms);
    if (get_light_switch_state() == LightSwitchState::HOLD)
        return light_switch_hold.stable_state_time(now_ms);
    return std::min(light_switch_up.stable_state_time(now_ms),
                    light_switch_hold.stable_state_time(now_ms));
}
