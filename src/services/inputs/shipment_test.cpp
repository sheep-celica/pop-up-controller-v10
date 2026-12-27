#include "services/inputs/shipment_checks.h"
#include "config.h"

#if POPUP_CONTROLLER_FEATURE_WIFI
#include "services/inputs/light_switch_service.h"
#include "services/inputs/types/sleepy_position_knob.h"
#include "services/io/io_expanders.h"
#include "services/io/power.h"
#include "services/inputs/logic/light_switch_up.h"
#include "services/inputs/logic/light_switch_hold.h"
#include "services/inputs/logic/rh_button.h"
#include "services/inputs/logic/lh_button.h"
#include "services/inputs/logic/bh_button.h"
#include "services/inputs/logic/toggle_button.h"
#include "services/inputs/logic/sleepy_eye_button.h"
#include "services/inputs/logic/remote_input_1.h"
#include "services/inputs/logic/remote_input_2.h"
#include "services/inputs/logic/remote_input_3.h"
#include "services/inputs/logic/remote_input_4.h"

namespace {
    using namespace config::shipment_test;
    portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
    ShipmentChecks checks;
    bool running = false;
    uint32_t refreshed = 0;

    bool wake_low()
    {
        return digitalRead(config::pins::power::DEEP_SLEEP_WAKE_PIN) == LOW;
    }

    uint16_t inputs()
    {
        if (!light_switch_up.has_sample() || !light_switch_hold.has_sample()) return 0;
        const auto light = get_light_switch_state();
        uint16_t mask = light == LightSwitchState::OFF ? 1 : light == LightSwitchState::HOLD ? 2 : 4;
        const Input* buttons[] = {&rh_button, &lh_button, &bh_button, &toggle_button,
            &sleepy_eye_button, &remote_input_1, &remote_input_2, &remote_input_3, &remote_input_4};
        const unsigned count = is_external_expander_connected() ? 9 : 5;
        for (unsigned i = 0; i < count; ++i)
            if (buttons[i]->has_sample() && buttons[i]->is_high()) mask |= 1U << (3 + i);
        return mask;
    }
}

ShipmentTest poll_shipment_test(bool restart)
{
    portENTER_CRITICAL(&lock);
    if (restart || !running) checks = ShipmentChecks{};
    running = true;
    refreshed = millis();
    ShipmentTest result = checks;
    portEXIT_CRITICAL(&lock);
    return result;
}

// Only the main loop reads hardware. Keep ADC reads outside the snapshot lock.
bool update_shipment_test()
{
    static uint32_t sampled = 0;
    portENTER_CRITICAL(&lock);
    const auto now = millis();
    if (now - refreshed >= LEASE_MS) running = false;
    const bool enabled = running;
    portEXIT_CRITICAL(&lock);
    if (!enabled || now - sampled < SAMPLE_MS) return enabled;
    sampled = now;
    reset_idle_time();
    static SleepyPositionKnob physical(config::pins::SLEEPY_EYE_KNOB_PIN);
    physical.update();
    const auto mask = inputs();
    const bool low = wake_low();
    portENTER_CRITICAL(&lock);
    checks.sample(now, mask, low, physical.get_position(), HOLD_MS, KNOB_MS);
    portEXIT_CRITICAL(&lock);
    return true;
}

void observe_paired_button(uint8_t button)
{
    portENTER_CRITICAL(&lock);
    if (running && inputs() == 1) checks.paired(button, wake_low());
    portEXIT_CRITICAL(&lock);
}
#else
bool update_shipment_test() { return false; }
void observe_paired_button(uint8_t) {}
#endif
