#include "services/pop_up_control/pop_up_control.h"
#include "services/logging/logging.h"
#include "services/inputs/logic/light_switch_up.h"
#include "services/inputs/light_switch_service.h"
#include "services/inputs/types/sleepy_position_knob.h"
#include "services/io/leds.h"
#include "services/io/motors.h"
#include "config.h"

// Main motor adapters and Pop-up classes
#if POPUP_CONTROLLER_BOARD_USES_DRV8243_MOTOR_DRIVER
DRV8243PopUpMotor RH_POP_UP_MOTOR(&RH_DRV8243_MOTOR);
DRV8243PopUpMotor LH_POP_UP_MOTOR(&LH_DRV8243_MOTOR);
#else
MotorControllerPopUpMotor RH_POP_UP_MOTOR(&RH_MOTOR);
MotorControllerPopUpMotor LH_POP_UP_MOTOR(&LH_MOTOR);
#endif

PopUp RH_POP_UP(&RH_POP_UP_MOTOR, config::pins::RH_SENSE_PIN, PopUpId::RH);
PopUp LH_POP_UP(&LH_POP_UP_MOTOR, config::pins::LH_SENSE_PIN, PopUpId::LH);

Preferences RH_PREFS;
Preferences LH_PREFS;

namespace {
  constexpr const char* kAllowSleepyEyeWithHeadlightsKey = "allow_hd";
  constexpr const char* kSleepyEyeModeStateKey = "mode_on";
  constexpr const char* kSleepyEyePositionOverrideEnabledKey = "pos_ovr";
  constexpr const char* kSleepyEyePositionOverrideKey = "pos";
  constexpr const char* kMinStatePersistMsKey = "min_p_ms";
  constexpr const char* kSensingDelayUsKey = "sns_d_us";
  constexpr const char* kTimeoutMsKey = "timeout_ms";
  constexpr const char* kLightSwitchHeadDelayMsKey = "head_d_ms";
  constexpr const char* kLightSwitchOffDelayMsKey = "off_d_ms";

  Preferences s_sleepy_eye_config_preferences;
  bool s_sleepy_eye_config_initialized = false;
  bool s_allow_sleepy_eye_with_headlights_loaded = false;
  bool s_allow_sleepy_eye_with_headlights = false;
  bool s_sleepy_eye_mode_state_loaded = false;
  bool s_sleepy_eye_mode_state = false;
  bool s_sleepy_eye_position_override_loaded = false;

  Preferences s_pop_up_runtime_config_preferences;
  bool s_pop_up_runtime_config_initialized = false;
  bool s_pop_up_runtime_config_loaded = false;
  uint32_t s_pop_up_min_state_persist_ms = config::pop_up::MIN_STATE_PERSIST_MS;
  uint32_t s_pop_up_sensing_delay_us = config::pop_up::SENSING_DELAY_US;
  uint32_t s_pop_up_timeout_ms = config::pop_up::TIMEOUT_MS;
  uint32_t s_light_switch_head_delay_ms = config::pop_up::DELAY_TO_GO_UP_MS;
  uint32_t s_light_switch_off_delay_ms = config::pop_up::DELAY_TO_GO_DOWN_MS;

  WinkQueueSettings s_wink_queue;

  void apply_wink_queue_settings()
  {
    RH_POP_UP.configure_wink_queue(s_wink_queue);
    LH_POP_UP.configure_wink_queue(s_wink_queue);
  }

  void apply_pop_up_runtime_config()
  {
    RH_POP_UP.set_min_state_persist_ms(s_pop_up_min_state_persist_ms);
    LH_POP_UP.set_min_state_persist_ms(s_pop_up_min_state_persist_ms);
    RH_POP_UP.set_sensing_delay_us(s_pop_up_sensing_delay_us);
    LH_POP_UP.set_sensing_delay_us(s_pop_up_sensing_delay_us);
    RH_POP_UP.set_timeout_ms(s_pop_up_timeout_ms);
    LH_POP_UP.set_timeout_ms(s_pop_up_timeout_ms);
  }

  void ensure_sleepy_eye_config_loaded()
  {
    if (!s_sleepy_eye_config_initialized)
    {
      s_sleepy_eye_config_preferences.begin(config::persistence::SLEEPY_EYE_NAMESPACE, false);
      s_sleepy_eye_config_initialized = true;
    }

    if (!s_allow_sleepy_eye_with_headlights_loaded)
    {
      if (s_sleepy_eye_config_preferences.isKey(kAllowSleepyEyeWithHeadlightsKey))
      {
        s_allow_sleepy_eye_with_headlights = s_sleepy_eye_config_preferences.getBool(
          kAllowSleepyEyeWithHeadlightsKey,
          false);
      }
      else
      {
        s_allow_sleepy_eye_with_headlights = false;
      }

      s_allow_sleepy_eye_with_headlights_loaded = true;
    }

    if (!s_sleepy_eye_mode_state_loaded)
    {
      s_sleepy_eye_mode_state = s_sleepy_eye_config_preferences.getBool(
        kSleepyEyeModeStateKey,
        false);
      s_sleepy_eye_mode_state_loaded = true;
    }

    if (!s_sleepy_eye_position_override_loaded)
    {
      const bool override_enabled = s_sleepy_eye_config_preferences.getBool(
        kSleepyEyePositionOverrideEnabledKey,
        false);
      uint8_t override_position = s_sleepy_eye_config_preferences.getUChar(
        kSleepyEyePositionOverrideKey,
        config::pop_up::DEFAULT_SLEEPY_EYE_POSITION_OVERRIDE);
      if (override_position > config::pop_up::SLEEPY_EYE_POSITION_MAX)
      {
        override_position = config::pop_up::DEFAULT_SLEEPY_EYE_POSITION_OVERRIDE;
      }
      sleepy_position_knob.set_position_override(override_enabled, override_position);
      s_sleepy_eye_position_override_loaded = true;
    }
  }

  void ensure_pop_up_runtime_config_loaded()
  {
    if (!s_pop_up_runtime_config_initialized)
    {
      s_pop_up_runtime_config_preferences.begin(config::persistence::POP_UP_RUNTIME_NAMESPACE, false);
      s_pop_up_runtime_config_initialized = true;
    }

    if (!s_pop_up_runtime_config_loaded)
    {
      s_wink_queue = WinkQueueSettings::decode(s_pop_up_runtime_config_preferences.getUChar(
        config::persistence::WINK_QUEUE_KEY, WinkQueueSettings{}.encode()));
      apply_wink_queue_settings();
      if (s_pop_up_runtime_config_preferences.isKey(kMinStatePersistMsKey))
      {
        s_pop_up_min_state_persist_ms = s_pop_up_runtime_config_preferences.getUInt(
          kMinStatePersistMsKey,
          config::pop_up::MIN_STATE_PERSIST_MS);
      }
      else
      {
        s_pop_up_min_state_persist_ms = config::pop_up::MIN_STATE_PERSIST_MS;
      }

      if (s_pop_up_runtime_config_preferences.isKey(kSensingDelayUsKey))
      {
        s_pop_up_sensing_delay_us = s_pop_up_runtime_config_preferences.getUInt(
          kSensingDelayUsKey,
          config::pop_up::SENSING_DELAY_US);
      }

      else
      {
        s_pop_up_sensing_delay_us = config::pop_up::SENSING_DELAY_US;
      }

      s_light_switch_head_delay_ms = s_pop_up_runtime_config_preferences.getUInt(
        kLightSwitchHeadDelayMsKey, config::pop_up::DELAY_TO_GO_UP_MS);
      s_light_switch_off_delay_ms = s_pop_up_runtime_config_preferences.getUInt(
        kLightSwitchOffDelayMsKey, config::pop_up::DELAY_TO_GO_DOWN_MS);
      if (s_light_switch_head_delay_ms < config::pop_up::LIGHT_SWITCH_DELAY_MIN_MS || s_light_switch_head_delay_ms > config::pop_up::LIGHT_SWITCH_DELAY_MAX_MS)
        s_light_switch_head_delay_ms = config::pop_up::DELAY_TO_GO_UP_MS;
      if (s_light_switch_off_delay_ms < config::pop_up::LIGHT_SWITCH_DELAY_MIN_MS || s_light_switch_off_delay_ms > config::pop_up::LIGHT_SWITCH_DELAY_MAX_MS)
        s_light_switch_off_delay_ms = config::pop_up::DELAY_TO_GO_DOWN_MS;
      s_pop_up_timeout_ms = s_pop_up_runtime_config_preferences.getUInt(kTimeoutMsKey, config::pop_up::TIMEOUT_MS);
      if (s_pop_up_timeout_ms < config::pop_up::TIMEOUT_MIN_MS || s_pop_up_timeout_ms > config::pop_up::TIMEOUT_MAX_MS)
        s_pop_up_timeout_ms = config::pop_up::TIMEOUT_MS;

      apply_pop_up_runtime_config();
      s_pop_up_runtime_config_loaded = true;
    }
  }
}


// Public functions
void setup_pop_ups()
/*
To be run once in the beginning to perform initial configuration of pop-ups.
*/
{
  setup_motors();
  RH_POP_UP.begin();
  LH_POP_UP.begin();
  ensure_pop_up_runtime_config_loaded();

  // Load calibrations
  RH_PREFS.begin(timing_calibration_namespace(PopUpId::RH), false);
  LH_PREFS.begin(timing_calibration_namespace(PopUpId::LH), false);
  RH_POP_UP.timing_calibration.load_from_preferences(RH_PREFS);
  LH_POP_UP.timing_calibration.load_from_preferences(LH_PREFS);

  ensure_sleepy_eye_config_loaded();
  RH_POP_UP.restore_sleepy_eye_mode(s_sleepy_eye_mode_state);
  LH_POP_UP.restore_sleepy_eye_mode(s_sleepy_eye_mode_state);
  LOG(
    "Restored sleepy eye mode to %s without scheduling pop-up movement.",
    s_sleepy_eye_mode_state ? "ON" : "OFF");
  LOG(
    "ALLOW_SLEEPY_EYE_MODE_WITH_HEADLIGHTS=%s",
    s_allow_sleepy_eye_with_headlights ? "TRUE" : "FALSE");
  LOG(
    "SLEEPY_EYE_POSITION_OVERRIDE enabled=%s position=%u",
    sleepy_position_knob.is_position_override_enabled() ? "TRUE" : "FALSE",
    static_cast<unsigned>(sleepy_position_knob.get_position_override()));
  LOG(
    "MIN_STATE_PERSIST_MS=%lu",
    static_cast<unsigned long>(s_pop_up_min_state_persist_ms));
  LOG(
    "SENSING_DELAY_US=%lu",
    static_cast<unsigned long>(s_pop_up_sensing_delay_us));
}

void update_pop_ups()
/*
Update the pop-ups while active, plus a short startup force-poll window.
*/
{
    update_motors();

    const auto light_switch = get_light_switch_state();
    static auto previous_switch = light_switch;
    if (light_switch != previous_switch)
    {
        RH_POP_UP.clear_pending_winks();
        LH_POP_UP.clear_pending_winks();
    }
    previous_switch = light_switch;

    const bool force_polling_active = millis() < config::pop_up::FORCE_POLL_PERIOD_MS;

    if (RH_POP_UP.get_target() != PopUpState::IDLE || force_polling_active)
    {
        RH_POP_UP.update();
    }

    if (LH_POP_UP.get_target() != PopUpState::IDLE || force_polling_active)
    {
        LH_POP_UP.update();
    }
}

bool are_pop_ups_idle_or_timed_out()
{
    const PopUpState rh_target = RH_POP_UP.get_target();
    const PopUpState lh_target = LH_POP_UP.get_target();

    const bool rh_idle_or_timed_out =
        rh_target == PopUpState::IDLE || RH_POP_UP.is_motion_locked_out();
    const bool lh_idle_or_timed_out =
        lh_target == PopUpState::IDLE || LH_POP_UP.is_motion_locked_out();

    return rh_idle_or_timed_out && lh_idle_or_timed_out;
}

void latch_pop_up_motion_disable(PopUpId pop_up_id, const char* reason)
{
  switch (pop_up_id)
  {
    case PopUpId::RH:
      RH_POP_UP.latch_motion_disable(reason);
      return;

    case PopUpId::LH:
      LH_POP_UP.latch_motion_disable(reason);
      return;
  }
}

void set_pop_up_fault_pending(PopUpId pop_up_id, bool pending)
{
  PopUp& pop_up = pop_up_id == PopUpId::RH ? RH_POP_UP : LH_POP_UP;
  pop_up.set_fault_pending(pending);
}

void safe_move_pop_up_to(PopUp *pop_up, PopUpState target)
{
  if (pop_up->is_motion_locked_out() || pop_up->is_winking() || pop_up->get_sleepy_eye_mode())
  {
    // Do not set target if pop-up is timed out, winking or in sleepy eye mode.
    return;
  }

  if (pop_up->get_target() == PopUpState::IDLE && pop_up->get_previous_target() != target)
  {
    // Set new target if pop-up is IDLE and has not reached this target on previous move.
    LOG("Moving %s Pop-up to %s", pop_up->name(), pop_up_state_name(target));
    pop_up->set_target(target);
  }

  if(pop_up->get_target() != PopUpState::IDLE && pop_up->get_target() != target)
  {
    // Set new target if pop-up is not IDLE but trying to reach a target other than the currently specified.
    LOG("Moving %s Pop-up to %s. Target switched from %s", pop_up->name(), pop_up_state_name(target), pop_up_state_name(pop_up->get_target()));
    pop_up->set_target(target);
  }

}

bool toggle_sleepy_eye_mode()
{
  ensure_sleepy_eye_config_loaded();

  if (RH_POP_UP.is_motion_locked_out() || LH_POP_UP.is_motion_locked_out())
  {
    LOG("Sleepy eye mode toggle blocked: pop-up movement is latched disabled until clearErrors or power cycle.");
    return false;
  }

  const bool sleepy_eye_mode_on = !RH_POP_UP.get_sleepy_eye_mode();

  if (sleepy_eye_mode_on && !s_allow_sleepy_eye_with_headlights && !is_light_switch_safely_off())
  {
    LOG("Sleepy eye mode toggle blocked: headlights are active.");
    LOG("Set ALLOW_SLEEPY_EYE_MODE_WITH_HEADLIGHTS to TRUE to override.");
    return false;
  }

  LOG("Toggling sleepy eye mode to %d", sleepy_eye_mode_on ? 1 : 0);
  RH_POP_UP.set_sleepy_eye_mode(sleepy_eye_mode_on);
  LH_POP_UP.set_sleepy_eye_mode(sleepy_eye_mode_on);
  set_led_state(LedId::SLEEPY_EYE_STATUS, sleepy_eye_mode_on);
  return true;
}

bool is_sleepy_eye_mode_with_headlights_allowed()
{
  ensure_sleepy_eye_config_loaded();
  return s_allow_sleepy_eye_with_headlights;
}

bool set_sleepy_eye_mode_with_headlights_allowed(bool allowed)
{
  ensure_sleepy_eye_config_loaded();

  const size_t bytes_written = s_sleepy_eye_config_preferences.putBool(
    kAllowSleepyEyeWithHeadlightsKey,
    allowed);
  if (bytes_written != sizeof(uint8_t))
  {
    return false;
  }

  s_allow_sleepy_eye_with_headlights = allowed;
  s_allow_sleepy_eye_with_headlights_loaded = true;
  return true;
}

bool save_sleepy_eye_mode_state()
{
  ensure_sleepy_eye_config_loaded();

  const bool sleepy_eye_mode_on = RH_POP_UP.get_sleepy_eye_mode();
  const size_t bytes_written = s_sleepy_eye_config_preferences.putBool(
    kSleepyEyeModeStateKey,
    sleepy_eye_mode_on);

  if (bytes_written != sizeof(uint8_t))
  {
    return false;
  }

  s_sleepy_eye_mode_state = sleepy_eye_mode_on;
  s_sleepy_eye_mode_state_loaded = true;
  return true;
}

void restore_sleepy_eye_mode_indicator()
{
  set_led_state(LedId::SLEEPY_EYE_STATUS, RH_POP_UP.get_sleepy_eye_mode());
}

bool is_sleepy_eye_position_override_enabled()
{
  ensure_sleepy_eye_config_loaded();
  return sleepy_position_knob.is_position_override_enabled();
}

uint8_t get_sleepy_eye_position_override()
{
  ensure_sleepy_eye_config_loaded();
  return sleepy_position_knob.get_position_override();
}

bool set_sleepy_eye_position_override(bool enabled, uint8_t position)
{
  if (position > config::pop_up::SLEEPY_EYE_POSITION_MAX)
  {
    return false;
  }

  ensure_sleepy_eye_config_loaded();
  if (s_sleepy_eye_config_preferences.putUChar(kSleepyEyePositionOverrideKey, position) != sizeof(uint8_t) ||
      s_sleepy_eye_config_preferences.putBool(kSleepyEyePositionOverrideEnabledKey, enabled) != sizeof(uint8_t))
  {
    return false;
  }

  sleepy_position_knob.set_position_override(enabled, position);
  s_sleepy_eye_position_override_loaded = true;
  return true;
}

WinkQueueSettings get_wink_queue_settings()
{
  ensure_pop_up_runtime_config_loaded();
  return s_wink_queue;
}

bool set_wink_queue_settings(bool enabled, uint8_t maximum)
{
  if (maximum > config::pop_up::MAX_QUEUED_WINKS) return false;
  ensure_pop_up_runtime_config_loaded();
  WinkQueueSettings settings;
  settings.enabled = enabled;
  settings.maximum = maximum;
  if (s_pop_up_runtime_config_preferences.putUChar(
        config::persistence::WINK_QUEUE_KEY, settings.encode()) != sizeof(uint8_t)) return false;
  s_wink_queue = settings;
  apply_wink_queue_settings();
  return true;
}

bool reset_pop_up_configuration_to_defaults()
{
  ensure_sleepy_eye_config_loaded();
  ensure_pop_up_runtime_config_loaded();

  if (!s_sleepy_eye_config_preferences.clear() ||
      !s_pop_up_runtime_config_preferences.clear())
  {
    return false;
  }

  s_allow_sleepy_eye_with_headlights = false;
  s_allow_sleepy_eye_with_headlights_loaded = true;
  s_sleepy_eye_mode_state = false;
  s_sleepy_eye_mode_state_loaded = true;
  sleepy_position_knob.set_position_override(false, config::pop_up::DEFAULT_SLEEPY_EYE_POSITION_OVERRIDE);
  s_sleepy_eye_position_override_loaded = true;
  s_wink_queue = {};
  apply_wink_queue_settings();
  RH_POP_UP.restore_sleepy_eye_mode(false);
  LH_POP_UP.restore_sleepy_eye_mode(false);
  restore_sleepy_eye_mode_indicator();
  s_pop_up_min_state_persist_ms = config::pop_up::MIN_STATE_PERSIST_MS;
  s_pop_up_sensing_delay_us = config::pop_up::SENSING_DELAY_US;
  s_pop_up_timeout_ms = config::pop_up::TIMEOUT_MS;
  s_light_switch_head_delay_ms = config::pop_up::DELAY_TO_GO_UP_MS;
  s_light_switch_off_delay_ms = config::pop_up::DELAY_TO_GO_DOWN_MS;
  s_pop_up_runtime_config_loaded = true;
  apply_pop_up_runtime_config();
  return true;
}

uint32_t get_pop_up_min_state_persist_ms()
{
  ensure_pop_up_runtime_config_loaded();
  return s_pop_up_min_state_persist_ms;
}

bool set_pop_up_min_state_persist_ms(uint32_t min_state_persist_ms)
{
  ensure_pop_up_runtime_config_loaded();

  const size_t bytes_written = s_pop_up_runtime_config_preferences.putUInt(
    kMinStatePersistMsKey,
    min_state_persist_ms);
  if (bytes_written != sizeof(uint32_t))
  {
    return false;
  }

  s_pop_up_min_state_persist_ms = min_state_persist_ms;
  s_pop_up_runtime_config_loaded = true;
  apply_pop_up_runtime_config();
  return true;
}

uint32_t get_pop_up_timeout_ms()
{
  ensure_pop_up_runtime_config_loaded();
  return s_pop_up_timeout_ms;
}

bool set_pop_up_timeout_ms(uint32_t timeout_ms)
{
  if (timeout_ms < config::pop_up::TIMEOUT_MIN_MS || timeout_ms > config::pop_up::TIMEOUT_MAX_MS) return false;
  ensure_pop_up_runtime_config_loaded();
  if (s_pop_up_runtime_config_preferences.putUInt(kTimeoutMsKey, timeout_ms) != sizeof(uint32_t)) return false;
  s_pop_up_timeout_ms = timeout_ms;
  apply_pop_up_runtime_config();
  return true;
}

uint32_t get_pop_up_sensing_delay_us()
{
  ensure_pop_up_runtime_config_loaded();
  return s_pop_up_sensing_delay_us;
}

bool set_pop_up_sensing_delay_us(uint32_t sensing_delay_us)
{
  ensure_pop_up_runtime_config_loaded();

  const size_t bytes_written = s_pop_up_runtime_config_preferences.putUInt(
    kSensingDelayUsKey,
    sensing_delay_us);
  if (bytes_written != sizeof(uint32_t))
  {
    return false;
  }

  s_pop_up_sensing_delay_us = sensing_delay_us;
  s_pop_up_runtime_config_loaded = true;
  apply_pop_up_runtime_config();
  return true;
}

uint32_t get_light_switch_head_delay_ms()
{
  ensure_pop_up_runtime_config_loaded();
  return s_light_switch_head_delay_ms;
}

uint32_t get_light_switch_off_delay_ms()
{
  ensure_pop_up_runtime_config_loaded();
  return s_light_switch_off_delay_ms;
}

bool set_light_switch_head_delay_ms(uint32_t delay_ms)
{
  if (delay_ms < config::pop_up::LIGHT_SWITCH_DELAY_MIN_MS || delay_ms > config::pop_up::LIGHT_SWITCH_DELAY_MAX_MS) return false;
  ensure_pop_up_runtime_config_loaded();
  if (s_pop_up_runtime_config_preferences.putUInt(kLightSwitchHeadDelayMsKey, delay_ms) != sizeof(uint32_t)) return false;
  s_light_switch_head_delay_ms = delay_ms;
  return true;
}

bool set_light_switch_off_delay_ms(uint32_t delay_ms)
{
  if (delay_ms < config::pop_up::LIGHT_SWITCH_DELAY_MIN_MS || delay_ms > config::pop_up::LIGHT_SWITCH_DELAY_MAX_MS) return false;
  ensure_pop_up_runtime_config_loaded();
  if (s_pop_up_runtime_config_preferences.putUInt(kLightSwitchOffDelayMsKey, delay_ms) != sizeof(uint32_t)) return false;
  s_light_switch_off_delay_ms = delay_ms;
  return true;
}
