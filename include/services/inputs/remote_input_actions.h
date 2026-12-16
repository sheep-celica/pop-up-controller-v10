#pragma once

#include <cstdint>

enum class RemoteInputAction : uint8_t
{
    NONE = 0,
    WINK_RH,
    WINK_LH,
    WINK_BOTH,
    TOGGLE_SLEEPY_EYE,
};

struct RemoteInputActionMapping
{
    RemoteInputAction actions[4];
};

bool is_valid_remote_input_action(uint8_t action);
RemoteInputActionMapping get_remote_input_action_mapping();
bool set_remote_input_action_mapping(const RemoteInputActionMapping& mapping);
bool reset_remote_input_action_mapping_to_defaults();

uint32_t remote_input_press_count(uint8_t input_1_to_4);

// Runs the configured action for remote input/button 1..4 (shown as A..D).
void trigger_remote_input_action(uint8_t input_1_to_4);

// Consumes any paired CC1101/EV1527 button frame received this loop.
void update_remote_module_inputs();
