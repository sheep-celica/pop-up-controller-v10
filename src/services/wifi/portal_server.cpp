#include "services/wifi/portal_server.h"

#include "config.h"

#if POPUP_CONTROLLER_FEATURE_WIFI
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>

#include "services/diagnostics/diagnostics.h"
#include "services/inputs/light_switch_service.h"
#include "services/logging/error_code.h"
#include "services/logging/logging.h"
#include "services/pop_up_control/pop_up_control.h"
#include "services/utilities/controller_status.h"
#include "services/utilities/temperature.h"
#include "services/utilities/utilities.h"
#include "services/wifi/portal_assets.h"
#include "services/wifi/wifi_service.h"

namespace
{
    WebServer s_http(80);
    DNSServer s_dns;
    uint32_t s_started_ms = 0;
    bool s_routes_registered = false;

    String json_string(const char* value)
    {
        String result = "\"";
        if (value)
        {
            for (const char* cursor = value; *cursor; ++cursor)
            {
                const char c = *cursor;
                if (c == '\\' || c == '"') result += '\\';
                if (static_cast<uint8_t>(c) < 0x20) continue;
                result += c;
            }
        }
        result += '"';
        return result;
    }

    const char* bool_json(bool value) { return value ? "true" : "false"; }

    const char* light_switch_name(LightSwitchState state)
    {
        switch (state)
        {
            case LightSwitchState::HEAD: return "HEAD";
            case LightSwitchState::HOLD: return "HOLD";
            case LightSwitchState::OFF: return "OFF";
            default: return "Unknown";
        }
    }

    const char* diagnostic_mode_name(DiagnosticMode mode)
    {
        switch (mode)
        {
            case DiagnosticMode::OFF: return "Off";
            case DiagnosticMode::SELECT: return "Test selection";
            case DiagnosticMode::SWITCH: return "Switch input test";
            case DiagnosticMode::MOTION: return "Motion test";
            default: return "Unknown";
        }
    }

    String temperature_text(TemperatureSensorRole role)
    {
        const TemperatureReadResult reading = read_temperature(role);
        if (!reading.supported) return "Not supported";
        if (!reading.connected) return "Not connected";
        if (!reading.read_ok) return "Read failed";
        return String(reading.celsius, 1) + " \xC2\xB0" "C";
    }

    void send_asset(const char* content_type, const char* content)
    {
        s_http.sendHeader("Cache-Control", "public, max-age=3600");
        s_http.send_P(200, content_type, content);
    }

    void send_page(const char* page)
    {
        String html(portal_assets::PAGE_HTML);
        html.replace("__PAGE__", page);
        s_http.send(200, "text/html; charset=utf-8", html);
    }

    void send_status()
    {
        const WifiServiceStatus wifi = get_wifi_service_status();
        String body;
        body.reserve(700);
        body = "{";
        body += "\"firmware\":" + json_string(get_current_build_version());
        body += ",\"build_timestamp\":" + json_string(get_current_build_timestamp());
        body += ",\"board_name\":" + json_string(config::board::DISPLAY_NAME);
        body += ",\"board_id\":" + json_string(config::board::ID);
        body += ",\"bench_mode\":" + String(bool_json(is_controller_bench_mode_enabled()));
        body += ",\"light_switch\":" + json_string(light_switch_name(get_light_switch_state()));
        body += ",\"rh_state\":" + json_string(pop_up_state_name(RH_POP_UP.get_state()));
        body += ",\"lh_state\":" + json_string(pop_up_state_name(LH_POP_UP.get_state()));
        body += ",\"battery_voltage_v\":" + String(read_battery_voltage(), 2);
        body += ",\"hotspot_temperature\":" + json_string(temperature_text(TemperatureSensorRole::Hotspot).c_str());
        body += ",\"ambient_temperature\":" + json_string(temperature_text(TemperatureSensorRole::Ambient).c_str());
        body += ",\"unique_id\":" + json_string(wifi.unique_id);
        body += ",\"ssid\":" + json_string(wifi.ssid);
        body += ",\"hostname\":" + json_string(wifi.hostname);
        body += ",\"ip\":" + json_string(WiFi.softAPIP().toString().c_str());
        body += ",\"clients\":" + String(wifi.connected_clients);
        body += ",\"wifi_uptime_s\":" + String((millis() - s_started_ms) / 1000U);
        body += ",\"error_count\":" + String(error_log_manager.get_error_count());
        body += "}";
        s_http.send(200, "application/json", body);
    }

    void send_statistics()
    {
        const StatisticsCounters& c = statistics_manager.counters();
        String body;
        body.reserve(520);
        body = "{";
        body += "\"boot_count\":" + String(c.boot_count);
        body += ",\"total_runtime_s\":" + String(c.total_run_time_s);
        body += ",\"rh_cycles\":" + String(c.rh_pop_up_cycles);
        body += ",\"lh_cycles\":" + String(c.lh_pop_up_cycles);
        body += ",\"rh_move_time_ms\":" + String(c.rh_pop_up_move_time_ms);
        body += ",\"lh_move_time_ms\":" + String(c.lh_pop_up_move_time_ms);
        body += ",\"rh_errors\":" + String(c.rh_pop_up_error_count);
        body += ",\"lh_errors\":" + String(c.lh_pop_up_error_count);
        body += ",\"rh_button_presses\":" + String(c.rh_button_presses);
        body += ",\"lh_button_presses\":" + String(c.lh_button_presses);
        body += ",\"bh_button_presses\":" + String(c.bh_button_presses);
        body += ",\"remote_1_presses\":" + String(c.remote_input_1_presses);
        body += ",\"remote_2_presses\":" + String(c.remote_input_2_presses);
        body += ",\"remote_3_presses\":" + String(c.remote_input_3_presses);
        body += ",\"remote_4_presses\":" + String(c.remote_input_4_presses);
        body += "}";
        s_http.send(200, "application/json", body);
    }

    void send_manufacturing()
    {
        const ManufacturingData m = get_manufacturing_data();
        const WifiServiceStatus wifi = get_wifi_service_status();
        String body;
        body.reserve(600);
        body = "{";
        body += "\"loaded\":" + String(bool_json(m.loaded));
        body += ",\"locked\":" + String(bool_json(m.locked));
        body += ",\"manufacture_date\":" + json_string(m.manufacture_date);
        body += ",\"serial_number\":" + json_string(m.serial_number);
        body += ",\"board_serial\":" + json_string(m.board_serial);
        body += ",\"board_revision\":" + json_string(m.board_revision);
        body += ",\"car_model\":" + json_string(m.car_model);
        body += ",\"initial_firmware\":" + json_string(m.initial_fw_version);
        body += ",\"compiled_board\":" + json_string(config::board::DISPLAY_NAME);
        body += ",\"unique_id\":" + json_string(wifi.unique_id);
        body += "}";
        s_http.send(200, "application/json", body);
    }

    void send_errors()
    {
        const uint8_t count = error_log_manager.get_error_count();
        String body;
        body.reserve(100 + (static_cast<size_t>(count) * 145));
        body = "{\"count\":" + String(count);
        body += ",\"new_since_boot\":" + String(bool_json(has_error_reported_since_boot()));
        body += ",\"entries\":[";
        for (uint8_t i = 0; i < count; ++i)
        {
            ErrorLog entry{};
            if (!error_log_manager.get_error_newest_first(i, entry)) continue;
            if (i) body += ',';
            body += "{\"name\":" + json_string(error_code_to_string(entry.error_code));
            body += ",\"code\":" + String(static_cast<uint8_t>(entry.error_code));
            body += ",\"timestamp_ms\":" + String(entry.timestamp_ms);
            body += ",\"boot_count\":" + String(entry.boot_count);
            body += ",\"battery_mv\":" + String(entry.battery_voltage_mv);
            body += ",\"temperature_decic\":" + String(entry.temperature_decic) + "}";
        }
        body += "]}";
        s_http.send(200, "application/json", body);
    }

    void send_diagnostics()
    {
        String body = "{";
        body += "\"mode\":" + json_string(diagnostic_mode_name(diagnostics_mode()));
        body += ",\"active\":" + String(bool_json(diagnostics_active()));
        body += ",\"motion_active\":" + String(bool_json(diagnostics_motion_active()));
        body += ",\"light_switch_off\":" + String(bool_json(diagnostics_light_switch_off()));
        body += ",\"bench_mode\":" + String(bool_json(is_controller_bench_mode_enabled()));
        body += "}";
        s_http.send(200, "application/json", body);
    }

    void register_routes()
    {
        s_http.on("/", HTTP_GET, [] { send_asset("text/html; charset=utf-8", portal_assets::INDEX_HTML); });
        s_http.on("/assets/app.css", HTTP_GET, [] { send_asset("text/css; charset=utf-8", portal_assets::APP_CSS); });
        s_http.on("/assets/app.js", HTTP_GET, [] { send_asset("application/javascript; charset=utf-8", portal_assets::APP_JS); });
        const char* pages[] = {"overview", "statistics", "manufacturing", "errors", "configuration", "diagnostics", "firmware"};
        for (const char* page : pages)
        {
            const String path = String('/') + page;
            s_http.on(path.c_str(), HTTP_GET, [page] { send_page(page); });
        }
        s_http.on("/api/status", HTTP_GET, send_status);
        s_http.on("/api/statistics", HTTP_GET, send_statistics);
        s_http.on("/api/manufacturing", HTTP_GET, send_manufacturing);
        s_http.on("/api/errors", HTTP_GET, send_errors);
        s_http.on("/api/diagnostics", HTTP_GET, send_diagnostics);
        s_http.on("/generate_204", HTTP_GET, [] { s_http.sendHeader("Location", "/", true); s_http.send(302); });
        s_http.on("/hotspot-detect.html", HTTP_GET, [] { send_asset("text/html; charset=utf-8", portal_assets::INDEX_HTML); });
        s_http.onNotFound([] { s_http.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true); s_http.send(302); });
    }
}

bool PortalServer::start(const char* hostname)
{
    if (running_) return true;
    if (!s_routes_registered)
    {
        register_routes();
        s_routes_registered = true;
    }
    s_dns.start(53, "*", WiFi.softAPIP());
    if (MDNS.begin(hostname)) MDNS.addService("http", "tcp", 80);
    s_http.begin();
    s_started_ms = millis();
    running_ = true;
    return true;
}

void PortalServer::stop()
{
    if (!running_) return;
    s_http.stop();
    s_dns.stop();
    MDNS.end();
    running_ = false;
}

void PortalServer::process()
{
    if (!running_) return;
    s_dns.processNextRequest();
    s_http.handleClient();
}

bool PortalServer::running() const { return running_; }

#else
bool PortalServer::start(const char*) { return false; }
void PortalServer::stop() {}
void PortalServer::process() {}
bool PortalServer::running() const { return false; }
#endif
