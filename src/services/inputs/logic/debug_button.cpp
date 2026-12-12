#include "services/inputs/logic/debug_button.h"
#include "services/inputs/inputs_manager.h"
#include "services/logging/logging.h"
#include "services/maintenance/factory_reset.h"
#include "config.h"
#include "services/inputs/light_switch_service.h"


// ---------- Debug Button (Internal Expander GPIO) ----------
#if POPUP_CONTROLLER_BOARD_USES_LOCAL_TCA6408A
static InputPin debug_button_pin {
    .backend = InputBackend::FAULT_EXPANDER,
    .expander_pin = config::pins::fault_expander::DEBUG_BUTTON_PIN
};
#else
static InputPin debug_button_pin {
    .backend = InputBackend::INTERNAL_EXPANDER,
    .expander_pin = config::pins::internal_expander::DEBUG_BUTTON_PIN
};
#endif

Input debug_button(
    debug_button_pin,
    true,    // active low
    30       // debounce ms
);

namespace {
    constexpr uint32_t k_factory_reset_hold_ms = 10000;
    bool s_long_press_reported = false;
}

// ---------- Debug Button Logic --------------
// Runs every loop AFTER all inputs have been updated by InputManager.
void debug_button_update(uint32_t now_ms)
{
    if (get_light_switch_state() != LightSwitchState::OFF)
    {
        s_long_press_reported = true;
        return;
    }

    if (debug_button.is_low())
    {
        s_long_press_reported = false;
    }
    else if (!s_long_press_reported && debug_button.get_stable_state_time() >= k_factory_reset_hold_ms)
    {
        s_long_press_reported = true;
        LOG("Debug button: held for at least %lu ms with light switch OFF. Starting factory reset.",
            static_cast<unsigned long>(k_factory_reset_hold_ms));
        (void)factory_reset_controller();
    }
}

void debug_button_register()
{
    // Register the input so it gets update() called exactly once per loop.
    inputs_manager.add(debug_button);

}
