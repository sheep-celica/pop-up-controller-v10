#pragma once

#include <cstdint>
#include "services/io/motors.h"

enum class PortalCommandType : uint8_t
{
    SET_SLEEPY_HEADLIGHTS,
    SET_SLEEPY_OVERRIDE,
    SET_POP_UP_RUNTIME,
    SET_POP_UP_TIMEOUT,
    SET_LIGHT_SWITCH_DELAYS,
    SET_ALIGNMENT,
    SET_BRIGHTNESS,
    PREVIEW_ILLUMINATION,
    SET_REMOTE_HEADLIGHTS,
    SET_REMOTE_MAPPING,
    SET_REMOTE_ACTIONS,
    START_REMOTE_PAIRING,
    SET_REMOTE_MODULE_INSTALLED,
    SET_ILLUMINATION_REPORTING,
    SET_STALL_PROTECTION,
    SET_POWER_CONFIGURATION,
    SET_BATTERY_CALIBRATION,
    RUN_MOTOR_CURRENT_CALIBRATION,
    SAVE_MOTOR_CURRENT_CALIBRATION,
    SAVE_TIMING_CALIBRATION,
    SAVE_MANUFACTURING_IDENTITY,
    SET_WIFI_ENABLED,
    SET_WIFI_PASSWORD,
    CLEAR_ERRORS,
    REBOOT,
    FACTORY_RESET,
    FINALIZE_FOR_SHIPMENT,
};

enum class PortalMotorCalibrationStatus : uint8_t
{
    IDLE,
    QUEUED,
    RUNNING,
    COMPLETE,
    FAILED,
};

struct PortalMotorCalibrationState
{
    PortalMotorCalibrationStatus status;
    MotorCalibrationScope scope;
    MotorCurrentCalibrationResult result;
    uint32_t revision;
};

struct PortalCommand
{
    PortalCommandType type;
    bool enabled;
    uint8_t values8[8];
    uint32_t values32[4];
    uint64_t values64[2];
    float values_float[2];
    char text[64];
    char manufacture_date[32];
    char product_serial[13];
    char board_serial[40];
    char board_revision[24];
    char intended_car[40];
};

enum class PortalResetStatus { IDLE, PENDING, COMPLETE, FAILED };
PortalResetStatus request_portal_reset(bool shipment);

bool setup_portal_commands();
bool enqueue_portal_command(const PortalCommand& command);
void process_portal_commands();
PortalMotorCalibrationState get_portal_motor_calibration_state();
bool mark_portal_motor_calibration_queued(MotorCalibrationScope scope, uint32_t duration_ms);
void cancel_portal_motor_calibration_queue();
