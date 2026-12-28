#include "services/inputs/shipment_checks.h"
#include "config.h"

#if POPUP_CONTROLLER_FEATURE_WIFI
#include "services/logging/logging.h"
#include "services/io/remote_module.h"
#include "services/pop_up_control/pop_up_control.h"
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

#ifdef POPUP_CONTROLLER_BOARD_USES_EXTERNAL_REMOTE_MODULE
    constexpr auto wake_pin = config::pins::power::DEEP_SLEEP_WAKE_PIN;
    bool listening = false;
    struct Edges {
        uint32_t falls, last_low_us, last_high_us;
    } edges{}, final_edges{};
    struct Frame {
        uint32_t time_us;
        uint8_t button;
        bool low;
        Edges snapshot;
    } frames[TRACE_FRAMES];
    unsigned frame_count = 0;
    bool tracing = false, report_pending = false;
    uint32_t started_us = 0;

    void IRAM_ATTR wake_edge()
    {
        portENTER_CRITICAL_ISR(&lock);
        const uint32_t now = micros();
        const bool low = digitalRead(wake_pin) == LOW;
        if (low && running && checks.ready && checks.active == 1) {
            checks.wake_us = now;
            checks.pending_wake = true;
        }
        if (tracing) {
            if (low) {
                ++edges.falls;
                edges.last_low_us = now - started_us;
            } else {
                edges.last_high_us = now - started_us;
            }
        }
        portEXIT_CRITICAL_ISR(&lock);
    }

    // Main loop owns the interrupt. A serial trace and the portal can overlap.
    void listen(bool enabled)
    {
        if (enabled == listening) return;
        if (enabled) attachInterrupt(wake_pin, wake_edge, CHANGE);
        else detachInterrupt(wake_pin);
        listening = enabled;
    }

    void update_trace()
    {
        if (tracing && micros() - started_us >= TRACE_MS * 1000U) {
            portENTER_CRITICAL(&lock);
            tracing = false;
            final_edges = edges;
            portEXIT_CRITICAL(&lock);
            report_pending = true;
        }
        if (!report_pending || !are_pop_ups_idle_or_timed_out()) return;
        report_pending = false;
        for (unsigned i = 0; i < frame_count && i < TRACE_FRAMES; ++i) {
            const auto& f = frames[i];
            LOG("WAKE_FRAME button=%u at_us=%u level=%s falls=%u last_low_us=%u last_high_us=%u",
                unsigned(f.button), f.time_us, f.low ? "LOW" : "HIGH", f.snapshot.falls,
                f.snapshot.last_low_us, f.snapshot.last_high_us);
        }
        LOG("WAKE_END frames=%u falls=%u last_low_us=%u last_high_us=%u",
            frame_count, final_edges.falls, final_edges.last_low_us, final_edges.last_high_us);
    }

#endif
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

#ifdef POPUP_CONTROLLER_BOARD_USES_EXTERNAL_REMOTE_MODULE
void start_remote_wake_trace()
{
    if (tracing || report_pending || !is_remote_module_radio_connected() || wake_pin == GPIO_NUM_NC) {
        LOG("Wake trace unavailable: already running or radio/wake pin unavailable.");
        return;
    }
    reset_idle_time();
    frame_count = 0;
    portENTER_CRITICAL(&lock);
    edges = {};
    started_us = micros();
    tracing = true;
    portEXIT_CRITICAL(&lock);
    listen(true);
    LOG("WAKE_BEGIN gpio=%d level=%s duration_ms=%u max_frames=%u",
        int(wake_pin), wake_low() ? "LOW" : "HIGH", TRACE_MS, TRACE_FRAMES);
}

#endif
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
#ifdef POPUP_CONTROLLER_BOARD_USES_EXTERNAL_REMOTE_MODULE
    update_trace();
#endif
    static uint32_t sampled = 0;
    portENTER_CRITICAL(&lock);
    const auto now = millis();
    if (now - refreshed >= LEASE_MS) running = false;
    const bool enabled = running;
    portEXIT_CRITICAL(&lock);
#ifdef POPUP_CONTROLLER_BOARD_USES_EXTERNAL_REMOTE_MODULE
    listen(enabled || tracing);
#endif
    if (!enabled || now - sampled < SAMPLE_MS) return enabled;
    sampled = now;
    reset_idle_time();
    static SleepyPositionKnob physical(config::pins::SLEEPY_EYE_KNOB_PIN);
    physical.update();
    const auto mask = inputs();
    const bool low = wake_low();
    portENTER_CRITICAL(&lock);
    if (checks.pending_wake && micros() - checks.wake_us > REMOTE_WAKE_US)
        checks.pending_wake = false;
    checks.sample(now, mask, low, physical.get_position(), HOLD_MS, KNOB_MS);
    portEXIT_CRITICAL(&lock);
    return true;
}

void observe_paired_button(uint8_t button)
{
    portENTER_CRITICAL(&lock);
    const bool eligible = running && inputs() == 1;
    const auto now = micros();
    const bool low = wake_low();
#ifdef POPUP_CONTROLLER_BOARD_USES_EXTERNAL_REMOTE_MODULE
    if (tracing) {
        if (frame_count < TRACE_FRAMES)
            frames[frame_count] = {now - started_us, button, low, edges};
        ++frame_count;
    }
#endif
    if (eligible) checks.paired(button, low, now, REMOTE_WAKE_US);
    else checks.pending_wake = false;
    portEXIT_CRITICAL(&lock);
}
#else
bool update_shipment_test() { return false; }
void observe_paired_button(uint8_t) {}
#endif
