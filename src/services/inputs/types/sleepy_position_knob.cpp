#include "services/inputs/types/sleepy_position_knob.h"
#include "services/logging/logging.h"
#include "config.h"
#include "services/inputs/types/knob_thresholds.h"

// Global instance 
SleepyPositionKnob sleepy_position_knob(config::pins::SLEEPY_EYE_KNOB_PIN);

SleepyPositionKnob::SleepyPositionKnob(gpio_num_t analog_pin)
    : analog_pin(analog_pin),
      raw_value(0),
      position(0),
      last_position(0),
      position_override_enabled(false),
      position_override(config::pop_up::DEFAULT_SLEEPY_EYE_POSITION_OVERRIDE)
{
}

void SleepyPositionKnob::update()
{
    if (position_override_enabled)
    {
        last_position = position;
        position = position_override;
        return;
    }

    uint32_t sum = 0;

    for (uint8_t i = 0; i < sample_count; ++i)
    {
        sum += analogRead(analog_pin);
    }

    raw_value = static_cast<int>(sum / sample_count);

    last_position = position;
    position = classify_position(raw_value);
}

void SleepyPositionKnob::print_diagnostic() const
{
    SleepyPositionKnob physical(analog_pin);
    constexpr unsigned batches = config::shipment_test::KNOB_BATCHES;
    int minimum = INT_MAX, maximum = 0, total = 0;
    uint32_t mv = 0;
    for (unsigned i = 0; i < batches; ++i) {
        physical.update();
        const int raw = physical.raw_value;
        if (raw < minimum) minimum = raw;
        if (raw > maximum) maximum = raw;
        total += raw;
        mv += analogReadMilliVolts(analog_pin);
    }
    const int average = total / batches;
    LOG("SLEEPY_KNOB gpio=%d raw_avg=%d raw_min=%d raw_max=%d mv_avg=%u position=%u",
        int(analog_pin), average, minimum, maximum, unsigned(mv / batches),
        unsigned(classify_position(average) + 1));
}

void SleepyPositionKnob::set_position_override(bool enabled, uint8_t override_position)
{
    position_override_enabled = enabled;
    position_override = override_position;
}

bool SleepyPositionKnob::is_position_override_enabled() const
{
    return position_override_enabled;
}

uint8_t SleepyPositionKnob::get_position_override() const
{
    return position_override;
}

uint8_t SleepyPositionKnob::get_position() const
{
    return position;
}

uint8_t SleepyPositionKnob::classify_position(int adc_value) const
{
    return classify_knob(adc_value, config::sleepy_knob::THRESHOLDS);
}
