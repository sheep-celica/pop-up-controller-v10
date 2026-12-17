#include "services/diagnostics/diagnostics.h"
#include <Arduino.h>
#include "helpers/pop_up.h"
#include "services/logging/logging.h"
#include "services/io/leds.h"
#include "services/io/power.h"
#include "services/logging/statistics_manager.h"
#include "services/inputs/types/sleepy_position_knob.h"
#include "services/utilities/utilities.h"
#include "services/io/io_expanders.h"
#include "services/adjustments/adjustments.h"
#include "config.h"

namespace {
    bool normalize_position_input(bool raw_state)
    {
        return config::pins::POSITION_INPUT_ACTIVE_LOW ? !raw_state : raw_state;
    }
}

PopUp::PopUp(PopUpMotor* motor, int sensing_pin, PopUpId pop_up_id)
    : 
      // Variable initialization
      pop_up_id(pop_up_id),
      motor(motor),
      sensing_pin(sensing_pin),
      winking(false),
      auto_toggle_target(false),
      sleepy_eye_mode(false),
      sleepy_eye_move_time(-1),
      movement_start_time(-1),
      current_target(PopUpState::IDLE),
      previous_target(PopUpState::IDLE),
      is_moving(false),
      motion_disabled_latched_(false),
      fault_pending_(false),
      initialized_(false),
      init_warning_logged_(false),
      state_history_initialized_(false),
      last_raw_state_(PopUpState::IN_BETWEEN),
      last_raw_state_change_ms_(0),
      reported_state_(PopUpState::IN_BETWEEN),
      reported_state_since_ms_(0),
      min_state_persist_ms_(config::pop_up::MIN_STATE_PERSIST_MS),
      sensing_delay_us_(config::pop_up::SENSING_DELAY_US),
      timeout_ms_(config::pop_up::TIMEOUT_MS),
      timing_calibration(PopUpTimingCalibration())
{
}

void PopUp::begin()
{
    pinMode(sensing_pin, OUTPUT);
    digitalWrite(sensing_pin, HIGH);
    initialized_ = true;
    init_warning_logged_ = false;
    state_history_initialized_ = false;
    diagnostic_motor(pop_up_id, MotorSignal::Drive, 0);
    diagnostic_motor(pop_up_id, MotorSignal::Target, static_cast<uint8_t>(current_target));
    diagnostic_motor(pop_up_id, MotorSignal::Sleepy, sleepy_eye_mode);
    diagnostic_motor(pop_up_id, MotorSignal::Disabled, motion_disabled_latched_);
    LOG("%s Pop-up setup finished.", name());
}

void PopUp::set_target(PopUpState target)
{
    if (!initialized_)
    {
        _log_not_initialized_once();
        return;
    }

    if (current_target == PopUpState::TIMEOUT)
    {
        LOG("Pop-up has timed-out! Can not set a new target.");
        return;
    }

    if (motion_disabled_latched_)
    {
        LOG("Pop-up %s movement is disabled by a latched fault. Clear errors or power cycle to move again.", name());
        return;
    }

    // The update function will take care of starting the motor if needed.
    current_target = target;
    diagnostic_motor(pop_up_id, MotorSignal::Target, static_cast<uint8_t>(current_target));
    reset_idle_time();
    if (is_moving)
    {
        // Resetting movement start time to prevent unwanted timeout.
        uint32_t moving_time_ms = millis()-movement_start_time;
        statistics_manager.record_pop_up_move_time(pop_up_id, moving_time_ms);

        movement_start_time = millis();
    }

    if ((target == PopUpState::UP || target == PopUpState::DOWN) && !sleepy_eye_mode)
    {
        PopUpState current_state = get_state();

        if (current_state == target)
        {
          LOG("PopUp %s: Target %d already reached. Staying idle.", name(), static_cast<int>(target));

          if (is_moving)
          {
              LOG("PopUp %s: Target reached while moving. Stopping motor to avoid runaway.", name());
              _stop_motor(StopReason::Interrupted);
          }

          previous_target = target;
          current_target = PopUpState::IDLE;
          diagnostic_motor(pop_up_id, MotorSignal::Target, static_cast<uint8_t>(current_target));
          return;
        }
    }
}

void PopUp::reset_timeout()
{
    motion_disabled_latched_ = false;
    diagnostic_motor(pop_up_id, MotorSignal::Disabled, static_cast<uint8_t>(motion_disabled_latched_));
    current_target = PopUpState::IDLE;
    diagnostic_motor(pop_up_id, MotorSignal::Target, static_cast<uint8_t>(current_target));
    previous_target = PopUpState::IDLE;
    clear_pending_winks();
    winking = false;
    auto_toggle_target = false;
    LOG("PopUp %s movement lockout cleared.", name());
}

void PopUp::latch_motion_disable(const char* reason)
{
    if (motion_disabled_latched_)
    {
        return;
    }

    const char* latched_reason = (reason && reason[0] != '\0') ? reason : "UNKNOWN_FAULT";

    if (is_moving && movement_start_time > 0)
    {
        const uint32_t move_duration_ms = static_cast<uint32_t>(millis() - movement_start_time);
        LOG(
            "PopUp %s: Motion disabled by %s after %lu ms. Coasting motor.",
            name(),
            latched_reason,
            static_cast<unsigned long>(move_duration_ms));
        statistics_manager.record_pop_up_cycle(pop_up_id, move_duration_ms);
    }
    else
    {
        LOG("PopUp %s: Movement disabled by %s.", name(), latched_reason);
    }

    motor->coast();
    diagnostic_motor(pop_up_id, MotorSignal::Drive, 0);
    is_moving = false;
    clear_pending_winks();
    winking = false;
    auto_toggle_target = false;
    motion_disabled_latched_ = true;
    diagnostic_motor(pop_up_id, MotorSignal::Disabled, static_cast<uint8_t>(motion_disabled_latched_));
    previous_target = PopUpState::IDLE;
    current_target = PopUpState::IDLE;
    diagnostic_motor(pop_up_id, MotorSignal::Target, static_cast<uint8_t>(current_target));
    reset_idle_time();
}

void PopUp::set_fault_pending(bool pending)
{
    if (fault_pending_ == pending)
    {
        return;
    }

    fault_pending_ = pending;
    if (pending) clear_pending_winks();
    if (pending && is_moving)
    {
        motor->coast();
        diagnostic_motor(pop_up_id, MotorSignal::Drive, 0);
        is_moving = false;
        reset_idle_time();
    }
}

void PopUp::set_sleepy_eye_mode(bool active)
{
    if (!initialized_)
    {
        _log_not_initialized_once();
        return;
    }

    clear_pending_winks();
    sleepy_eye_mode = active;
    diagnostic_motor(pop_up_id, MotorSignal::Sleepy, static_cast<uint8_t>(sleepy_eye_mode));
    reset_idle_time();
    if (sleepy_eye_mode)
    {
        PopUpState current_state = get_state();
        current_target = PopUpState::UP;
        diagnostic_motor(pop_up_id, MotorSignal::Target, static_cast<uint8_t>(current_target));
    }
}

void PopUp::restore_sleepy_eye_mode(bool active)
{
    if (!initialized_)
    {
        _log_not_initialized_once();
        return;
    }

    sleepy_eye_mode = active;
    diagnostic_motor(pop_up_id, MotorSignal::Sleepy, static_cast<uint8_t>(sleepy_eye_mode));
    sleepy_eye_move_time = -1;
    clear_pending_winks();
    winking = false;
    auto_toggle_target = false;
    previous_target = PopUpState::IDLE;
    current_target = PopUpState::IDLE;
    diagnostic_motor(pop_up_id, MotorSignal::Target, static_cast<uint8_t>(current_target));
}

void PopUp::clear_pending_winks()
{
    if (!wink_queue_.pending()) return;
    LOG("PopUp %s: Cancelled %u pending winks", name(), unsigned(wink_queue_.pending()));
    wink_queue_.clear();
}

bool PopUp::wink_pop_up()
{
    diagnostic_wink(pop_up_id);
  if (!initialized_)
  {
    _log_not_initialized_once();
    return false;
  }
  if (fault_pending_ || is_motion_locked_out()) return false;
  if (current_target != PopUpState::IDLE)
  {
    if (!winking) return false;
    const bool queued = wink_queue_.enqueue();
    LOG("PopUp %s: %s (%u pending)", name(), queued ? "Wink queued" : "Queue full", unsigned(wink_queue_.pending()));
    return queued;
  }

  const PopUpState current_state = get_state();
  const PopUpState new_target = (current_state == PopUpState::DOWN) ? PopUpState::UP : PopUpState::DOWN;

  LOG("PopUp %s: Winking from state %d to %d", name(), static_cast<int>(current_state), static_cast<int>(new_target));

  winking = true;
  auto_toggle_target = true;

  set_target(new_target);
  return true;
}

void PopUp::update()
{
    if (!initialized_)
    {
        _log_not_initialized_once();
        return;
    }

    if (fault_pending_)
    {
      if (is_moving)
      {
          motor->coast();
          diagnostic_motor(pop_up_id, MotorSignal::Drive, 0);
          is_moving = false;
      }
      return;
    }

    if (current_target == PopUpState::IDLE)
    {
      if (is_moving)
      {
          LOG("PopUp %s: Safety stop triggered (IDLE target while motor marked moving).", name());
          _stop_motor(StopReason::Interrupted);
      }

      // Read the state even in IDLE for the first x ms upon start-up to "condition" the sensing circuits
      if (millis() < config::pop_up::FORCE_POLL_PERIOD_MS)
      {
          (void)get_state();
      }

      return;  // No motion handling while IDLE.
    }

    if (motion_disabled_latched_)
    {
      if (is_moving)
      {
          LOG("PopUp %s: Safety stop triggered while movement is latched disabled.", name());
          motor->coast();
          diagnostic_motor(pop_up_id, MotorSignal::Drive, 0);
          is_moving = false;
      }
      return;
    }

    if (current_target == PopUpState::TIMEOUT)
    {
      return;  // No need to update while TIMED OUT
    }

    // Handle targeting to Sleepy Eye Position. The sleepy_eye_move time is calculated later in this function or from set_sleepy_eye_mode.
    if (current_target == PopUpState::IN_BETWEEN)
    {
        uint32_t movement_time = millis() - movement_start_time;
        if (movement_time >= sleepy_eye_move_time)
        {
            LOG("PopUp %s reached sleepy eye position of %d ms in %d ms", name(), sleepy_eye_move_time, movement_time);
            _finish_motion();
            reported_state_ = PopUpState::IN_BETWEEN;
            diagnostic_motor(pop_up_id, MotorSignal::Position, static_cast<uint8_t>(reported_state_));
        }
        return;
    }

    PopUpState current_state = get_state();

    if (current_state != current_target)  // We have a valid target position which the pop-up has not reached yet.
    {
      if (!is_moving)  // Start motor if not running.
      {
          _start_pop_up();
      }

      int elapsed_time = millis() - movement_start_time;

      if (elapsed_time > timeout_ms_)  // Disable motor if position is not reached in reasonable time
      {
          _stop_motor(StopReason::Timeout);
      }
    }
    else
    {
      if (current_target == PopUpState::UP && sleepy_eye_mode)
      {
        LOG("Pop-up %s reached the UP position with scheduled Sleepy Eye mode. Moving to Sleepy Eye Position now.", name());

        sleepy_eye_move_time = _get_sleepy_eye_move_time();
        current_target = PopUpState::IN_BETWEEN;
        diagnostic_motor(pop_up_id, MotorSignal::Target, static_cast<uint8_t>(current_target));

        if (is_moving)
        {
            uint32_t moving_time_ms = millis()-movement_start_time;
            statistics_manager.record_pop_up_move_time(pop_up_id, moving_time_ms);
            movement_start_time = millis();
            return;
        }

        _start_pop_up();
        return;
      }

      if (previous_target == PopUpState::UP && current_target == PopUpState::DOWN)
      {
        uint32_t time_to_go_down_ms = millis() - movement_start_time;
        float battery_voltage = read_battery_voltage();
        LOG("PopUp %s Reached DOWN position from UP position in %d ms at voltage %.1f V. Saving to PopupTimingCalibration.", name(), time_to_go_down_ms, battery_voltage);
        timing_calibration.add_sample(battery_voltage, time_to_go_down_ms);
      }

      if (auto_toggle_target)
      {
        auto_toggle_target = false;
        // Toggle to opposite target (UP <-> DOWN)
        PopUpState new_target = (current_target == PopUpState::DOWN) ? PopUpState::UP : PopUpState::DOWN;
        LOG("PopUp %s: Auto-Retarget from %d to %d", name(), static_cast<int>(current_target), static_cast<int>(new_target));
        set_target(new_target);
        return;
      }

      _finish_motion();
    }
}

PopUpState PopUp::get_state() const
{
    if (!initialized_)
    {
        _log_not_initialized_once();
        return PopUpState::IN_BETWEEN;
    }

    const uint32_t now_ms = millis();
    const PopUpState raw_state = _read_raw_state_once();

    if (!state_history_initialized_)
    {
        state_history_initialized_ = true;
        last_raw_state_ = raw_state;
        last_raw_state_change_ms_ = now_ms;
        reported_state_ = raw_state;
        diagnostic_motor(pop_up_id, MotorSignal::Position, static_cast<uint8_t>(reported_state_));
        reported_state_since_ms_ = now_ms;
        return reported_state_;
    }

    if (raw_state != last_raw_state_)
    {
        last_raw_state_ = raw_state;
        last_raw_state_change_ms_ = now_ms;
    }

    const uint32_t raw_state_age_ms = now_ms - last_raw_state_change_ms_;
    if (reported_state_ != last_raw_state_ && raw_state_age_ms >= min_state_persist_ms_)
    {
        reported_state_ = last_raw_state_;
        diagnostic_motor(pop_up_id, MotorSignal::Position, static_cast<uint8_t>(reported_state_));
        reported_state_since_ms_ = now_ms;
    }

    return reported_state_;
}

uint32_t PopUp::get_min_state_persist_ms() const
{
    return min_state_persist_ms_;
}

void PopUp::set_min_state_persist_ms(uint32_t min_state_persist_ms)
{
    min_state_persist_ms_ = min_state_persist_ms;
}

uint32_t PopUp::get_sensing_delay_us() const
{
    return sensing_delay_us_;
}

void PopUp::set_sensing_delay_us(uint32_t sensing_delay_us)
{
    sensing_delay_us_ = sensing_delay_us;
}

uint32_t PopUp::get_timeout_ms() const
{
    return timeout_ms_;
}

void PopUp::set_timeout_ms(uint32_t timeout_ms)
{
    timeout_ms_ = timeout_ms;
}

PopUpState PopUp::get_target() const
{
    return current_target;
}

PopUpState PopUp::get_previous_target() const
{
    return previous_target;
}

bool PopUp::get_sleepy_eye_mode() const
{
    return sleepy_eye_mode;
}

bool PopUp::is_winking() const
{
    return winking;
}

bool PopUp::is_motion_locked_out() const
{
    return motion_disabled_latched_ || current_target == PopUpState::TIMEOUT;
}

const char* PopUp::name() const
{
    switch (pop_up_id)
    {
        case PopUpId::RH: return "RH";
        case PopUpId::LH: return "LH";
        default:          return "?";
    }
}


// Private helpers
PopUpState PopUp::_read_raw_state_once() const
{
    const int opposite_sensing_pin = sensing_pin == config::pins::RH_SENSE_PIN
        ? config::pins::LH_SENSE_PIN
        : config::pins::RH_SENSE_PIN;

    // Switch sensing circuits.
    digitalWrite(opposite_sensing_pin, LOW);
    digitalWrite(sensing_pin, HIGH);

    delayMicroseconds(sensing_delay_us_);

    const bool up_state = normalize_position_input(digitalRead(config::pins::UP_INPUT_PIN));
    const bool down_state = normalize_position_input(digitalRead(config::pins::DOWN_INPUT_PIN));

    // Switch off sensing circuits.
    digitalWrite(opposite_sensing_pin, LOW);
    digitalWrite(sensing_pin, LOW);

    if (up_state && !down_state)
    {
        return PopUpState::UP;
    }

    if (!up_state && down_state)
    {
        return PopUpState::DOWN;
    }

    return PopUpState::IN_BETWEEN;
}

void PopUp::_log_not_initialized_once() const
{
    if (init_warning_logged_)
    {
        return;
    }

    LOG("PopUp %s ignored call before begin().", name());
    init_warning_logged_ = true;
}

void PopUp::_start_pop_up()
{
    if (motion_disabled_latched_)
    {
        LOG("Startup of %s prevented by pop-up movement being latched disabled.", name());
        return;
    }

    if (current_target == PopUpState::TIMEOUT)
    {
        LOG("Startup of %s prevented by pop-up being in timed-out state.", name());
        return;
    }
    motor->run();
    diagnostic_motor(pop_up_id, MotorSignal::Drive, 1);
    movement_start_time = millis();
    is_moving = true;
    LOG("PopUp %s: Started motor. Target=%d", name(), static_cast<int>(current_target));
}

void PopUp::_finish_motion()
{
    if (!winking || !wink_queue_.take())
    {
        _stop_motor(StopReason::Completed);
        return;
    }

    // Keep the driver running across the cycle boundary. Account for the
    // return stroke once and give the next stroke its own timeout window.
    const uint32_t now = millis();
    if (is_moving)
    {
        statistics_manager.record_pop_up_cycle(pop_up_id, now - movement_start_time);
    }
    previous_target = current_target;
    current_target = previous_target == PopUpState::DOWN ? PopUpState::UP : PopUpState::DOWN;
    diagnostic_motor(pop_up_id, MotorSignal::Target, static_cast<uint8_t>(current_target));
    auto_toggle_target = true;
    movement_start_time = now;
    reset_idle_time();
    LOG("PopUp %s: Starting queued wink (%u pending)", name(), unsigned(wink_queue_.pending()));
}

void PopUp::_stop_motor(StopReason stop_reason)
{
    const bool timed_out = stop_reason == StopReason::Timeout;
    const bool completed = stop_reason == StopReason::Completed;
    // Only log if motor was actually running (avoid logging when movement_start_time is invalid -1)
    if (is_moving && movement_start_time > 0)
    {
        const uint32_t move_duration_ms = static_cast<uint32_t>(millis() - movement_start_time);
        const char* reason = timed_out ? "TIMEOUT" : "normal";
        LOG("PopUp %s: Stopped motor. Reason=%s, Duration=%lu ms",
            name(),
            reason,
            static_cast<unsigned long>(move_duration_ms));
        statistics_manager.record_pop_up_cycle(pop_up_id, move_duration_ms);
    }
 
    if (timed_out)
    {
        LOG("PopUp %s: Starting to coast!", name());
        motor->coast();
        diagnostic_motor(pop_up_id, MotorSignal::Drive, 0);
        report_pop_up_timeout(pop_up_id);
    }
    else
    { 
        LOG("PopUp %s: Starting to brake!", name());
        motor->brake();
        diagnostic_motor(pop_up_id, MotorSignal::Drive, 2);
    }

    is_moving = false;
    if (!completed) clear_pending_winks();
    winking = false;
    PopUpState new_target = (timed_out) ? PopUpState::TIMEOUT : PopUpState::IDLE;
    previous_target = current_target;
    current_target = new_target;
    diagnostic_motor(pop_up_id, MotorSignal::Target, static_cast<uint8_t>(current_target));
    reset_idle_time();
}

int PopUp::_get_sleepy_eye_move_time()
{
    // Load data
    float battery_voltage = read_battery_voltage();
    int expected_time_to_go_down_ms = timing_calibration.get_expected_down_time(battery_voltage);
    sleepy_position_knob.update();
    uint8_t knob_position = sleepy_position_knob.get_position();

    // Map 0..6 to 12.5%, 25%, ... 87.5%
    // 0 -> 0.125
    // 1 -> 0.250
    // ...
    // 6 -> 0.875
    float open_fraction = (knob_position + 1) / 8.0f;

    // Positive adjustment shortens the downward movement, leaving the pop-up more open.
    const int offset_ms = get_sleepy_eye_offset_ms(pop_up_id);

    // Inverse-cosine timing formula
    // t = T/pi * acos(2x - 1)
    float time = (expected_time_to_go_down_ms / PI) * acosf(2.0f * open_fraction - 1.0f);
    int move_time_ms = (time + 0.5f) - offset_ms;
    if (move_time_ms < 0) move_time_ms = 0;

    LOG("Pop-up %s got expected time to go DOWN at %d ms from voltage %.1f. Calculated move time of %dms for knob %d with %+dms open adjustment",
         name(), expected_time_to_go_down_ms, battery_voltage, move_time_ms, knob_position, offset_ms);

    return move_time_ms;
}
