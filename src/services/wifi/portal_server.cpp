#include "services/wifi/portal_server.h"

#include "config.h"

#if POPUP_CONTROLLER_FEATURE_WIFI
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>

#include "services/diagnostics/diagnostics.h"
#include "services/inputs/light_switch_service.h"
#include "services/inputs/remote_input_pins.h"
#include "services/io/io_expanders.h"
#include "services/io/motors.h"
#include "services/io/power.h"
#include "services/logging/error_code.h"
#include "services/logging/logging.h"
#include "services/pop_up_control/pop_up_control.h"
#include "services/utilities/controller_status.h"
#include "services/utilities/temperature.h"
#include "services/utilities/utilities.h"
#include "services/wifi/portal_assets.h"
#include "services/wifi/portal_commands.h"
#include "services/wifi/firmware_updater.h"
#include "services/wifi/firmware_update_page.h"
#include "services/wifi/wifi_service.h"
#include "services/wifi/wifi_identity.h"

namespace
{
    WebServer s_http(80);
    DNSServer s_dns;
    uint32_t s_started_ms = 0;
    bool s_routes_registered = false;
    uint32_t s_last_snapshot_ms = 0;
    portMUX_TYPE s_snapshot_lock = portMUX_INITIALIZER_UNLOCKED;
#if POPUP_CONTROLLER_FEATURE_WEB_OTA
    FirmwareUpdater s_updater;
    bool s_upload_succeeded = false;
    bool s_reboot_pending = false;
    uint32_t s_update_last_activity_ms = 0;
    uint32_t s_reboot_requested_ms = 0;
    char s_upload_error[96] = {};
    constexpr uint32_t UPDATE_SESSION_TIMEOUT_MS = 30000U;
#endif

    struct PortalSnapshot
    {
        bool bench_mode = false;
        LightSwitchState light_switch = LightSwitchState::OFF;
        PopUpState rh_state = PopUpState::IDLE;
        PopUpState lh_state = PopUpState::IDLE;
        float battery_voltage_v = 0.0f;
        char hotspot_temperature[24] = "Waiting for reading";
        char ambient_temperature[24] = "Waiting for reading";
    };

    PortalSnapshot s_snapshot;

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
        html.replace("__FW__", get_current_build_version());
        s_http.send(200, "text/html; charset=utf-8", html);
    }

    void send_home()
    {
        String html(portal_assets::INDEX_HTML);
        html.replace("__FW__", get_current_build_version());
        s_http.send(200, "text/html; charset=utf-8", html);
    }

    void send_status()
    {
        const WifiServiceStatus wifi = get_wifi_service_status();
        PortalSnapshot snapshot;
        portENTER_CRITICAL(&s_snapshot_lock);
        snapshot = s_snapshot;
        portEXIT_CRITICAL(&s_snapshot_lock);
        String body;
        body.reserve(700);
        body = "{";
        body += "\"firmware\":" + json_string(get_current_build_version());
        body += ",\"build_timestamp\":" + json_string(get_current_build_timestamp());
        body += ",\"board_name\":" + json_string(config::board::DISPLAY_NAME);
        body += ",\"board_id\":" + json_string(config::board::ID);
        body += ",\"bench_mode\":" + String(bool_json(snapshot.bench_mode));
        body += ",\"light_switch\":" + json_string(light_switch_name(snapshot.light_switch));
        body += ",\"rh_state\":" + json_string(pop_up_state_name(snapshot.rh_state));
        body += ",\"lh_state\":" + json_string(pop_up_state_name(snapshot.lh_state));
        body += ",\"battery_voltage_v\":" + String(snapshot.battery_voltage_v, 2);
        body += ",\"hotspot_temperature\":" + json_string(snapshot.hotspot_temperature);
        body += ",\"ambient_temperature\":" + json_string(snapshot.ambient_temperature);
        body += ",\"unique_id\":" + json_string(wifi.unique_id);
        body += ",\"wifi_enabled\":true";
        body += ",\"ssid\":" + json_string(wifi.ssid);
        body += ",\"hostname\":\"controller\"";
        body += ",\"ip\":\"192.168.4.1\"";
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

    void send_configuration()
    {
        const WifiServiceStatus wifi = get_wifi_service_status();
        const RemoteInputPinMapping mapping = get_remote_input_pin_mapping();
        MotorStallProtectionConfig stall{};
        const bool stall_supported = get_motor_stall_protection_config(stall);
        float battery_a = 1.0f;
        float battery_b = 0.0f;
        const bool battery_calibrated = get_battery_voltage_calibration(battery_a, battery_b);
        String body;
        body.reserve(700);
        body = "{";
        body += "\"sleepy_headlights\":" + String(bool_json(is_sleepy_eye_mode_with_headlights_allowed()));
        body += ",\"sleepy_override_enabled\":" + String(bool_json(is_sleepy_eye_position_override_enabled()));
        body += ",\"sleepy_override_position\":" + String(get_sleepy_eye_position_override());
        body += ",\"remote_headlights\":" + String(bool_json(are_remote_inputs_with_headlights_allowed()));
        body += ",\"remote_mapping\":[" + String(mapping.remote_input_1) + "," + String(mapping.remote_input_2) + "," + String(mapping.remote_input_3) + "," + String(mapping.remote_input_4) + "]";
        body += ",\"illumination_reporting\":" + String(bool_json(is_illumination_fault_reporting_enabled()));
        body += ",\"stall_supported\":" + String(bool_json(stall_supported));
        body += ",\"stall_enabled\":" + String(bool_json(stall.enabled));
        body += ",\"stall_current_a\":" + String(stall.current_a, 2);
        body += ",\"stall_duration_ms\":" + String(stall.duration_ms);
        body += ",\"stall_blanking_ms\":" + String(stall.startup_blanking_ms);
        body += ",\"idle_supported\":" + String(bool_json(is_idle_power_off_supported()));
        body += ",\"idle_timeout_s\":" + String(get_idle_time_to_power_off_seconds());
        body += ",\"forced_bench_configured\":" + String(bool_json(is_forced_bench_mode_configured()));
        body += ",\"forced_bench_enabled\":" + String(bool_json(is_forced_bench_mode_active()));
        body += ",\"battery_calibrated\":" + String(bool_json(battery_calibrated));
        body += ",\"battery_a\":" + String(battery_a, 6);
        body += ",\"battery_b\":" + String(battery_b, 6);
        body += ",\"ssid\":" + json_string(wifi.ssid);
        body += ",\"unique_id\":" + json_string(wifi.unique_id);
        body += "}";
        s_http.send(200, "application/json", body);
    }

    bool arg_bool(const char* name) { return s_http.arg(name) == "true" || s_http.arg(name) == "1" || s_http.arg(name) == "on"; }

    void update_configuration()
    {
        const String action = s_http.arg("action");
        PortalCommand command{};
        if (action == "sleepy")
        {
            command.type = PortalCommandType::SET_SLEEPY_OVERRIDE;
            command.enabled = arg_bool("override_enabled");
            command.values8[0] = static_cast<uint8_t>(s_http.arg("position").toInt());
            if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
            command = {};
            command.type = PortalCommandType::SET_SLEEPY_HEADLIGHTS;
            command.enabled = arg_bool("headlights");
        }
        else if (action == "remote")
        {
            command.type = PortalCommandType::SET_REMOTE_MAPPING;
            for (uint8_t i = 0; i < 4; ++i) command.values8[i] = static_cast<uint8_t>(s_http.arg(String("input") + (i + 1)).toInt());
            if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
            command = {};
            command.type = PortalCommandType::SET_REMOTE_HEADLIGHTS;
            command.enabled = arg_bool("headlights");
        }
        else if (action == "safety")
        {
            command.type = PortalCommandType::SET_STALL_PROTECTION;
            command.enabled = arg_bool("stall_enabled");
            command.values_float[0] = s_http.arg("current_a").toFloat();
            command.values32[0] = static_cast<uint32_t>(s_http.arg("duration_ms").toInt());
            command.values32[1] = static_cast<uint32_t>(s_http.arg("blanking_ms").toInt());
            if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
            command = {};
            command.type = PortalCommandType::SET_ILLUMINATION_REPORTING;
            command.enabled = arg_bool("illumination_reporting");
        }
        else if (action == "power")
        {
            command.type = PortalCommandType::SET_IDLE_TIMEOUT;
            command.values32[0] = static_cast<uint32_t>(s_http.arg("idle_timeout_s").toInt());
            if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
            command = {};
            command.type = PortalCommandType::SET_FORCED_BENCH;
            command.enabled = arg_bool("forced_bench");
        }
        else if (action == "calibration")
        {
            command.type = PortalCommandType::SET_BATTERY_CALIBRATION;
            command.values_float[0] = s_http.arg("battery_a").toFloat();
            command.values_float[1] = s_http.arg("battery_b").toFloat();
        }
        else if (action == "wifi")
        {
            command.type = PortalCommandType::SET_WIFI_ENABLED;
            command.enabled = arg_bool("wifi_enabled");
        }
        else { s_http.send(400, "application/json", "{\"error\":\"Unknown action\"}"); return; }

        if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
        s_http.send(202, "application/json", "{\"accepted\":true}");
    }

#if POPUP_CONTROLLER_FEATURE_WEB_OTA
    bool parse_size_argument(size_t& result)
    {
        const String value = s_http.arg("size");
        if (value.isEmpty()) return false;
        char* end = nullptr;
        const unsigned long parsed = strtoul(value.c_str(), &end, 10);
        if (!end || *end != '\0' || parsed == 0) return false;
        result = static_cast<size_t>(parsed);
        return true;
    }

    bool update_request_allowed()
    {
        if (!is_controller_bench_mode_enabled())
        {
            strncpy(s_upload_error, "firmware updates require bench mode", sizeof(s_upload_error) - 1);
            return false;
        }
        if (s_http.arg("board") != config::board::ID)
        {
            strncpy(s_upload_error, "bundle board does not match this controller", sizeof(s_upload_error) - 1);
            return false;
        }
        return true;
    }

    void handle_firmware_upload()
    {
        HTTPUpload& upload = s_http.upload();
        if (upload.status == UPLOAD_FILE_START)
        {
            s_upload_succeeded = false;
            s_upload_error[0] = '\0';
            if (!update_request_allowed()) return;
            size_t size = 0;
            if (!parse_size_argument(size))
            {
                strncpy(s_upload_error, "invalid firmware size", sizeof(s_upload_error) - 1);
                return;
            }
            if (!s_updater.begin(size, s_http.arg("sha256").c_str()))
            {
                strncpy(s_upload_error, s_updater.error(), sizeof(s_upload_error) - 1);
                return;
            }
            s_update_last_activity_ms = millis();
            LOG("Web firmware update started: board=%s size=%u.", config::board::ID, static_cast<unsigned>(size));
        }
        else if (upload.status == UPLOAD_FILE_WRITE)
        {
            if (s_upload_error[0] || !s_updater.active()) return;
            s_update_last_activity_ms = millis();
            if (!s_updater.write(upload.buf, upload.currentSize))
            {
                strncpy(s_upload_error, s_updater.error(), sizeof(s_upload_error) - 1);
                s_updater.abort();
                LOG("Web firmware update write failed: %s", s_upload_error);
            }
        }
        else if (upload.status == UPLOAD_FILE_END)
        {
            s_update_last_activity_ms = millis();
            if (!s_upload_error[0] && s_updater.active())
            {
                s_upload_succeeded = s_updater.finish();
                if (!s_upload_succeeded) strncpy(s_upload_error, s_updater.error(), sizeof(s_upload_error) - 1);
            }
            LOG("Web firmware update %s.", s_upload_succeeded ? "verified" : "failed");
        }
        else if (upload.status == UPLOAD_FILE_ABORTED)
        {
            s_updater.abort();
            strncpy(s_upload_error, "firmware upload aborted", sizeof(s_upload_error) - 1);
            LOG("Web firmware update aborted.");
        }
    }

    void finish_firmware_upload()
    {
        s_http.sendHeader("Cache-Control", "no-store");
        if (!s_upload_succeeded)
        {
            s_http.send(400, "text/plain", s_upload_error[0] ? s_upload_error : "firmware upload failed");
            return;
        }
        s_http.send(200, "application/json", "{\"ok\":true}");
    }

    void request_update_reboot()
    {
        if (!s_upload_succeeded || s_updater.active())
        {
            s_http.send(409, "text/plain", "no verified firmware update is ready");
            return;
        }
        s_http.send(200, "application/json", "{\"ok\":true}");
        s_reboot_requested_ms = millis();
        s_reboot_pending = true;
    }
#endif

    void register_routes()
    {
        s_http.on("/", HTTP_GET, send_home);
        s_http.on("/assets/app.css", HTTP_GET, [] { send_asset("text/css; charset=utf-8", portal_assets::APP_CSS); });
        s_http.on("/assets/config-v1.css", HTTP_GET, [] { send_asset("text/css; charset=utf-8", portal_assets::CONFIG_CSS); });
        s_http.on("/assets/app.js", HTTP_GET, [] {
            s_http.sendHeader("Cache-Control", "no-store");
            s_http.send_P(200, "application/javascript; charset=utf-8", portal_assets::APP_JS_V2);
        });
        s_http.on("/assets/app-v2.js", HTTP_GET, [] {
            s_http.sendHeader("Cache-Control", "no-store");
            s_http.send_P(200, "application/javascript; charset=utf-8", portal_assets::APP_JS_V2);
        });
        const char* pages[] = {"overview", "statistics", "manufacturing", "errors", "configuration", "configuration-pop-up", "configuration-inputs", "configuration-safety", "configuration-power", "configuration-calibration", "configuration-wifi", "diagnostics"};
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
        s_http.on("/api/configuration", HTTP_GET, send_configuration);
        s_http.on("/api/configuration", HTTP_POST, update_configuration);
#if POPUP_CONTROLLER_FEATURE_WEB_OTA
        s_http.on("/firmware", HTTP_GET, [] { s_http.send_P(200, "text/html; charset=utf-8", firmware_update_page::HTML); });
        s_http.on("/api/update/application", HTTP_POST, finish_firmware_upload, handle_firmware_upload);
        s_http.on("/api/update/reboot", HTTP_POST, request_update_reboot);
#else
        s_http.on("/firmware", HTTP_GET, [] { s_http.send(404, "text/plain", "Web firmware update is not supported on this board."); });
#endif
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
    (void)hostname;
    if (MDNS.begin("controller")) MDNS.addService("http", "tcp", 80);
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
#if POPUP_CONTROLLER_FEATURE_WEB_OTA
    const uint32_t now_ms = millis();
    if (firmware_update_session_active() && !s_reboot_pending &&
        now_ms - s_update_last_activity_ms >= UPDATE_SESSION_TIMEOUT_MS)
    {
        s_updater.abort();
        s_upload_succeeded = false;
        strncpy(s_upload_error, "firmware update session timed out", sizeof(s_upload_error) - 1);
        LOG("Web firmware update session timed out.");
    }
    if (s_reboot_pending && now_ms - s_reboot_requested_ms >= 500U)
    {
        LOG("Restarting into verified web firmware update.");
        Serial.flush();
        ESP.restart();
    }
#endif
}

void PortalServer::update_snapshot()
{
    const uint32_t now_ms = millis();
    if (s_last_snapshot_ms != 0 && now_ms - s_last_snapshot_ms < 3000U) return;

    PortalSnapshot next;
    next.bench_mode = is_controller_bench_mode_enabled();
    next.light_switch = get_light_switch_state();
    next.rh_state = RH_POP_UP.get_state();
    next.lh_state = LH_POP_UP.get_state();
    next.battery_voltage_v = read_battery_voltage();
    const String hotspot = temperature_text(TemperatureSensorRole::Hotspot);
    const String ambient = temperature_text(TemperatureSensorRole::Ambient);
    hotspot.toCharArray(next.hotspot_temperature, sizeof(next.hotspot_temperature));
    ambient.toCharArray(next.ambient_temperature, sizeof(next.ambient_temperature));

    portENTER_CRITICAL(&s_snapshot_lock);
    s_snapshot = next;
    portEXIT_CRITICAL(&s_snapshot_lock);
    s_last_snapshot_ms = now_ms;
}

bool PortalServer::running() const { return running_; }

#else
bool PortalServer::start(const char*) { return false; }
void PortalServer::stop() {}
void PortalServer::process() {}
void PortalServer::update_snapshot() {}
bool PortalServer::running() const { return false; }
#endif
