#pragma once

#include <cstdint>

enum class PortalCommandType : uint8_t
{
    SET_SLEEPY_HEADLIGHTS,
    SET_SLEEPY_OVERRIDE,
    SET_REMOTE_HEADLIGHTS,
    SET_REMOTE_MAPPING,
    SET_ILLUMINATION_REPORTING,
    SET_STALL_PROTECTION,
    SET_IDLE_TIMEOUT,
    SET_FORCED_BENCH,
    SET_BATTERY_CALIBRATION,
    SET_WIFI_ENABLED,
};

struct PortalCommand
{
    PortalCommandType type;
    bool enabled;
    uint8_t values8[4];
    uint32_t values32[2];
    float values_float[2];
};

bool setup_portal_commands();
bool enqueue_portal_command(const PortalCommand& command);
void process_portal_commands();
