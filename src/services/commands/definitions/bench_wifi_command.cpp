#ifdef POPUP_CONTROLLER_WIFI_BENCH_DIAGNOSTICS
#include <cstring>
#include "services/commands/command_definitions.h"
#include "services/logging/logging.h"
#include "services/utilities/controller_status.h"
#include "services/wifi/bench_diagnostics.h"

namespace {
    void handle_bench_wifi(char* args)
    {
        if (!is_controller_bench_mode_enabled()) {
            LOG("benchWifi requires bench mode.");
            return;
        }
        if (args && !strcmp(args, "status")) log_wifi_bench_status();
        else if (args && !strcmp(args, "resume")) resume_bench_wifi();
        else if (args && !strcmp(args, "app0")) return_to_matching_app0();
        else LOG("Usage: benchWifi <status|resume|app0>");
    }
}

extern const CommandDefinition kBenchWifiCommandDefinition = {
    "benchWifi", "benchWifi <status|resume|app0>", handle_bench_wifi
};
#endif
