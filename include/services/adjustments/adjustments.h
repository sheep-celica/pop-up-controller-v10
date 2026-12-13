#pragma once

#include <cstdint>

#include "helpers/pop_up.h"

struct AdjustmentsConfiguration
{
    uint8_t illumination_brightness_percent;
    int16_t rh_sleepy_eye_offset_ms;
    int16_t lh_sleepy_eye_offset_ms;
};

AdjustmentsConfiguration get_adjustments_configuration();
bool is_valid_adjustments_configuration(const AdjustmentsConfiguration& configuration);
bool save_adjustments_configuration(const AdjustmentsConfiguration& configuration);
bool reset_adjustments_configuration_to_defaults();
int16_t get_sleepy_eye_offset_ms(PopUpId pop_up_id);
