#ifndef POP_UP_H
#define POP_UP_H

#include <Arduino.h>
#include "helpers/wink_queue.h"
#include "services/pop_up_control/pop_up_timing_calibration.h"
#include "types/pop_up_state.h"
#include "types/pop_up_id.h"
#include "helpers/pop_up_motor.h"

static const char* timing_calibration_namespace(PopUpId id)
{
    switch (id)
    {
        case PopUpId::RH: return "rh_tcal";
        case PopUpId::LH: return "lh_tcal";
        default:          return "uk_tcal";
    }
}



/**
 * @brief PopUp control class
 */
class PopUp
{
public:
    /**
     * @brief Constructor
     *
     * @param motor                 pointer to the motor adapter used to move this pop-up
     * @param sensing_pin           GPIO pin used to sense pop-up position
     * @param pop_up_id             ID of the PopUp. Either RH or LH
     */
    PopUp(PopUpMotor* motor, int sensing_pin, PopUpId pop_up_id);

    /**
     * @brief Initializes pop-up sensing GPIO. Must be called from setup().
     */
    void begin();

    /**
     * @brief Command the pop-up to move to a target position
     *
     * @param target Desired target state (UP or DOWN)
     */
    void set_target(PopUpState target);

    /**
     * @brief Clears timed-out or fault-latched movement lockout state.
     */
    void reset_timeout();

    /**
     * @brief Latches movement disabled until reset_timeout() or power cycle.
     *
     * @param reason Short reason string used for logs.
     */
    void latch_motion_disable(const char* reason);

    // Temporarily inhibit movement while a hardware fault is being qualified.
    // The current target is retained so movement can resume if it clears.
    void set_fault_pending(bool pending);

    // Stop an in-progress diagnostic move immediately without clearing a fault lockout.
    void stop_for_diagnostic_abort();

    /**
     * @brief Update function, must be called regularly from loop()
     */
    void update();

    /**
     * @brief activates or deactivates the sleepy eye mode
     * 
     * @param active whenever the sleepy eye mode should be active or not
     */
    void set_sleepy_eye_mode(bool active);

    /**
     * @brief Restores sleepy-eye mode without commanding motor movement.
     *
     * Intended for startup restoration of persisted state. The pop-up remains
     * idle at its current physical position.
     *
     * @param active whenever sleepy-eye mode should be active or not
     */
    void restore_sleepy_eye_mode(bool active);

    /**
     * @return true if a wink started or was queued.
     */
    bool wink_pop_up();
    void clear_pending_winks();

    /**
     * @brief Get the current state of the pop-up
     *
     * @return PopUpState Current state
     */
    PopUpState get_state() const;

    /**
     * @brief Get the minimum raw-state persistence time before reporting state changes.
     *
     * @return uint32_t Persistence time in milliseconds
     */
    uint32_t get_min_state_persist_ms() const;

    /**
     * @brief Set the minimum raw-state persistence time before reporting state changes.
     *
     * @param min_state_persist_ms Persistence time in milliseconds
     */
    void set_min_state_persist_ms(uint32_t min_state_persist_ms);

    /**
     * @brief Get the sensing settle delay before sampling the pop-up inputs.
     *
     * @return uint32_t Delay in microseconds
     */
    uint32_t get_sensing_delay_us() const;

    /**
     * @brief Set the sensing settle delay before sampling the pop-up inputs.
     *
     * @param sensing_delay_us Delay in microseconds
     */
    void set_sensing_delay_us(uint32_t sensing_delay_us);

    uint32_t get_timeout_ms() const;
    void set_timeout_ms(uint32_t timeout_ms);

    /**
     * @brief Get the current target state of the pop-up
     *
     * @return PopUpState Current target state
     */
    PopUpState get_target() const;
    
    /**
     * @brief Get the previous target state of the pop-up
     *
     * @return PopUpState Current target state
     */
    PopUpState get_previous_target() const;

    /**
     * @brief Gets sleepy eye mode value
     *
     * @return bool Current value of sleepy_eye_mode
     */
    bool get_sleepy_eye_mode() const;

    /**
     * @brief If pop-up is winking or not
     *
     * @return bool Current value of is_winking
     */
    bool is_winking() const;

    /**
     * @brief Whether movement is currently blocked by timeout or latched fault.
     */
    bool is_motion_locked_out() const;

    /**
     * @brief Gets pop-up name
     *
     * @return const char* of PopUpId
     */
    const char* name() const;

    // Publicly accesible enum
    PopUpId pop_up_id;
    PopUpTimingCalibration timing_calibration;

private:
    // Configuration
    PopUpMotor *motor;
    int sensing_pin;
    WinkQueue wink_queue_;
    bool winking;
    bool auto_toggle_target;
    bool sleepy_eye_mode;
    int sleepy_eye_move_time;

    // State tracking
    PopUpState current_target;
    PopUpState previous_target;

    int movement_start_time;
    bool is_moving;
    bool motion_disabled_latched_;
    bool fault_pending_;
    bool initialized_;
    mutable bool init_warning_logged_;
    mutable bool state_history_initialized_;
    mutable PopUpState last_raw_state_;
    mutable uint32_t last_raw_state_change_ms_;
    mutable PopUpState reported_state_;
    mutable uint32_t reported_state_since_ms_;
    uint32_t min_state_persist_ms_;
    uint32_t sensing_delay_us_;
    uint32_t timeout_ms_;



    // Internal helpers
    PopUpState _read_raw_state_once() const;
    void _log_not_initialized_once() const;
    void _start_pop_up();
    void _finish_motion();
    enum class StopReason { Completed, Interrupted, Timeout };
    void _stop_motor(StopReason reason);
    int _get_sleepy_eye_move_time();
    
};

#endif
