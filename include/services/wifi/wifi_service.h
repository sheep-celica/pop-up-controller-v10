#pragma once

#include <cstdint>

#include "types/light_switch_state.h"

struct WifiServiceStatus
{
    bool supported = false;
    bool initialized = false;
    bool requested_on = false;
    bool running = false;
    uint8_t connected_clients = 0;
    const char* unique_id = "";
    const char* ssid = "";
    const char* hostname = "";
};

void setup_wifi_service();
void update_wifi_service(bool bench_mode,
                         bool shipment_finalization,
                         LightSwitchState light_switch_state,
                         uint32_t light_switch_state_duration_ms);
WifiServiceStatus get_wifi_service_status();
bool is_manufacturing_wifi_override_enabled();
void set_manufacturing_wifi_override_enabled(bool enabled);
