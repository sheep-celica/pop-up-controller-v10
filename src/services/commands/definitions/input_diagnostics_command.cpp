#include "services/commands/command_definitions.h"
#include "services/inputs/shipment_test.h"
#include "services/inputs/types/sleepy_position_knob.h"
#include "services/logging/logging.h"

namespace {
    void read_knob(char* args)
    {
        if (args && *args) {
            LOG("Usage: readSleepyEyeKnob");
            return;
        }
        sleepy_position_knob.print_diagnostic();
    }

#ifdef POPUP_CONTROLLER_BOARD_USES_EXTERNAL_REMOTE_MODULE
    void trace_wake(char* args)
    {
        if (args && *args) {
            LOG("Usage: traceRemoteWake");
            return;
        }
        start_remote_wake_trace();
    }
#endif
}

extern const CommandDefinition kReadSleepyEyeKnobCommandDefinition = {
    "readSleepyEyeKnob", "readSleepyEyeKnob", read_knob, false
};
#ifdef POPUP_CONTROLLER_BOARD_USES_EXTERNAL_REMOTE_MODULE
extern const CommandDefinition kTraceRemoteWakeCommandDefinition = {
    "traceRemoteWake", "traceRemoteWake", trace_wake, false
};
#endif
