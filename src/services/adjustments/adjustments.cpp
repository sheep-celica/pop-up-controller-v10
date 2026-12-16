#include "services/adjustments/adjustments.h"

#include <Preferences.h>

#include "config.h"
#include "services/io/io_expanders.h"

namespace {
    constexpr const char* kIlluminationBrightnessKey = "illum_pct";
    constexpr const char* kRhSleepyEyeOffsetKey = "rh_off_ms";
    constexpr const char* kLhSleepyEyeOffsetKey = "lh_off_ms";

    Preferences s_preferences;
    bool s_initialized = false;
    bool s_loaded = false;
    AdjustmentsConfiguration s_configuration{};

    AdjustmentsConfiguration defaults()
    {
        return {
            config::adjustments::DEFAULT_ILLUMINATION_BRIGHTNESS_PERCENT,
            config::adjustments::DEFAULT_SLEEPY_EYE_OFFSET_MS,
            config::adjustments::DEFAULT_SLEEPY_EYE_OFFSET_MS,
        };
    }

    void ensure_loaded()
    {
        if (!s_initialized)
        {
            s_preferences.begin(config::persistence::ADJUSTMENTS_NAMESPACE, false);
            s_initialized = true;
        }
        if (s_loaded) return;

        s_configuration.illumination_brightness_percent = s_preferences.getUChar(
            kIlluminationBrightnessKey,
            config::adjustments::DEFAULT_ILLUMINATION_BRIGHTNESS_PERCENT);
        s_configuration.rh_sleepy_eye_offset_ms = s_preferences.getShort(
            kRhSleepyEyeOffsetKey,
            config::adjustments::DEFAULT_SLEEPY_EYE_OFFSET_MS);
        s_configuration.lh_sleepy_eye_offset_ms = s_preferences.getShort(
            kLhSleepyEyeOffsetKey,
            config::adjustments::DEFAULT_SLEEPY_EYE_OFFSET_MS);
#if POPUP_CONTROLLER_FEATURE_ADJUSTABLE_SOURCES
        s_configuration.led_software = s_preferences.getBool(config::adjustments::LED_SOFTWARE_KEY, false);
        s_configuration.rh_software = s_preferences.getBool(config::adjustments::RH_SOFTWARE_KEY, false);
#endif
        if (!is_valid_adjustments_configuration(s_configuration)) s_configuration = defaults();
        s_loaded = true;
    }
}

AdjustmentsConfiguration get_adjustments_configuration()
{
    ensure_loaded();
    return s_configuration;
}

bool is_valid_adjustments_configuration(const AdjustmentsConfiguration& configuration)
{
    return configuration.illumination_brightness_percent <=
               config::adjustments::MAX_ILLUMINATION_BRIGHTNESS_PERCENT &&
           configuration.rh_sleepy_eye_offset_ms >= -config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS &&
           configuration.rh_sleepy_eye_offset_ms <= config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS &&
           configuration.lh_sleepy_eye_offset_ms >= -config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS &&
           configuration.lh_sleepy_eye_offset_ms <= config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS;
}

bool save_adjustments_configuration(const AdjustmentsConfiguration& configuration)
{
    if (!is_valid_adjustments_configuration(configuration)) return false;
    ensure_loaded();
    const bool saved =
        s_preferences.putUChar(kIlluminationBrightnessKey, configuration.illumination_brightness_percent) == sizeof(uint8_t) &&
        s_preferences.putShort(kRhSleepyEyeOffsetKey, configuration.rh_sleepy_eye_offset_ms) == sizeof(int16_t) &&
        s_preferences.putShort(kLhSleepyEyeOffsetKey, configuration.lh_sleepy_eye_offset_ms) == sizeof(int16_t);
#if POPUP_CONTROLLER_FEATURE_ADJUSTABLE_SOURCES
    if (saved && configuration.led_software != s_configuration.led_software &&
        !s_preferences.putBool(config::adjustments::LED_SOFTWARE_KEY, configuration.led_software)) return false;
    if (saved && configuration.rh_software != s_configuration.rh_software &&
        !s_preferences.putBool(config::adjustments::RH_SOFTWARE_KEY, configuration.rh_software)) return false;
#endif
    if (saved) s_configuration = configuration;
    return saved;
}

bool reset_adjustments_configuration_to_defaults()
{
    ensure_loaded();
    if (!s_preferences.clear()) return false;
    s_configuration = defaults();
    s_loaded = true;
    return true;
}

int16_t read_rh_offset_pot_ms()
{
    const float volts = internal_ads.readAnalogVolts(static_cast<uint8_t>(config::pins::internal_expander::POP_UP_OFFSET_POT_PIN));
    const auto limit = config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS;
    return static_cast<int16_t>((volts / 3.3f) * limit * 2 - limit);
}

float read_brightness_pot_volts()
{
    return internal_ads.readAnalogVolts(static_cast<uint8_t>(config::pins::internal_expander::LED_ADJUST_POT_PIN));
}

int16_t get_sleepy_eye_offset_ms(PopUpId pop_up_id)
{
    ensure_loaded();
    if (pop_up_id == PopUpId::RH && config::features::HAS_RH_POP_UP_OFFSET_POT && !s_configuration.rh_software)
        return read_rh_offset_pot_ms();
    return pop_up_id == PopUpId::RH
        ? s_configuration.rh_sleepy_eye_offset_ms
        : s_configuration.lh_sleepy_eye_offset_ms;
}
