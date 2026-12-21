#include "services/diagnostics/diagnostics.h"
#include "services/inputs/remote_input_actions.h"

#include <Preferences.h>
#include <atomic>

#include "config.h"
#include "services/inputs/light_switch_service.h"
#include "services/inputs/logic/light_switch_up.h"
#include "services/inputs/remote_input_pins.h"
#include "services/io/remote_module.h"
#include "services/logging/logging.h"
#include "services/pop_up_control/pop_up_control.h"

namespace {
    std::atomic<uint32_t> s_button_presses[4]{};
    constexpr char kActionKeys[4][3] = {"a", "b", "c", "d"};
    Preferences s_preferences;
    bool s_loaded = false;
    RemoteInputActionMapping s_mapping {{
        RemoteInputAction::WINK_RH,
        RemoteInputAction::WINK_LH,
        RemoteInputAction::WINK_BOTH,
        RemoteInputAction::TOGGLE_SLEEPY_EYE
    }};

    void ensure_loaded()
    {
        if (s_loaded) return;
        s_preferences.begin(config::persistence::REMOTE_ACTION_NAMESPACE, false);
        for (uint8_t i = 0; i < 4; ++i) {
            const uint8_t stored = s_preferences.getUChar(
                kActionKeys[i], static_cast<uint8_t>(s_mapping.actions[i]));
            if (is_valid_remote_input_action(stored)) {
                s_mapping.actions[i] = static_cast<RemoteInputAction>(stored);
            }
        }
        s_loaded = true;
    }
}

bool is_valid_remote_input_action(uint8_t action)
{
    return action <= static_cast<uint8_t>(RemoteInputAction::TOGGLE_SLEEPY_EYE);
}

RemoteInputActionMapping get_remote_input_action_mapping()
{
    ensure_loaded();
    return s_mapping;
}

bool set_remote_input_action_mapping(const RemoteInputActionMapping& mapping)
{
    ensure_loaded();
    for (const RemoteInputAction action : mapping.actions) {
        if (!is_valid_remote_input_action(static_cast<uint8_t>(action))) return false;
    }
    for (uint8_t i = 0; i < 4; ++i) {
        if (s_preferences.putUChar(kActionKeys[i], static_cast<uint8_t>(mapping.actions[i])) != sizeof(uint8_t)) return false;
    }
    s_mapping = mapping;
    return true;
}

bool reset_remote_input_action_mapping_to_defaults()
{
    const RemoteInputActionMapping defaults {{
        RemoteInputAction::WINK_RH,
        RemoteInputAction::WINK_LH,
        RemoteInputAction::WINK_BOTH,
        RemoteInputAction::TOGGLE_SLEEPY_EYE
    }};
    return set_remote_input_action_mapping(defaults);
}

uint32_t remote_input_press_count(uint8_t input)
{
    return input >= 1 && input <= 4 ? s_button_presses[input - 1].load() : 0;
}

void trigger_remote_input_action(uint8_t input)
{
    if (input < 1 || input > 4) return;
    // Show recognized presses even when the action is disabled or inhibited.
    diagnostic_remote(input);
    ++s_button_presses[input - 1];
    if (!is_light_switch_safely_off() && !are_remote_inputs_with_headlights_allowed()) return;

    switch (get_remote_input_action_mapping().actions[input - 1]) {
        case RemoteInputAction::NONE:
            break;
        case RemoteInputAction::WINK_RH:
            if (RH_POP_UP.wink_pop_up()) statistics_manager.record_remote_input_press(input);
            break;
        case RemoteInputAction::WINK_LH:
            if (LH_POP_UP.wink_pop_up()) statistics_manager.record_remote_input_press(input);
            break;
        case RemoteInputAction::WINK_BOTH:
        {
            const bool rh = RH_POP_UP.wink_pop_up();
            const bool lh = LH_POP_UP.wink_pop_up();
            if (rh || lh) statistics_manager.record_remote_input_press(input);
            break;
        }
        case RemoteInputAction::TOGGLE_SLEEPY_EYE:
            LOG("Remote input %u pressed", static_cast<unsigned>(input));
            if (toggle_sleepy_eye_mode()) statistics_manager.record_remote_input_press(input);
            break;
        default:
            break;
    }
}

void update_remote_module_inputs()
{
    // Leave the press in the receiver's pending slot while OFF settles at
    // startup. Repeated frames from a held button won't generate another press.
    static const uint32_t started_ms = millis();
    static bool settling = true;
    if (settling) {
        const uint32_t now_ms = millis();
        const uint32_t delay_ms = get_light_switch_off_delay_ms();
        settling = now_ms - started_ms < delay_ms &&
            !is_light_switch_active() && !is_light_switch_off_for(delay_ms, now_ms) &&
            !are_remote_inputs_with_headlights_allowed();
        if (settling) return;
    }

    uint8_t physical_button = 0;
    while (consume_remote_module_button_press(physical_button)) {
        trigger_remote_input_action(physical_button);
    }
}
