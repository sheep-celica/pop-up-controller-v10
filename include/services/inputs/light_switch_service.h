#pragma once

#include <cstdint>

#include "types/light_switch_state.h"

LightSwitchState get_light_switch_state();
bool is_light_switch_active();
bool is_light_switch_off_for(uint32_t duration_ms, uint32_t now_ms);
bool is_light_switch_active_for(uint32_t duration_ms, uint32_t now_ms);
uint32_t get_light_switch_state_time(uint32_t now_ms);
