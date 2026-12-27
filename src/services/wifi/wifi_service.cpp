#include "services/wifi/wifi_service.h"

#include "config.h"
#include "services/inputs/shipment_test.h"
#include "services/diagnostics/diagnostics.h"
#include "services/logging/logging.h"
#include "services/wifi/wifi_activation_policy.h"
#include "services/wifi/wifi_identity.h"
#include "services/wifi/bench_diagnostics.h"
#include "services/wifi/portal_server.h"
#include "services/wifi/portal_commands.h"

#if POPUP_CONTROLLER_FEATURE_WIFI
#include <WiFi.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#endif

namespace
{
    WifiIdentity s_identity;
    WifiActivationPolicy s_policy;
    PortalServer s_portal;
    volatile bool s_requested_on = false;
    volatile bool s_running = false;
    volatile bool s_manufacturing_override = false;
    bool s_initialized = false;

#if POPUP_CONTROLLER_FEATURE_WIFI
    TaskHandle_t s_task = nullptr;

    void configure_tx_power()
    {
        constexpr int8_t limit = config::wifi::MAX_TX_POWER_QUARTER_DBM;
        if (limit > 0)
        {
            const esp_err_t result = esp_wifi_set_max_tx_power(limit);
            LOG("Wi-Fi TX limit requested=%.2f dBm, set=%s.", limit / 4.0, esp_err_to_name(result));
        }
        int8_t actual = 0;
        const esp_err_t result = esp_wifi_get_max_tx_power(&actual);
        if (result == ESP_OK)
        {
            LOG("Wi-Fi TX limit readback=%.2f dBm.", actual / 4.0);
        }
        else
        {
            LOG("Wi-Fi TX limit readback failed: %s.", esp_err_to_name(result));
        }
    }

    bool start_radio()
    {
        if (s_running) return true;
        WiFi.persistent(false);
#ifdef POPUP_CONTROLLER_WIFI_BENCH_DIAGNOSTICS
        LOG("Initializing Wi-Fi radio.");
        Serial.flush();
#endif
        WiFi.mode(WIFI_AP);
#ifdef POPUP_CONTROLLER_WIFI_BENCH_DIAGNOSTICS
        LOG("Wi-Fi AP mode result=%d.", int(WiFi.getMode()));
#endif
        WiFi.setHostname(s_identity.hostname());
        const char* password = s_identity.password();
#ifdef POPUP_CONTROLLER_WIFI_BENCH_DIAGNOSTICS
        LOG("Starting access point.");
        Serial.flush();
#endif
        if (!(password[0] ? WiFi.softAP(s_identity.ssid(), password) : WiFi.softAP(s_identity.ssid())))
        {
            WiFi.mode(WIFI_OFF);
            LOG("Wi-Fi SoftAP start failed.");
            return false;
        }
        configure_tx_power();
#ifdef POPUP_CONTROLLER_WIFI_BENCH_DIAGNOSTICS
        LOG("Access point started. Starting portal.");
#endif
        if (!s_portal.start(s_identity.hostname()))
        {
            WiFi.softAPdisconnect(true);
            WiFi.mode(WIFI_OFF);
            LOG("Wi-Fi portal start failed.");
            return false;
        }
        s_running = true;
        LOG("Wi-Fi portal started: SSID=%s IP=%s Host=controller.local", s_identity.ssid(), WiFi.softAPIP().toString().c_str());
        return true;
    }

    void stop_radio()
    {
        if (!s_running) return;
        s_portal.stop();
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_OFF);
        s_running = false;
        LOG("Wi-Fi stopped.");
    }

    void wifi_task(void*)
    {
        for (;;)
        {
            if (s_requested_on && !s_running) start_radio();
            if (!s_requested_on && s_running) stop_radio();
            if (s_running) s_portal.process();
            vTaskDelay(pdMS_TO_TICKS(config::wifi::TASK_POLL_MS));
        }
    }
#endif
}

void setup_wifi_service()
{
#if POPUP_CONTROLLER_FEATURE_WIFI
#ifdef POPUP_CONTROLLER_WIFI_BENCH_DIAGNOSTICS
    setup_wifi_bench_diagnostics();
#endif
    if (!s_identity.initialize()) return;
    if (!s_identity.wifi_enabled())
    {
        s_initialized = true;
        LOG("Wi-Fi portal disabled by stored configuration.");
        return;
    }
    if (!setup_portal_commands())
    {
        LOG("Wi-Fi portal command queue creation failed.");
        return;
    }
    if (xTaskCreatePinnedToCore(wifi_task, "wifi-service", config::wifi::TASK_STACK_SIZE,
                                nullptr, 1, &s_task, 0) != pdPASS)
    {
        LOG("Wi-Fi service task creation failed.");
        return;
    }
    s_initialized = true;
    LOG("Wi-Fi service ready: ID=%s SSID=%s", s_identity.unique_id(), s_identity.ssid());
#endif
}

void update_wifi_service(bool bench_mode,
                         bool shipment_finalization,
                         LightSwitchState light_switch_state,
                         uint32_t light_switch_state_duration_ms)
{
    bool available = config::features::HAS_WIFI && s_identity.wifi_enabled();
#ifdef POPUP_CONTROLLER_WIFI_BENCH_DIAGNOSTICS
    available = available && !wifi_bench_start_blocked();
#endif
    const bool testing = !shipment_finalization && update_shipment_test();
    s_requested_on = s_policy.update(available,
                                     bench_mode,
                                     shipment_finalization,
                                     s_manufacturing_override || testing,
                                     light_switch_state,
                                     light_switch_state_duration_ms,
                                     diagnostics_hold_wifi());
#if POPUP_CONTROLLER_FEATURE_WIFI
    process_portal_commands();
    if (s_requested_on) s_portal.update_snapshot();
#endif
}

WifiServiceStatus get_wifi_service_status()
{
    WifiServiceStatus status;
    status.supported = config::features::HAS_WIFI;
    status.initialized = s_initialized;
    status.requested_on = s_requested_on;
    status.running = s_running;
    status.unique_id = s_identity.unique_id();
    status.ssid = s_identity.ssid();
    status.hostname = s_identity.hostname();
    status.connected_clients = 0;
    return status;
}

bool is_manufacturing_wifi_override_enabled()
{
    return s_manufacturing_override;
}

void set_manufacturing_wifi_override_enabled(bool enabled)
{
    s_manufacturing_override = enabled;
}
