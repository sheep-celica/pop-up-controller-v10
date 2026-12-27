#include "services/wifi/portal_server.h"

#include "config.h"

#if POPUP_CONTROLLER_FEATURE_WIFI
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <cmath>
#include <cerrno>
#include <climits>
#include <cstdlib>
#include <cstring>

#include "services/diagnostics/diagnostics.h"
#include "services/inputs/shipment_test.h"
#include "services/adjustments/adjustments.h"
#include "services/inputs/light_switch_service.h"
#include "services/inputs/remote_input_pins.h"
#include "services/inputs/remote_input_actions.h"
#include "services/io/remote_module.h"
#include "services/io/io_expanders.h"
#include "services/io/motors.h"
#include "services/io/power.h"
#include "services/logging/error_code.h"
#include "services/logging/logging.h"
#include "services/maintenance/factory_baseline.h"
#include "services/maintenance/shipment_finalization.h"
#include "services/pop_up_control/pop_up_control.h"
#include "services/utilities/controller_status.h"
#include "services/utilities/temperature.h"
#include "services/utilities/utilities.h"
#include "services/wifi/portal_assets.h"
#include "services/wifi/portal_commands.h"
#include "services/wifi/firmware_updater.h"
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
        float battery_raw_voltage_v = 0.0f;
        char hotspot_temperature[24] = "Waiting for reading";
        char ambient_temperature[24] = "Waiting for reading";
        bool hotspot_supported = false;
        bool hotspot_connected = false;
        bool hotspot_read_ok = false;
        bool ambient_supported = false;
        bool ambient_connected = false;
        bool ambient_read_ok = false;
        bool external_expander_connected = false;
        bool local_expander_connected = false;
        bool fault_expander_connected = false;
        bool remote_module_io_connected = false;
        bool remote_module_radio_connected = false;
        bool rh_motor_fault = false;
        bool lh_motor_fault = false;
        bool rh_sense_fault = false;
        bool lh_sense_fault = false;
        bool illumination_fault = false;
        bool rh_motion_locked_out = false;
        bool lh_motion_locked_out = false;
    };

    PortalSnapshot s_snapshot;

    PortalSnapshot copy_snapshot()
    {
        PortalSnapshot snapshot;
        portENTER_CRITICAL(&s_snapshot_lock);
        snapshot = s_snapshot;
        portEXIT_CRITICAL(&s_snapshot_lock);
        return snapshot;
    }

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

    String html_attribute(const char* value)
    {
        String result;
        if (!value) return result;
        for (const char* cursor = value; *cursor; ++cursor)
        {
            switch (*cursor)
            {
                case '&': result += "&amp;"; break;
                case '<': result += "&lt;"; break;
                case '>': result += "&gt;"; break;
                case '"': result += "&quot;"; break;
                case '\'': result += "&#39;"; break;
                default:
                    if (static_cast<uint8_t>(*cursor) >= 0x20) result += *cursor;
                    break;
            }
        }
        return result;
    }

    String pretty_json(const String& input)
    {
        String output;
        output.reserve(input.length() * 2U);
        uint16_t indent = 0;
        bool in_string = false;
        bool escaped = false;

        auto append_indent = [&]() {
            for (uint16_t i = 0; i < indent; ++i) output += "  ";
        };
        auto next_non_whitespace = [&](size_t from) {
            while (from < input.length() && (input[from] == ' ' || input[from] == '\n' ||
                   input[from] == '\r' || input[from] == '\t')) ++from;
            return from < input.length() ? input[from] : '\0';
        };

        for (size_t i = 0; i < input.length(); ++i)
        {
            const char c = input[i];
            if (in_string)
            {
                output += c;
                if (escaped) escaped = false;
                else if (c == '\\') escaped = true;
                else if (c == '"') in_string = false;
                continue;
            }
            if (c == '"')
            {
                in_string = true;
                output += c;
            }
            else if (c == '{' || c == '[')
            {
                output += c;
                const char closing = c == '{' ? '}' : ']';
                if (next_non_whitespace(i + 1) != closing)
                {
                    output += '\n';
                    ++indent;
                    append_indent();
                }
            }
            else if (c == '}' || c == ']')
            {
                const char opening = c == '}' ? '{' : '[';
                size_t previous = output.length();
                while (previous > 0 && (output[previous - 1] == ' ' || output[previous - 1] == '\n')) --previous;
                if (previous == 0 || output[previous - 1] != opening)
                {
                    output += '\n';
                    if (indent > 0) --indent;
                    append_indent();
                }
                output += c;
            }
            else if (c == ',')
            {
                output += ",\n";
                append_indent();
            }
            else if (c == ':') output += ": ";
            else if (c != ' ' && c != '\n' && c != '\r' && c != '\t') output += c;
        }
        output += '\n';
        return output;
    }

    bool is_browser_iso_timestamp(const String& value)
    {
        if (value.length() != 24 || value[4] != '-' || value[7] != '-' || value[10] != 'T' ||
            value[13] != ':' || value[16] != ':' || value[19] != '.' || value[23] != 'Z') return false;
        for (size_t i = 0; i < value.length(); ++i)
        {
            if (i == 4 || i == 7 || i == 10 || i == 13 || i == 16 || i == 19 || i == 23) continue;
            if (value[i] < '0' || value[i] > '9') return false;
        }
        return true;
    }

    String filename_component(const char* value)
    {
        String result(value ? value : "");
        for (size_t i = 0; i < result.length(); ++i)
        {
            const char c = result[i];
            const bool safe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                (c >= '0' && c <= '9') || c == '-' || c == '_';
            if (!safe) result.setCharAt(i, '-');
        }
        return result.length() ? result : String("unknown");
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


    String temperature_text(const TemperatureReadResult& reading)
    {
        if (!reading.supported) return "Not supported";
        if (!reading.connected) return "Not connected";
        if (!reading.read_ok) return "Read failed";
        return String(reading.celsius, 1) + " \xC2\xB0" "C";
    }

    void set_asset_cache_policy()
    {
        // Old pages may request an asset from a different firmware build.
        const bool current = s_http.arg("v") == BUILD_TIMESTAMP;
        s_http.sendHeader("Cache-Control", current
            ? "public, max-age=31536000, immutable"
            : "no-cache");
    }

    void send_asset(const char* content_type, const char* content)
    {
        set_asset_cache_policy();
        s_http.send_P(200, content_type, content);
    }

    void set_html_cache_policy()
    {
        s_http.sendHeader("Cache-Control", "no-store");
    }

    void send_page(const char* page)
    {
        String html(portal_assets::PAGE_HTML);
        html.replace("__PAGE__", page);
        html.replace("__FW__", get_current_build_version());
        set_html_cache_policy();
        s_http.send(200, "text/html; charset=utf-8", html);
    }

    bool has_manufacturing_access()
    {
        if (!s_http.hasHeader("Cookie")) return false;
        const String cookie = s_http.header("Cookie");
        const String expected = String(config::wifi::MANUFACTURING_ACCESS_COOKIE) + "=" +
            config::wifi::MANUFACTURING_ACCESS_KEY;
        int start = 0;
        while (start < cookie.length())
        {
            while (start < cookie.length() && (cookie[start] == ' ' || cookie[start] == ';')) ++start;
            int end = cookie.indexOf(';', start);
            if (end < 0) end = cookie.length();
            if (cookie.substring(start, end) == expected) return true;
            start = end + 1;
        }
        return false;
    }

    void unlock_manufacturing_access()
    {
        if (s_http.arg("key") != config::wifi::MANUFACTURING_ACCESS_KEY)
        {
            s_http.send(403, "text/plain", "Invalid manufacturing access key.");
            return;
        }
        const String cookie = String(config::wifi::MANUFACTURING_ACCESS_COOKIE) + "=" +
            config::wifi::MANUFACTURING_ACCESS_KEY + "; Max-Age=" +
            String(config::wifi::MANUFACTURING_ACCESS_MAX_AGE_S) + "; Path=/; SameSite=Strict";
        s_http.sendHeader("Set-Cookie", cookie);
        s_http.sendHeader("Location", "/configuration-calibration", true);
        s_http.send(302);
    }

    void lock_manufacturing_access()
    {
        s_http.sendHeader("Set-Cookie", String(config::wifi::MANUFACTURING_ACCESS_COOKIE) +
            "=; Max-Age=0; Path=/; SameSite=Strict");
        s_http.sendHeader("Location", "/configuration-calibration", true);
        s_http.send(302);
    }

    void shipment_test_status()
    {
        if (!has_manufacturing_access()) {
            s_http.send(403, "application/json", "{}");
            return;
        }
        if (is_shipment_finalization_mode()) {
            s_http.send(409, "application/json", "{}");
            return;
        }
        const auto s = poll_shipment_test(s_http.hasArg("restart"));
        char body[192];
        snprintf(body, sizeof(body),
            "{\"detected\":%u,\"wake\":%u,\"active\":%u,\"positions\":%u,"
            "\"position\":%u,\"ready\":%s,\"rail\":%s}",
            unsigned(s.detected), unsigned(s.wake), unsigned(s.active), unsigned(s.positions),
            unsigned(s.position), bool_json(s.ready), bool_json(s.rail));
        s_http.send(200, "application/json", body);
    }

    void send_manufacturing_wifi_override()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "application/json", "{\"error\":\"Manufacturing access required\"}");
            return;
        }
        const String body = String("{\"enabled\":") +
            bool_json(is_manufacturing_wifi_override_enabled()) + "}";
        s_http.sendHeader("Cache-Control", "no-store");
        s_http.send(200, "application/json", body);
    }

    void update_manufacturing_wifi_override()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "application/json", "{\"error\":\"Manufacturing access required\"}");
            return;
        }
        if (!s_http.hasArg("enabled"))
        {
            s_http.send(400, "application/json", "{\"error\":\"Missing enabled value\"}");
            return;
        }
        const String value = s_http.arg("enabled");
        if (value != "true" && value != "false")
        {
            s_http.send(400, "application/json", "{\"error\":\"Invalid enabled value\"}");
            return;
        }
        set_manufacturing_wifi_override_enabled(value == "true");
        send_manufacturing_wifi_override();
    }

    void send_battery_voltage_calibration_page()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "text/plain", "Manufacturing access required.");
            return;
        }
        send_page("calibration-battery-voltage");
    }

    void send_motor_current_calibration_page()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "text/plain", "Manufacturing access required.");
            return;
        }
        send_page("calibration-motor-current");
    }

    void send_controller_identity_page()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "text/plain", "Manufacturing access required.");
            return;
        }
        send_page("calibration-controller-identity");
    }

    void send_controller_identity()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "application/json", "{\"error\":\"Manufacturing access required\"}");
            return;
        }
        const ManufacturingData m = get_manufacturing_data();
        const WifiServiceStatus wifi = get_wifi_service_status();
        String body = "{\"locked\":" + String(bool_json(m.locked));
        body += ",\"manufacture_date\":" + json_string(m.manufacture_date);
        body += ",\"serial_number\":" + json_string(m.serial_number);
        body += ",\"board_serial\":" + json_string(m.board_serial);
        body += ",\"board_revision\":" + json_string(m.board_revision);
        body += ",\"car_model\":" + json_string(m.car_model);
        body += ",\"initial_firmware\":" + json_string(m.locked ? m.initial_fw_version : get_current_build_version());
        body += ",\"compiled_board\":" + json_string(config::board::DISPLAY_NAME);
        body += ",\"unique_id\":" + json_string(wifi.unique_id) + "}";
        s_http.send(200, "application/json", body);
    }

    bool is_digits_only(const String& value)
    {
        if (value.isEmpty()) return false;
        for (size_t i = 0; i < value.length(); ++i)
            if (value[i] < '0' || value[i] > '9') return false;
        return true;
    }

    bool is_board_serial_form_value(const String& value)
    {
        if (value.isEmpty()) return false;
        for (size_t i = 0; i < value.length(); ++i)
        {
            const char c = value[i];
            if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') ||
                  (c >= 'a' && c <= 'z') || c == '_')) return false;
        }
        return true;
    }

    void save_controller_identity_from_portal()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "application/json", "{\"error\":\"Manufacturing access required\"}");
            return;
        }
        const ManufacturingData existing = get_manufacturing_data();
        if (existing.locked)
        {
            s_http.send(409, "application/json", "{\"error\":\"Controller identity is already locked\"}");
            return;
        }
        const char* required[] = {"manufacture_date", "serial_number", "board_serial", "board_revision", "car_model"};
        for (const char* name : required)
        {
            if (!s_http.hasArg(name) || s_http.arg(name).isEmpty())
            {
                s_http.send(400, "application/json", "{\"error\":\"Missing identity field\"}");
                return;
            }
        }
        const String date = s_http.arg("manufacture_date");
        const String product_serial = s_http.arg("serial_number");
        const String board_serial = s_http.arg("board_serial");
        const String board_revision = s_http.arg("board_revision");
        const String car_model = s_http.arg("car_model");
        if (date.length() != 10 || date[4] != '-' || date[7] != '-' ||
            !is_digits_only(date.substring(0, 4) + date.substring(5, 7) + date.substring(8, 10)) ||
            product_serial.length() > 12 || !is_digits_only(product_serial) ||
            board_serial.length() > 39 || !is_board_serial_form_value(board_serial) ||
            (board_revision != "Revision E" && board_revision != "Revision E HotFix 1" &&
             board_revision != "Revision E HotFix 2" && board_revision != "Revision F") ||
            car_model != "T18 Toyota Celica")
        {
            s_http.send(400, "application/json", "{\"error\":\"Invalid identity field\"}");
            return;
        }
        PortalCommand command{};
        command.type = PortalCommandType::SAVE_MANUFACTURING_IDENTITY;
        snprintf(command.manufacture_date, sizeof(command.manufacture_date), "%s", date.c_str());
        snprintf(command.product_serial, sizeof(command.product_serial), "%s", product_serial.c_str());
        snprintf(command.board_serial, sizeof(command.board_serial), "%s", board_serial.c_str());
        snprintf(command.board_revision, sizeof(command.board_revision), "%s", board_revision.c_str());
        snprintf(command.intended_car, sizeof(command.intended_car), "%s", car_model.c_str());
        if (!enqueue_portal_command(command))
        {
            s_http.send(503, "application/json", "{\"error\":\"Controller command queue is busy\"}");
            return;
        }
        s_http.send(202, "application/json", "{\"accepted\":true}");
    }

    const char* motor_calibration_status_name(PortalMotorCalibrationStatus status)
    {
        switch (status)
        {
            case PortalMotorCalibrationStatus::QUEUED: return "queued";
            case PortalMotorCalibrationStatus::RUNNING: return "running";
            case PortalMotorCalibrationStatus::COMPLETE: return "complete";
            case PortalMotorCalibrationStatus::FAILED: return "failed";
            default: return "idle";
        }
    }

    void send_motor_current_calibration()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "application/json", "{\"error\":\"Manufacturing access required\"}");
            return;
        }
        const PortalMotorCalibrationState state = get_portal_motor_calibration_state();
        String body = "{\"supported\":";
        body += bool_json(config::features::HAS_DRV8243_MOTOR_DRIVER);
        body += ",\"status\":" + json_string(motor_calibration_status_name(state.status));
        body += ",\"motor\":" + json_string(state.scope == MotorCalibrationScope::LH ? "lh" : "rh");
        body += ",\"revision\":" + String(state.revision);
        body += ",\"duration_ms\":" + String(state.result.duration_ms);
        body += ",\"sample_count\":" + String(state.result.sample_count);
        body += ",\"zero_current_a\":" + String(state.result.zero_current_a, 6);
        body += ",\"active_current_a\":" + String(state.result.active_current_a, 6);
        body += ",\"uncorrected_current_a\":" + String(state.result.uncorrected_current_a, 6);
        body += ",\"reason\":" + json_string(state.result.reason ? state.result.reason : "");
#if POPUP_CONTROLLER_BOARD_USES_DRV8243_MOTOR_DRIVER
        body += ",\"rh_scale\":" + String(RH_DRV8243_MOTOR.current_calibration_scale(), 6);
        body += ",\"lh_scale\":" + String(LH_DRV8243_MOTOR.current_calibration_scale(), 6);
#else
        body += ",\"rh_scale\":1.0,\"lh_scale\":1.0";
#endif
        body += "}";
        s_http.sendHeader("Cache-Control", "no-store");
        s_http.send(200, "application/json", body);
    }

    void start_motor_current_calibration()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "application/json", "{\"error\":\"Manufacturing access required\"}");
            return;
        }
#if !POPUP_CONTROLLER_BOARD_USES_DRV8243_MOTOR_DRIVER
        s_http.send(409, "application/json", "{\"error\":\"Motor current calibration is unsupported\"}");
        return;
#else
        const String motor = s_http.arg("motor");
        const MotorCalibrationScope scope = motor == "lh" ? MotorCalibrationScope::LH : MotorCalibrationScope::RH;
        if (motor != "rh" && motor != "lh")
        {
            s_http.send(400, "application/json", "{\"error\":\"Motor must be rh or lh\"}");
            return;
        }
        const long parsed_duration = s_http.arg("duration_ms").toInt();
        if (parsed_duration < 1 || static_cast<uint32_t>(parsed_duration) > config::motors::drv8243::CURRENT_TEST_MAX_DURATION_MS)
        {
            s_http.send(400, "application/json", "{\"error\":\"Invalid calibration duration\"}");
            return;
        }
        if (!are_pop_ups_idle_or_timed_out())
        {
            s_http.send(409, "application/json", "{\"error\":\"Pop-ups must be idle or timed out\"}");
            return;
        }
        if (!mark_portal_motor_calibration_queued(scope, static_cast<uint32_t>(parsed_duration)))
        {
            s_http.send(409, "application/json", "{\"error\":\"A calibration test is already running\"}");
            return;
        }
        PortalCommand command{};
        command.type = PortalCommandType::RUN_MOTOR_CURRENT_CALIBRATION;
        command.values8[0] = static_cast<uint8_t>(scope);
        command.values32[0] = static_cast<uint32_t>(parsed_duration);
        if (!enqueue_portal_command(command))
        {
            cancel_portal_motor_calibration_queue();
            s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}");
            return;
        }
        s_http.send(202, "application/json", "{\"accepted\":true}");
#endif
    }

    void save_motor_current_calibration_from_portal()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "application/json", "{\"error\":\"Manufacturing access required\"}");
            return;
        }
        if (!s_http.hasArg("rh_scale") || !s_http.hasArg("lh_scale"))
        {
            s_http.send(400, "application/json", "{\"error\":\"Missing calibration values\"}");
            return;
        }
        const float rh_scale = s_http.arg("rh_scale").toFloat();
        const float lh_scale = s_http.arg("lh_scale").toFloat();
        if (!std::isfinite(rh_scale) || rh_scale <= 0.0f ||
            !std::isfinite(lh_scale) || lh_scale <= 0.0f)
        {
            s_http.send(400, "application/json", "{\"error\":\"Calibration scales must be positive and finite\"}");
            return;
        }
        const PortalMotorCalibrationState state = get_portal_motor_calibration_state();
        if (state.status == PortalMotorCalibrationStatus::QUEUED || state.status == PortalMotorCalibrationStatus::RUNNING)
        {
            s_http.send(409, "application/json", "{\"error\":\"Calibration test is running\"}");
            return;
        }
        PortalCommand command{};
        command.type = PortalCommandType::SAVE_MOTOR_CURRENT_CALIBRATION;
        command.values_float[0] = rh_scale;
        command.values_float[1] = lh_scale;
        if (!enqueue_portal_command(command))
        {
            s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}");
            return;
        }
        s_http.send(202, "application/json", "{\"accepted\":true}");
    }

    void send_battery_voltage_calibration()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "application/json", "{\"error\":\"Manufacturing access required\"}");
            return;
        }
        float a = 1.0f;
        float b = 0.0f;
        (void)get_battery_voltage_calibration(a, b);
        const PortalSnapshot snapshot = copy_snapshot();
        String body = "{\"raw_voltage_v\":" + String(snapshot.battery_raw_voltage_v, 6);
        body += ",\"voltage_v\":" + String(snapshot.battery_voltage_v, 6);
        body += ",\"battery_a\":" + String(a, 6);
        body += ",\"battery_b\":" + String(b, 6) + "}";
        s_http.sendHeader("Cache-Control", "no-store");
        s_http.send(200, "application/json", body);
    }

    void send_home()
    {
        String html(portal_assets::INDEX_HTML);
        html.replace("__FW__", get_current_build_version());
        set_html_cache_policy();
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
        body.reserve(2400);
        body = "{";
        body += "\"firmware\":" + json_string(get_current_build_version());
        body += ",\"build_timestamp\":" + json_string(get_current_build_timestamp());
        body += ",\"board_name\":" + json_string(config::board::DISPLAY_NAME);
        body += ",\"board_id\":" + json_string(config::board::ID);
        body += ",\"chip\":" + json_string(CONFIG_IDF_TARGET);
        body += ",\"free_heap_bytes\":" + String(ESP.getFreeHeap());
        body += ",\"min_free_heap_bytes\":" + String(ESP.getMinFreeHeap());
        body += ",\"wifi_stack_min_free_bytes\":" + String(uxTaskGetStackHighWaterMark(nullptr));
        body += ",\"bench_mode\":" + String(bool_json(snapshot.bench_mode));
        body += ",\"light_switch\":" + json_string(light_switch_name(snapshot.light_switch));
        body += ",\"rh_state\":" + json_string(pop_up_state_name(snapshot.rh_state));
        body += ",\"lh_state\":" + json_string(pop_up_state_name(snapshot.lh_state));
        body += ",\"battery_voltage_v\":" + String(snapshot.battery_voltage_v, 2);
        body += ",\"hotspot_temperature\":" + json_string(snapshot.hotspot_temperature);
        body += ",\"ambient_temperature\":" + json_string(snapshot.ambient_temperature);
        body += ",\"unique_id\":" + json_string(wifi.unique_id);
        body += ",\"wifi_enabled\":true";
        body += ",\"wifi_enabled\":true";
        body += ",\"ssid\":" + json_string(wifi.ssid);
        body += ",\"hostname\":\"controller\"";
        body += ",\"ip\":\"192.168.4.1\"";
        body += ",\"clients\":" + String(wifi.connected_clients);
        body += ",\"wifi_uptime_s\":" + String((millis() - s_started_ms) / 1000U);
        body += ",\"error_count\":" + String(error_log_manager.get_error_count());
        body += ",\"idle_remaining_s\":" + String(get_idle_time_remaining_seconds());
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
        body += ",\"toggle_button_presses\":" + String(c.toggle_button_presses);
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
        body += ",\"current_boot_count\":" + String(statistics_manager.get_boot_count());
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

    void send_data_export()
    {
        const ManufacturingData manufacturing = get_manufacturing_data();
        const WifiServiceStatus wifi = get_wifi_service_status();
        const StatisticsCounters& counters = statistics_manager.counters();
        const RemoteInputPinMapping input_mapping = get_remote_input_pin_mapping();
        const RemoteInputActionMapping action_mapping = get_remote_input_action_mapping();
        const PowerConfiguration power = get_power_configuration();
        MotorStallProtectionConfig stall{};
        const bool stall_supported = get_motor_stall_protection_config(stall);
        float battery_a = 1.0f;
        float battery_b = 0.0f;
        const bool battery_calibrated = get_battery_voltage_calibration(battery_a, battery_b);
        FactoryBaseline factory_baseline;
        const bool factory_baseline_valid = load_factory_baseline(factory_baseline);
        const PortalSnapshot snapshot = copy_snapshot();
        const String requested_generated_at = s_http.hasArg("generated_at") ? s_http.arg("generated_at") : String();
        const String generated_at = is_browser_iso_timestamp(requested_generated_at) ? requested_generated_at : String();
        const bool shipment_export = is_shipment_finalization_mode();

        String body;
        body.reserve(12000);
        body = "{\n  \"export\":{\"schema\":\"popup-controller-export\",\"schema_version\":2";
        body += ",\"generated_at\":" + (generated_at.length() ? json_string(generated_at.c_str()) : String("null"));
        body += ",\"generated_at_source\":" + json_string(generated_at.length() ? "browser" : "unavailable");
        body += ",\"controller_uptime_ms\":" + String(millis());
        body += ",\"restoration_supported\":false}";

        body += ",\n  \"identity\":{\"firmware_version\":" + json_string(get_current_build_version());
        body += ",\"build_timestamp\":" + json_string(get_current_build_timestamp());
        body += ",\"board_name\":" + json_string(config::board::DISPLAY_NAME);
        body += ",\"board_id\":" + json_string(config::board::ID);
        body += ",\"hardware_revision\":" + json_string(config::board::HARDWARE_REVISION);
        body += ",\"wifi_unique_id\":" + json_string(wifi.unique_id);
        body += ",\"ssid\":" + json_string(wifi.ssid) + "}";

        body += ",\n  \"capabilities\":{";
        body += "\"wifi\":" + String(bool_json(config::features::HAS_WIFI));
        body += ",\"web_ota\":" + String(bool_json(config::features::HAS_WEB_OTA));
        body += ",\"power_latch\":" + String(bool_json(config::features::HAS_POWER_LATCH));
        body += ",\"deep_sleep_wake\":" + String(bool_json(config::features::HAS_DEEP_SLEEP_WAKE));
        body += ",\"external_remote_expander\":" + String(bool_json(config::features::HAS_EXTERNAL_REMOTE_EXPANDER));
        body += ",\"external_remote_module\":" + String(bool_json(is_remote_module_supported()));
        body += ",\"fault_expander\":" + String(bool_json(config::features::HAS_FAULT_EXPANDER));
        body += ",\"local_io_expander\":" + String(bool_json(config::features::HAS_LOCAL_IO_EXPANDER));
        body += ",\"modern_motor_driver\":" + String(bool_json(config::features::HAS_DRV8243_MOTOR_DRIVER));
        body += ",\"ambient_temperature_sensor\":" + String(bool_json(config::hardware::temperature::HAS_AMBIENT_SENSOR));
        body += ",\"hotspot_temperature_sensor\":" + String(bool_json(config::hardware::temperature::HAS_HOTSPOT_SENSOR)) + "}";

        body += ",\n  \"manufacturing\":{\"loaded\":" + String(bool_json(manufacturing.loaded));
        body += ",\"locked\":" + String(bool_json(manufacturing.locked));
        body += ",\"manufacture_date\":" + json_string(manufacturing.manufacture_date);
        body += ",\"serial_number\":" + json_string(manufacturing.serial_number);
        body += ",\"board_serial\":" + json_string(manufacturing.board_serial);
        body += ",\"board_revision\":" + json_string(manufacturing.board_revision);
        body += ",\"car_model\":" + json_string(manufacturing.car_model);
        body += ",\"initial_firmware\":" + json_string(manufacturing.initial_fw_version) + "}";

        body += ",\n  \"factory_baseline\":{\"valid\":" + String(bool_json(factory_baseline_valid));
        if (factory_baseline_valid) {
            body += ",\"format_version\":" + String(factory_baseline.format_version);
            body += ",\"captured_by_firmware\":" + json_string(factory_baseline.captured_by_firmware);
            body += ",\"wifi\":{\"unique_id\":" + json_string(factory_baseline.wifi_unique_id);
            body += ",\"ssid\":" + json_string(factory_baseline.wifi_ssid);
            body += ",\"password_exported\":" + String(bool_json(shipment_export));
            if (shipment_export) {
                body += ",\"password\":" + json_string(factory_baseline.wifi_password);
            }
            body += "}";
            body += ",\"remote\":{\"paired\":" + String(bool_json(factory_baseline.paired_remote_present));
            body += ",\"paired_remote_id\":" + String(factory_baseline.paired_remote_id);
            body += ",\"module_installed\":" + String(bool_json(factory_baseline.remote_module_installed)) + "}";
            body += ",\"battery_voltage\":{\"calibrated\":" + String(bool_json(factory_baseline.battery_calibrated));
            body += ",\"scale_a\":" + String(factory_baseline.battery_a, 6);
            body += ",\"offset_b\":" + String(factory_baseline.battery_b, 6) + "}";
            body += ",\"motor_current\":{\"calibrated\":" + String(bool_json(factory_baseline.motor_calibrated));
            body += ",\"rh\":{\"scale\":" + String(factory_baseline.rh_current_scale, 6);
            body += ",\"offset_a\":" + String(factory_baseline.rh_current_offset_a, 6) + "}";
            body += ",\"lh\":{\"scale\":" + String(factory_baseline.lh_current_scale, 6);
            body += ",\"offset_a\":" + String(factory_baseline.lh_current_offset_a, 6) + "}}";
            body += ",\"manufacturing\":{\"locked\":" + String(bool_json(factory_baseline.manufacturing_locked));
            body += ",\"manufacture_date\":" + json_string(factory_baseline.manufacture_date);
            body += ",\"serial_number\":" + json_string(factory_baseline.serial_number);
            body += ",\"board_serial\":" + json_string(factory_baseline.board_serial);
            body += ",\"board_revision\":" + json_string(factory_baseline.board_revision);
            body += ",\"car_model\":" + json_string(factory_baseline.car_model);
            body += ",\"initial_firmware\":" + json_string(factory_baseline.initial_firmware) + "}";
        }
        body += "}";

        body += ",\n  \"configuration\":{";
        body += "\"sleepy_eye_with_headlights\":" + String(bool_json(is_sleepy_eye_mode_with_headlights_allowed()));
        const auto wink_queue = get_wink_queue_settings();
        body += ",\"wink_queue_enabled\":" + String(bool_json(wink_queue.enabled));
        body += ",\"max_queued_winks\":" + String(wink_queue.maximum);
        body += ",\"sleepy_eye_override_enabled\":" + String(bool_json(is_sleepy_eye_position_override_enabled()));
        body += ",\"sleepy_eye_override_position\":" + String(get_sleepy_eye_position_override());
        body += ",\"pop_up_min_state_persist_ms\":" + String(get_pop_up_min_state_persist_ms());
        body += ",\"pop_up_sensing_delay_us\":" + String(get_pop_up_sensing_delay_us());
        body += ",\"pop_up_timeout_ms\":" + String(get_pop_up_timeout_ms());
        body += ",\"light_switch_head_delay_ms\":" + String(get_light_switch_head_delay_ms());
        body += ",\"light_switch_off_delay_ms\":" + String(get_light_switch_off_delay_ms());
        body += ",\"remote_inputs_with_headlights\":" + String(bool_json(are_remote_inputs_with_headlights_allowed()));
        body += ",\"remote_input_pins\":[" + String(input_mapping.remote_input_1) + "," + String(input_mapping.remote_input_2) + "," + String(input_mapping.remote_input_3) + "," + String(input_mapping.remote_input_4) + "]";
        body += ",\"remote_input_actions\":[" + String(static_cast<uint8_t>(action_mapping.actions[0])) + "," + String(static_cast<uint8_t>(action_mapping.actions[1])) + "," + String(static_cast<uint8_t>(action_mapping.actions[2])) + "," + String(static_cast<uint8_t>(action_mapping.actions[3])) + "]";
        body += ",\"illumination_fault_reporting\":" + String(bool_json(is_illumination_fault_reporting_enabled()));
        body += ",\"motor_stall\":{\"supported\":" + String(bool_json(stall_supported));
        body += ",\"enabled\":" + String(bool_json(stall.enabled));
        body += ",\"current_a\":" + String(stall.current_a, 3);
        body += ",\"duration_ms\":" + String(stall.duration_ms);
        body += ",\"startup_blanking_ms\":" + String(stall.startup_blanking_ms) + "}";
        body += ",\"power\":{\"idle_power_off_supported\":" + String(bool_json(is_idle_power_off_supported()));
        body += ",\"idle_timeout_s\":" + String(power.idle_timeout_s);
        body += ",\"two_stage_remote_sleep_supported\":" + String(bool_json(is_two_stage_remote_sleep_supported()));
        body += ",\"two_stage_remote_sleep_enabled\":" + String(bool_json(power.two_stage_remote_sleep_enabled));
        body += ",\"initial_stage_duration_s\":" + String(power.initial_stage_duration_s);
        body += ",\"wake_evaluation_s\":" + String(power.wake_evaluation_s);
        body += ",\"receiver_mode\":" + json_string(power.remote_radio.receiver_mode == RemoteSleepReceiverMode::WakeOnRadio ? "wor" : "continuous");
        body += ",\"polling_interval_ms\":" + String(power.remote_radio.polling_interval_ms);
        body += ",\"rx_time\":" + String(power.remote_radio.rx_time);
        body += ",\"calibrate_every_fourth_wake\":" + String(bool_json(power.remote_radio.calibrate_every_fourth_wake));
        body += ",\"initial_carrier_threshold_dbm\":" + String(static_cast<int>(power.remote_radio.initial_carrier_threshold_dbm));
        body += ",\"long_term_carrier_threshold_dbm\":" + String(static_cast<int>(power.remote_radio.long_term_carrier_threshold_dbm)) + "}";
        body += ",\"wifi\":{\"enabled\":true,\"ssid\":" + json_string(wifi.ssid);
        body += ",\"password_exported\":" + String(bool_json(shipment_export));
        if (shipment_export) {
            // Successful shipment finalization has already written and verified
            // this immutable baseline, so it is the authoritative label secret.
            body += ",\"password\":" + json_string(factory_baseline_valid ? factory_baseline.wifi_password : "");
        }
        body += "}}";

        body += ",\n  \"calibration\":{\"battery_voltage\":{\"calibrated\":" + String(bool_json(battery_calibrated));
        body += ",\"scale_a\":" + String(battery_a, 6) + ",\"offset_b\":" + String(battery_b, 6) + "}";
#if POPUP_CONTROLLER_BOARD_USES_DRV8243_MOTOR_DRIVER
        body += ",\"motor_current\":{\"rh\":{\"scale\":" + String(RH_DRV8243_MOTOR.current_calibration_scale(), 6) + ",\"offset_a\":" + String(RH_DRV8243_MOTOR.current_calibration_offset_a(), 6) + "}";
        body += ",\"lh\":{\"scale\":" + String(LH_DRV8243_MOTOR.current_calibration_scale(), 6) + ",\"offset_a\":" + String(LH_DRV8243_MOTOR.current_calibration_offset_a(), 6) + "}}";
#else
        body += ",\"motor_current\":{\"supported\":false}";
#endif
        auto append_timing_export = [&](const char* name, const PopUpTimingCalibration& timing) {
            body += ",\"" + String(name) + "\":[";
            bool first = true;
            for (uint16_t dv = config::pop_up::timing_calibration::MIN_BATTERY_VOLTAGE_DV;
                 dv <= config::pop_up::timing_calibration::MAX_BATTERY_VOLTAGE_DV; ++dv) {
                const float voltage = static_cast<float>(dv) / 10.0f;
                const uint16_t samples = timing.get_sample_count(voltage);
                if (samples == 0) continue;
                if (!first) body += ',';
                first = false;
                body += "{\"voltage_v\":" + String(voltage, 1) + ",\"sample_count\":" + String(samples);
                body += ",\"down_time_ms\":" + String(timing.get_exact_down_time(voltage)) + "}";
            }
            body += ']';
        };
        append_timing_export("rh_timing", RH_POP_UP.timing_calibration);
        append_timing_export("lh_timing", LH_POP_UP.timing_calibration);
        body += "}";

        body += ",\n  \"statistics\":{\"boot_count\":" + String(counters.boot_count);
        body += ",\"total_runtime_s\":" + String(counters.total_run_time_s);
        body += ",\"rh_pop_up_cycles\":" + String(counters.rh_pop_up_cycles);
        body += ",\"lh_pop_up_cycles\":" + String(counters.lh_pop_up_cycles);
        body += ",\"rh_pop_up_move_time_ms\":" + String(counters.rh_pop_up_move_time_ms);
        body += ",\"lh_pop_up_move_time_ms\":" + String(counters.lh_pop_up_move_time_ms);
        body += ",\"rh_pop_up_error_count\":" + String(counters.rh_pop_up_error_count);
        body += ",\"lh_pop_up_error_count\":" + String(counters.lh_pop_up_error_count);
        body += ",\"rh_button_presses\":" + String(counters.rh_button_presses);
        body += ",\"lh_button_presses\":" + String(counters.lh_button_presses);
        body += ",\"bh_button_presses\":" + String(counters.bh_button_presses);
        body += ",\"toggle_button_presses\":" + String(counters.toggle_button_presses);
        body += ",\"remote_input_presses\":[" + String(counters.remote_input_1_presses) + "," + String(counters.remote_input_2_presses) + "," + String(counters.remote_input_3_presses) + "," + String(counters.remote_input_4_presses) + "]}";

        const uint8_t error_count = error_log_manager.get_error_count();
        body += ",\n  \"errors\":{\"count\":" + String(error_count);
        body += ",\"new_since_boot\":" + String(bool_json(has_error_reported_since_boot())) + ",\"entries\":[";
        bool first_error = true;
        for (uint8_t i = 0; i < error_count; ++i) {
            ErrorLog entry{};
            if (!error_log_manager.get_error_newest_first(i, entry)) continue;
            if (!first_error) body += ',';
            first_error = false;
            body += "{\"name\":" + json_string(error_code_to_string(entry.error_code));
            body += ",\"code\":" + String(static_cast<uint8_t>(entry.error_code));
            body += ",\"timestamp_ms\":" + String(entry.timestamp_ms);
            body += ",\"boot_count\":" + String(entry.boot_count);
            body += ",\"battery_mv\":" + String(entry.battery_voltage_mv);
            body += ",\"temperature_decic\":" + String(entry.temperature_decic) + "}";
        }
        body += "]}";

        body += ",\n  \"current_state\":{\"snapshot_age_ms\":" + String(millis() - s_last_snapshot_ms);
        body += ",\"bench_mode\":" + String(bool_json(snapshot.bench_mode));
        body += ",\"shipment_finalization_mode\":" + String(bool_json(is_shipment_finalization_mode()));
        body += ",\"light_switch\":" + json_string(light_switch_name(snapshot.light_switch));
        body += ",\"rh_pop_up_state\":" + json_string(pop_up_state_name(snapshot.rh_state));
        body += ",\"lh_pop_up_state\":" + json_string(pop_up_state_name(snapshot.lh_state));
        body += ",\"battery_raw_voltage_v\":" + String(snapshot.battery_raw_voltage_v, 6);
        body += ",\"battery_voltage_v\":" + String(snapshot.battery_voltage_v, 3);
        body += ",\"hotspot_temperature\":" + json_string(snapshot.hotspot_temperature);
        body += ",\"ambient_temperature\":" + json_string(snapshot.ambient_temperature);
        body += ",\"local_expander_connected\":" + String(bool_json(snapshot.local_expander_connected));
        body += ",\"fault_expander_connected\":" + String(bool_json(snapshot.fault_expander_connected));
        body += ",\"rh_motor_fault\":" + String(bool_json(snapshot.rh_motor_fault));
        body += ",\"lh_motor_fault\":" + String(bool_json(snapshot.lh_motor_fault));
        body += ",\"rh_sense_fault\":" + String(bool_json(snapshot.rh_sense_fault));
        body += ",\"lh_sense_fault\":" + String(bool_json(snapshot.lh_sense_fault));
        body += ",\"illumination_fault\":" + String(bool_json(snapshot.illumination_fault));
        body += ",\"rh_motion_locked_out\":" + String(bool_json(snapshot.rh_motion_locked_out));
        body += ",\"lh_motion_locked_out\":" + String(bool_json(snapshot.lh_motion_locked_out)) + "}";

        body += ",\n  \"diagnostics\":{\"active\":" + String(bool_json(diagnostics_status().active));
        body += ",\"mode\":" + json_string(diagnostics_status().active ? "Recording" : "Off");
        body += ",\"deep_sleep_wake_count\":" + String(get_deep_sleep_wake_count());
        body += ",\"idle_time_remaining_s\":" + String(get_idle_time_remaining_seconds());
        body += ",\"wifi_running\":" + String(bool_json(wifi.running));
        body += ",\"wifi_requested_on\":" + String(bool_json(wifi.requested_on));
        body += ",\"wifi_connected_clients\":" + String(wifi.connected_clients) + "}";

        body += ",\n  \"remote_module\":{\"supported\":" + String(bool_json(is_remote_module_supported()));
        body += ",\"installed\":" + String(bool_json(is_remote_module_installed()));
        body += ",\"io_connected\":" + String(bool_json(snapshot.remote_module_io_connected));
        body += ",\"radio_connected\":" + String(bool_json(snapshot.remote_module_radio_connected));
        body += ",\"radio_part_number\":" + String(get_remote_module_radio_part_number());
        body += ",\"radio_version\":" + String(get_remote_module_radio_version());
        body += ",\"paired\":" + String(bool_json(has_paired_remote()));
        body += ",\"paired_remote_id\":" + String(get_paired_remote_id());
        body += ",\"paired_remote_frame_count\":" + String(get_paired_remote_frame_count());
        body += ",\"last_frame_processing_us\":" + String(get_remote_module_last_frame_processing_us());
        body += ",\"max_frame_processing_us\":" + String(get_remote_module_max_frame_processing_us());
        body += ",\"average_frame_processing_us\":" + String(get_remote_module_average_frame_processing_us()) + "}";
        body += "\n}\n";

        const String filename_id = filename_component(manufacturing.board_serial && manufacturing.board_serial[0]
            ? manufacturing.board_serial : wifi.unique_id);
        String timestamp = "undated";
        if (generated_at.length() == 24) {
            timestamp = generated_at.substring(0, 19);
            timestamp.replace("T", "-");
            timestamp.replace(":", "-");
        }
        const String purpose = is_shipment_finalization_mode() ? String("-shipment") : String();
        const String filename = "popup-controller-" + filename_id + purpose + "-" + timestamp + ".json";
        const String formatted_body = pretty_json(body);
        s_http.sendHeader("Cache-Control", "no-store");
        s_http.sendHeader("Content-Disposition", "attachment; filename=\"" + filename + "\"");
        s_http.send(200, "application/json; charset=utf-8", formatted_body);
    }

    void clear_errors()
    {
        if (error_log_manager.get_error_count() == 0)
        {
            s_http.send(200, "application/json", "{\"cleared\":true}");
            return;
        }
        PortalCommand command{};
        command.type = PortalCommandType::CLEAR_ERRORS;
        if (!enqueue_portal_command(command))
        {
            s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}");
            return;
        }
        s_http.send(202, "application/json", "{\"accepted\":true}");
    }

    void request_reboot()
    {
        if (firmware_update_session_active())
        {
            s_http.send(409, "text/plain", "Firmware update in progress.");
            return;
        }
        PortalCommand command{};
        command.type = PortalCommandType::REBOOT;
        if (!enqueue_portal_command(command))
        {
            s_http.send(503, "text/plain", "Controller command queue is busy.");
            return;
        }
        s_http.send(202, "text/plain", "Reboot requested.");
    }

    void request_factory_reset()
    {
        if (s_http.arg("confirmation") != "RESET")
        {
            s_http.send(400, "application/json", "{\"error\":\"Type RESET to confirm\"}");
            return;
        }
        const String mode = s_http.arg("mode");
        if (mode != "shipment" && mode != "settings") {
            s_http.send(400, "application/json", "{\"error\":\"Reload the page and review the reset mode.\"}");
            return;
        }
        switch (request_portal_reset(mode == "shipment")) {
            case PortalResetStatus::COMPLETE:
                s_http.send(200, "application/json", "{\"complete\":true}");
                break;
            case PortalResetStatus::FAILED:
                s_http.send(500, "application/json", "{\"error\":\"Reset failed. Some settings may have changed. Check the serial log.\"}");
                break;
            case PortalResetStatus::PENDING:
                s_http.send(503, "application/json", "{\"error\":\"Reset still pending. Check the controller before retrying.\"}");
                break;
            default:
                s_http.send(503, "application/json", "{\"error\":\"Controller busy. Reset was not queued.\"}");
        }
    }

    const char* shipment_status_name(ShipmentFinalizationStatus status)
    {
        switch (status)
        {
            case ShipmentFinalizationStatus::RUNNING: return "running";
            case ShipmentFinalizationStatus::SUCCEEDED: return "succeeded";
            case ShipmentFinalizationStatus::FAILED: return "failed";
            default: return "idle";
        }
    }

    const char* shipment_failure_name(ShipmentFinalizationFailure failure)
    {
        switch (failure)
        {
            case ShipmentFinalizationFailure::ALREADY_ACTIVE: return "already_active";
            case ShipmentFinalizationFailure::WIFI_PASSWORD: return "wifi_password";
            case ShipmentFinalizationFailure::ERROR_LOG: return "error_log";
            case ShipmentFinalizationFailure::STATISTICS: return "statistics";
            case ShipmentFinalizationFailure::DIAGNOSTICS: return "diagnostics";
            case ShipmentFinalizationFailure::ILLUMINATION_FAULT_CONFIGURATION: return "illumination_fault_configuration";
            case ShipmentFinalizationFailure::REMOTE_INPUT_CONFIGURATION: return "remote_input_configuration";
            case ShipmentFinalizationFailure::POP_UP_CONFIGURATION: return "pop_up_configuration";
            case ShipmentFinalizationFailure::USER_ADJUSTMENTS: return "user_adjustments";
            case ShipmentFinalizationFailure::POWER_CONFIGURATION: return "power_configuration";
            case ShipmentFinalizationFailure::TIMING_CALIBRATION: return "timing_calibration";
            case ShipmentFinalizationFailure::WIFI_ENABLE: return "wifi_enable";
            case ShipmentFinalizationFailure::MISSING_FACTORY_PARTITION: return "missing_factory_partition";
            case ShipmentFinalizationFailure::FACTORY_BASELINE: return "factory_baseline";
            default: return "none";
        }
    }

    void send_shipment_finalization_status()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "application/json", "{\"error\":\"Manufacturing access required\"}");
            return;
        }
        const String body = String("{\"status\":") +
            json_string(shipment_status_name(get_shipment_finalization_status())) +
            ",\"shipment_mode\":" + bool_json(is_shipment_finalization_mode()) +
            ",\"failure\":" + json_string(shipment_failure_name(get_shipment_finalization_failure())) +
            ",\"message\":" + json_string(get_shipment_finalization_failure_message()) + "}";
        s_http.sendHeader("Cache-Control", "no-store");
        s_http.send(200, "application/json", body);
    }

    void request_shipment_finalization()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "application/json", "{\"error\":\"Manufacturing access required\"}");
            return;
        }
        if (is_shipment_finalization_mode())
        {
            s_http.send(409, "application/json", "{\"error\":\"Shipment mode is already active\"}");
            return;
        }
        PortalCommand command{};
        command.type = PortalCommandType::FINALIZE_FOR_SHIPMENT;
        if (!enqueue_portal_command(command))
        {
            s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}");
            return;
        }
        s_http.send(202, "application/json", "{\"accepted\":true}");
    }

    bool load_shipment_label_data(FactoryBaseline& baseline, String& error)
    {
        if (!is_shipment_finalization_mode())
        {
            error = "Shipment finalization has not completed";
            return false;
        }
        if (!load_factory_baseline(baseline))
        {
            error = "Factory baseline is unavailable";
            return false;
        }
        if (!baseline.manufacturing_locked || !baseline.serial_number || !baseline.serial_number[0])
        {
            error = "Manufacturing serial number is unavailable";
            return false;
        }
        if (!baseline.wifi_ssid || !baseline.wifi_ssid[0] ||
            !baseline.wifi_password || !baseline.wifi_password[0])
        {
            error = "Shipment Wi-Fi credentials are unavailable";
            return false;
        }
        return true;
    }

    void send_shipment_label_bridge()
    {
        if (!has_manufacturing_access())
        {
            s_http.send(403, "text/plain", "Manufacturing access required.");
            return;
        }
        FactoryBaseline baseline;
        String error;
        if (!load_shipment_label_data(baseline, error))
        {
            s_http.sendHeader("Cache-Control", "no-store");
            s_http.send(409, "text/plain", error);
            return;
        }

        String html;
        html.reserve(1200);
        html = "<!doctype html><html lang=\"en\"><head><meta charset=\"utf-8\">";
        html += "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">";
        html += "<title>Opening label preview</title></head><body>";
        html += "<form id=\"label-job\" method=\"post\" action=\"http://127.0.0.1:17321/jobs\">";
        html += "<input type=\"hidden\" id=\"image\" name=\"image\"></form>";
        html += "<p id=\"unit\" data-serial=\"" + html_attribute(baseline.serial_number) +
                "\" data-ssid=\"" + html_attribute(baseline.wifi_ssid) +
                "\" data-password=\"" + html_attribute(baseline.wifi_password) + "\">";
        html += "Opening preview... If this page stays open, enable JavaScript and reload.</p>";
        html += "<script src=\"/assets/shipment-label.js\"></script></body></html>";
        s_http.sendHeader("Cache-Control", "no-store");
        s_http.sendHeader("Pragma", "no-cache");
        s_http.sendHeader("Referrer-Policy", "no-referrer");
        s_http.sendHeader("Content-Security-Policy", "default-src 'none'; script-src 'self'; form-action http://127.0.0.1:17321");
        s_http.send(200, "text/html; charset=utf-8", html);
    }

    void recorder_command(bool start)
    {
        if (is_shipment_finalization_mode() || !diagnostics_request(start)) {
            s_http.send(409, "application/json", "{\"error\":\"Recorder unavailable or busy\"}");
            return;
        }
        s_http.send(202, "application/json", "{\"accepted\":true}");
    }

    void recorder_status()
    {
        const auto s = diagnostics_status();
        char body[320];
        snprintf(body, sizeof(body),
            "{\"active\":%s,\"complete\":%s,\"stopped\":%s,\"id\":%u,\"elapsed\":%u,"
            "\"limit\":%u,\"count\":%u,\"dropped\":%u,\"inputs\":%u,\"motors\":%u,\"grace\":%u}",
            bool_json(s.active), bool_json(s.complete), bool_json(s.stopped), unsigned(s.id),
            unsigned(s.duration), unsigned(config::utilities::diagnostics::RECORD_MS), unsigned(s.count),
            unsigned(s.dropped), unsigned(s.inputs), unsigned(s.motors), unsigned(s.grace_ms));
        s_http.sendHeader("Cache-Control", "no-store");
        s_http.send(200, "application/json", body);
    }

    void recorder_csv(bool download)
    {
        RecorderStatus s;
        if (!diagnostics_acquire(s)) {
            s_http.send(409, "text/plain", "No completed recording or recorder busy");
            return;
        }
        if (download) {
            s_http.sendHeader("Content-Disposition", "attachment; filename=PopupController_Diagnostic_" + String(s.id) + ".csv");
        }
        s_http.sendHeader("Cache-Control", "no-store");
        s_http.setContentLength(CONTENT_LENGTH_UNKNOWN);
        s_http.send(200, "text/csv; charset=utf-8", "");
        char line[384];
        String chunk;
        chunk.reserve(1400);
        const unsigned last = s.count + (download ? DIAGNOSTIC_METADATA_ROWS : 0);
        for (unsigned i = 0; i <= last && s_http.client().connected(); ++i) {
            diagnostics_csv(i, line, sizeof(line));
            chunk += line;
            chunk += "\r\n";
            if (chunk.length() >= 1000 || i == last) {
                s_http.sendContent(chunk);
                chunk = "";
            }
        }
        s_http.sendContent("");
        diagnostics_release();
    }

    void send_diagnostics()
    {
        const ManufacturingData manufacturing = get_manufacturing_data();
        const StatisticsCounters& counters = statistics_manager.counters();
        PortalSnapshot snapshot;
        portENTER_CRITICAL(&s_snapshot_lock);
        snapshot = s_snapshot;
        portEXIT_CRITICAL(&s_snapshot_lock);
        String body = "{";
        body += "\"snapshot_age_ms\":" + String(millis() - s_last_snapshot_ms);
        body += ",\"session_runtime_s\":" + String(millis() / 1000U);
        body += ",\"total_runtime_s\":" + String(counters.total_run_time_s);
        body += ",\"board_serial\":" + json_string(manufacturing.board_serial);
        body += ",\"manufacture_date\":" + json_string(manufacturing.manufacture_date);
        body += ",\"bench_mode\":" + String(bool_json(snapshot.bench_mode));
        body += ",\"battery_voltage_v\":" + String(snapshot.battery_voltage_v, 2);
        body += ",\"hotspot_temperature\":" + json_string(snapshot.hotspot_temperature);
        body += ",\"hotspot_supported\":" + String(bool_json(snapshot.hotspot_supported));
        body += ",\"hotspot_connected\":" + String(bool_json(snapshot.hotspot_connected));
        body += ",\"hotspot_read_ok\":" + String(bool_json(snapshot.hotspot_read_ok));
        body += ",\"ambient_temperature\":" + json_string(snapshot.ambient_temperature);
        body += ",\"ambient_supported\":" + String(bool_json(snapshot.ambient_supported));
        body += ",\"ambient_connected\":" + String(bool_json(snapshot.ambient_connected));
        body += ",\"ambient_read_ok\":" + String(bool_json(snapshot.ambient_read_ok));
        body += ",\"external_expander_supported\":" + String(bool_json(config::features::HAS_EXTERNAL_REMOTE_EXPANDER));
        body += ",\"external_expander_connected\":" + String(bool_json(snapshot.external_expander_connected));
        body += ",\"local_expander_supported\":" + String(bool_json(config::features::HAS_LOCAL_IO_EXPANDER));
        body += ",\"local_expander_connected\":" + String(bool_json(snapshot.local_expander_connected));
        body += ",\"fault_expander_supported\":" + String(bool_json(config::features::HAS_FAULT_EXPANDER));
        body += ",\"fault_expander_connected\":" + String(bool_json(snapshot.fault_expander_connected));
        body += ",\"remote_module_supported\":" + String(bool_json(is_remote_module_supported()));
        body += ",\"remote_module_installed\":" + String(bool_json(is_remote_module_installed()));
        body += ",\"remote_module_io_connected\":" + String(bool_json(snapshot.remote_module_io_connected));
        body += ",\"remote_module_radio_connected\":" + String(bool_json(snapshot.remote_module_radio_connected));
        body += ",\"rh_motor_fault\":" + String(bool_json(snapshot.rh_motor_fault));
        body += ",\"lh_motor_fault\":" + String(bool_json(snapshot.lh_motor_fault));
        body += ",\"rh_sense_fault\":" + String(bool_json(snapshot.rh_sense_fault));
        body += ",\"lh_sense_fault\":" + String(bool_json(snapshot.lh_sense_fault));
        body += ",\"illumination_fault\":" + String(bool_json(snapshot.illumination_fault));
        body += ",\"rh_motion_locked_out\":" + String(bool_json(snapshot.rh_motion_locked_out));
        body += ",\"lh_motion_locked_out\":" + String(bool_json(snapshot.lh_motion_locked_out));
        body += ",\"error_count\":" + String(error_log_manager.get_error_count());
        body += ",\"new_error_since_boot\":" + String(bool_json(has_error_reported_since_boot()));
        body += "}";
        s_http.send(200, "application/json", body);
    }

    void update_remote_module_installed()
    {
        if (!is_remote_module_supported()) { s_http.send(409, "application/json", "{\"error\":\"Remote module unsupported\"}"); return; }
        if (!s_http.hasArg("installed")) {
            s_http.send(400, "application/json", "{\"error\":\"Missing installed value\"}");
            return;
        }
        PortalCommand command{};
        command.type = PortalCommandType::SET_REMOTE_MODULE_INSTALLED;
        const String installed = s_http.arg("installed");
        command.enabled = installed == "true" || installed == "1" || installed == "on";
        if (!enqueue_portal_command(command)) {
            s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}");
            return;
        }
        s_http.send(202, "application/json", "{\"accepted\":true}");
    }

    void send_configuration()
    {
        const WifiServiceStatus wifi = get_wifi_service_status();
        const RemoteInputPinMapping mapping = get_remote_input_pin_mapping();
        const RemoteInputActionMapping action_mapping = get_remote_input_action_mapping();
        MotorStallProtectionConfig stall{};
        const bool stall_supported = get_motor_stall_protection_config(stall);
        float battery_a = 1.0f;
        float battery_b = 0.0f;
        const bool battery_calibrated = get_battery_voltage_calibration(battery_a, battery_b);
        String body;
        body.reserve(700);
        body = "{";
        body += "\"sleepy_headlights\":" + String(bool_json(is_sleepy_eye_mode_with_headlights_allowed()));
        const auto wink_queue = get_wink_queue_settings();
        body += ",\"wink_queue_enabled\":" + String(bool_json(wink_queue.enabled));
        body += ",\"max_queued_winks\":" + String(wink_queue.maximum);
        body += ",\"sleepy_override_enabled\":" + String(bool_json(is_sleepy_eye_position_override_enabled()));
        body += ",\"sleepy_override_position\":" + String(get_sleepy_eye_position_override());
        const AdjustmentsConfiguration adjustments = get_adjustments_configuration();
#if POPUP_CONTROLLER_FEATURE_ADJUSTABLE_SOURCES
        body += ",\"led_software\":" + String(bool_json(adjustments.led_software));
        body += ",\"rh_software\":" + String(bool_json(adjustments.rh_software));
#endif
        body += ",\"illumination_brightness_percent\":" + String(adjustments.illumination_brightness_percent);
        body += ",\"rh_sleepy_eye_offset_ms\":" + String(adjustments.rh_sleepy_eye_offset_ms);
        body += ",\"lh_sleepy_eye_offset_ms\":" + String(adjustments.lh_sleepy_eye_offset_ms);
        body += ",\"sensing_debounce_ms\":" + String(get_pop_up_min_state_persist_ms());
        body += ",\"sensing_delay_us\":" + String(get_pop_up_sensing_delay_us());
        body += ",\"pop_up_timeout_ms\":" + String(get_pop_up_timeout_ms());
        body += ",\"light_switch_head_delay_ms\":" + String(get_light_switch_head_delay_ms());
        body += ",\"light_switch_off_delay_ms\":" + String(get_light_switch_off_delay_ms());
        body += ",\"remote_headlights\":" + String(bool_json(are_remote_inputs_with_headlights_allowed()));
        body += ",\"remote_mapping\":[" + String(mapping.remote_input_1) + "," + String(mapping.remote_input_2) + "," + String(mapping.remote_input_3) + "," + String(mapping.remote_input_4) + "]";
        body += ",\"remote_module_supported\":" + String(bool_json(is_remote_module_supported()));
        body += ",\"remote_actions\":[" + String(static_cast<uint8_t>(action_mapping.actions[0])) + "," + String(static_cast<uint8_t>(action_mapping.actions[1])) + "," + String(static_cast<uint8_t>(action_mapping.actions[2])) + "," + String(static_cast<uint8_t>(action_mapping.actions[3])) + "]";
        body += ",\"illumination_reporting\":" + String(bool_json(is_illumination_fault_reporting_enabled()));
        body += ",\"stall_supported\":" + String(bool_json(stall_supported));
        body += ",\"stall_enabled\":" + String(bool_json(stall.enabled));
        body += ",\"stall_current_a\":" + String(stall.current_a, 2);
        body += ",\"stall_duration_ms\":" + String(stall.duration_ms);
        body += ",\"stall_blanking_ms\":" + String(stall.startup_blanking_ms);
        body += ",\"idle_supported\":" + String(bool_json(is_idle_power_off_supported()));
        body += ",\"idle_timeout_s\":" + String(get_idle_time_to_power_off_seconds());
        const PowerConfiguration power = get_power_configuration();
        body += ",\"remote_sleep_supported\":" + String(bool_json(is_two_stage_remote_sleep_supported()));
        body += ",\"remote_sleep_mode\":" + json_string(
            power.remote_radio.receiver_mode == RemoteSleepReceiverMode::WakeOnRadio ? "wor" : "continuous");
        body += ",\"remote_sleep_poll_interval_ms\":" + String(power.remote_radio.polling_interval_ms);
        body += ",\"remote_sleep_rx_time\":" + String(power.remote_radio.rx_time);
        body += ",\"remote_sleep_calibration\":" + json_string(
            power.remote_radio.calibrate_every_fourth_wake ? "every_fourth" : "every_wake");
        body += ",\"two_stage_remote_sleep_enabled\":" + String(bool_json(power.two_stage_remote_sleep_enabled));
        body += ",\"remote_sleep_initial_duration_s\":" + String(power.initial_stage_duration_s);
        body += ",\"remote_wake_evaluation_s\":" + String(power.wake_evaluation_s);
        body += ",\"remote_sleep_initial_threshold_dbm\":" + String(static_cast<int>(power.remote_radio.initial_carrier_threshold_dbm));
        body += ",\"remote_sleep_long_threshold_dbm\":" + String(static_cast<int>(power.remote_radio.long_term_carrier_threshold_dbm));
        body += ",\"remote_sleep_stage\":" + json_string(get_remote_sleep_stage_name());
        body += ",\"remote_sleep_remaining_s\":" + String(get_initial_remote_sleep_remaining_seconds());
        body += ",\"remote_sleep_unqualified_wakes\":" + String(get_unqualified_remote_wake_count());
        body += ",\"remote_wake_evaluation_active\":" + String(bool_json(is_remote_wake_evaluation_active()));
        body += ",\"battery_calibrated\":" + String(bool_json(battery_calibrated));
        body += ",\"battery_voltage_v\":" + String(copy_snapshot().battery_voltage_v, 2);
        body += ",\"battery_a\":" + String(battery_a, 6);
        body += ",\"battery_b\":" + String(battery_b, 6);
        body += ",\"manufacturing_access\":" + String(bool_json(has_manufacturing_access()));
        body += ",\"manufacturing_wifi_override\":" + String(bool_json(is_manufacturing_wifi_override_enabled()));
        body += ",\"shipment_mode\":" + String(bool_json(is_shipment_finalization_mode()));
#if POPUP_CONTROLLER_BOARD_USES_DRV8243_MOTOR_DRIVER
        body += ",\"rh_current_scale\":" + String(RH_DRV8243_MOTOR.current_calibration_scale(), 6);
        body += ",\"rh_current_offset_a\":" + String(RH_DRV8243_MOTOR.current_calibration_offset_a(), 6);
        body += ",\"lh_current_scale\":" + String(LH_DRV8243_MOTOR.current_calibration_scale(), 6);
        body += ",\"lh_current_offset_a\":" + String(LH_DRV8243_MOTOR.current_calibration_offset_a(), 6);
#else
        body += ",\"rh_current_scale\":1.0,\"rh_current_offset_a\":0.0";
        body += ",\"lh_current_scale\":1.0,\"lh_current_offset_a\":0.0";
#endif
        body += ",\"ssid\":" + json_string(wifi.ssid);
        body += ",\"unique_id\":" + json_string(wifi.unique_id);
        auto append_timing = [&](const char* name, const PopUpTimingCalibration& timing) {
            body += ",\"" + String(name) + "\":[";
            bool first = true;
            for (uint16_t dv = config::pop_up::timing_calibration::MIN_BATTERY_VOLTAGE_DV;
                 dv <= config::pop_up::timing_calibration::MAX_BATTERY_VOLTAGE_DV; ++dv) {
                const float voltage = static_cast<float>(dv) / 10.0f;
                const uint16_t samples = timing.get_sample_count(voltage);
                if (samples == 0) continue;
                if (!first) body += ',';
                first = false;
                body += "{\"voltage_v\":" + String(voltage, 1);
                body += ",\"samples\":" + String(samples);
                body += ",\"down_time_ms\":" + String(timing.get_exact_down_time(voltage)) + "}";
            }
            body += ']';
        };
        append_timing("rh_timing", RH_POP_UP.timing_calibration);
        append_timing("lh_timing", LH_POP_UP.timing_calibration);
        body += "}";
        s_http.send(200, "application/json", body);
    }

    bool arg_bool(const char* name) { return s_http.arg(name) == "true" || s_http.arg(name) == "1" || s_http.arg(name) == "on"; }

    bool arg_int(const char* name, int& value)
    {
        if (!s_http.hasArg(name)) return false;
        const String text = s_http.arg(name);
        errno = 0;
        char* end = nullptr;
        const long parsed = strtol(text.c_str(), &end, 10);
        if (errno != 0 || end == text.c_str() || *end != '\0' || parsed < INT_MIN || parsed > INT_MAX) return false;
        value = static_cast<int>(parsed);
        return true;
    }

    void preview_led()
    {
        PortalCommand command{};
        command.type = PortalCommandType::PREVIEW_ILLUMINATION;
#if POPUP_CONTROLLER_FEATURE_ADJUSTABLE_SOURCES
        command.enabled = s_http.arg("source") == "pot";
#endif
        int brightness = 0;
        if (!command.enabled && (!arg_int("brightness_percent", brightness) ||
            brightness < config::adjustments::MIN_ILLUMINATION_BRIGHTNESS_PERCENT ||
            brightness > config::adjustments::MAX_ILLUMINATION_BRIGHTNESS_PERCENT)) {
            s_http.send(400, "application/json", "{\"error\":\"Invalid brightness\"}");
            return;
        }
        command.values8[0] = static_cast<uint8_t>(brightness);
        if (!enqueue_portal_command(command)) {
            s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}");
            return;
        }
        s_http.send(202, "application/json", "{\"accepted\":true}");
    }

    void update_configuration()
    {
        const String action = s_http.arg("action");
        PortalCommand command{};
#if POPUP_CONTROLLER_FEATURE_ADJUSTABLE_SOURCES
        const String source = s_http.arg("source");
#else
        const String source;
#endif
        if (source.length() && source != "pot" && source != "software") {
            s_http.send(400, "application/json", "{\"error\":\"Invalid adjustment source\"}"); return;
        }
        if (action == "sleepy")
        {
            int maximum = 0;
            if (!arg_int("max_queued_winks", maximum) || maximum < 0 ||
                maximum > config::pop_up::MAX_QUEUED_WINKS) {
                s_http.send(400, "application/json", "{\"error\":\"Invalid maximum queued winks\"}"); return;
            }
            int rh_offset = 0;
            int lh_offset = 0;
            if ((source != "pot" && !arg_int("rh_offset_ms", rh_offset)) || !arg_int("lh_offset_ms", lh_offset) ||
                rh_offset < -config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS || rh_offset > config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS ||
                lh_offset < -config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS || lh_offset > config::pop_up::SLEEPY_EYE_OFFSET_MAX_MS) {
                s_http.send(400, "application/json", "{\"error\":\"Alignment outside allowed range\"}"); return;
            }
            command.type = PortalCommandType::SET_SLEEPY_OVERRIDE;
            command.enabled = arg_bool("override_enabled");
            command.values8[0] = static_cast<uint8_t>(s_http.arg("position").toInt());
            if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
            command = {};
            command.type = PortalCommandType::SET_POP_UP_RUNTIME;
            command.enabled = arg_bool("wink_queue_enabled");
            command.values8[0] = static_cast<uint8_t>(maximum);
            command.values32[0] = static_cast<uint32_t>(s_http.arg("sensing_debounce_ms").toInt());
            command.values32[1] = static_cast<uint32_t>(s_http.arg("sensing_delay_us").toInt());
            if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
            const uint32_t head_delay_ms = static_cast<uint32_t>(s_http.arg("head_delay_ms").toInt());
            const uint32_t off_delay_ms = static_cast<uint32_t>(s_http.arg("off_delay_ms").toInt());
            if (head_delay_ms < config::pop_up::LIGHT_SWITCH_DELAY_MIN_MS || head_delay_ms > config::pop_up::LIGHT_SWITCH_DELAY_MAX_MS ||
                off_delay_ms < config::pop_up::LIGHT_SWITCH_DELAY_MIN_MS || off_delay_ms > config::pop_up::LIGHT_SWITCH_DELAY_MAX_MS) {
                s_http.send(400, "application/json", "{\"error\":\"Light-switch delays must be 100-5000 ms\"}"); return;
            }
            command = {};
            command.type = PortalCommandType::SET_LIGHT_SWITCH_DELAYS;
            command.values32[0] = head_delay_ms;
            command.values32[1] = off_delay_ms;
            if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
            command = {};
            command.type = PortalCommandType::SET_ALIGNMENT;
            command.values8[1] = source.length() != 0;
            command.enabled = source == "software";
            command.values32[0] = static_cast<uint32_t>(static_cast<int32_t>(rh_offset));
            command.values32[1] = static_cast<uint32_t>(static_cast<int32_t>(lh_offset));
        }
        else if (action == "remote")
        {
            command.type = PortalCommandType::SET_REMOTE_ACTIONS;
            for (uint8_t i = 0; i < 4; ++i) {
                const int value = s_http.arg(String("action") + (i + 1)).toInt();
                if (!is_valid_remote_input_action(static_cast<uint8_t>(value))) { s_http.send(400, "application/json", "{\"error\":\"Invalid remote action\"}"); return; }
                command.values8[i] = static_cast<uint8_t>(value);
            }
            if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
            s_http.send(202, "application/json", "{\"accepted\":true}");
            return;
        }
        else if (action == "adjustments")
        {
            int brightness = 0;
            if (source != "pot" && (!arg_int("brightness_percent", brightness) || brightness < 0 || brightness > 100)) {
                s_http.send(400, "application/json", "{\"error\":\"Invalid brightness\"}"); return;
            }
            command.type = PortalCommandType::SET_BRIGHTNESS;
            command.values8[0] = static_cast<uint8_t>(brightness);
            command.values8[1] = source.length() != 0;
            command.enabled = source == "software";
        }
        else if (action == "safety")
        {
            const uint32_t timeout_ms = static_cast<uint32_t>(s_http.arg("timeout_ms").toInt());
            if (timeout_ms < config::pop_up::TIMEOUT_MIN_MS || timeout_ms > config::pop_up::TIMEOUT_MAX_MS) {
                s_http.send(400, "application/json", "{\"error\":\"Pop-up timeout must be 1000-5000 ms\"}"); return;
            }
            command.type = PortalCommandType::SET_SLEEPY_HEADLIGHTS;
            command.enabled = arg_bool("sleepy_headlights");
            if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
            command = {};
            command.type = PortalCommandType::SET_REMOTE_HEADLIGHTS;
            command.enabled = arg_bool("remote_headlights");
            if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
            command = {};
            command.type = PortalCommandType::SET_POP_UP_TIMEOUT;
            command.values32[0] = timeout_ms;
            if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
            command = {};
            command.type = PortalCommandType::SET_STALL_PROTECTION;
            command.enabled = arg_bool("stall_enabled");
            command.values_float[0] = s_http.arg("current_a").toFloat();
            command.values32[0] = static_cast<uint32_t>(s_http.arg("duration_ms").toInt());
            command.values32[1] = static_cast<uint32_t>(s_http.arg("blanking_ms").toInt());
            if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
            s_http.send(202, "application/json", "{\"accepted\":true}");
            return;
        }
        else if (action == "power")
        {
            command.type = PortalCommandType::SET_POWER_CONFIGURATION;
            command.values32[0] = static_cast<uint32_t>(s_http.arg("idle_timeout_s").toInt());
            command.values32[1] = static_cast<uint32_t>(s_http.arg("remote_initial_duration_s").toInt());
            command.values32[2] = static_cast<uint32_t>(s_http.arg("remote_wake_evaluation_s").toInt());
            command.values32[3] = static_cast<uint32_t>(s_http.arg("remote_poll_interval_ms").toInt());
            command.values8[0] = static_cast<uint8_t>(RemoteSleepReceiverMode::WakeOnRadio);
            command.values8[1] = static_cast<uint8_t>(s_http.arg("remote_rx_time").toInt());
            command.values8[2] = s_http.arg("remote_calibration") == "every_fourth" ? 1u : 0u;
            command.values8[3] = arg_bool("two_stage_remote_sleep") ? 1u : 0u;
            command.values8[4] = static_cast<uint8_t>(static_cast<int8_t>(s_http.arg("remote_initial_threshold_dbm").toInt()));
            command.values8[5] = static_cast<uint8_t>(static_cast<int8_t>(s_http.arg("remote_long_threshold_dbm").toInt()));
        }
        else if (action == "calibration")
        {
            if (!has_manufacturing_access()) { s_http.send(403, "application/json", "{\"error\":\"Manufacturing access required\"}"); return; }
            if (!s_http.hasArg("battery_a") || !s_http.hasArg("battery_b")) { s_http.send(400, "application/json", "{\"error\":\"Missing calibration constants\"}"); return; }
            command.type = PortalCommandType::SET_BATTERY_CALIBRATION;
            command.values_float[0] = s_http.arg("battery_a").toFloat();
            command.values_float[1] = s_http.arg("battery_b").toFloat();
            if (!std::isfinite(command.values_float[0]) || command.values_float[0] <= 0.0f || !std::isfinite(command.values_float[1])) {
                s_http.send(400, "application/json", "{\"error\":\"Invalid calibration constants\"}"); return;
            }
        }
        else if (action == "wifi")
        {
            const String password = s_http.arg("wifi_password");
            if (password.length() > 0)
            {
                if (password.length() < config::wifi::PASSWORD_MIN_LENGTH || password.length() > config::wifi::PASSWORD_MAX_LENGTH) {
                    s_http.send(400, "application/json", "{\"error\":\"Password must be 8-63 characters\"}"); return;
                }
                for (size_t i = 0; i < password.length(); ++i) {
                    const unsigned char c = static_cast<unsigned char>(password[i]);
                    if (c < 0x20 || c > 0x7e) { s_http.send(400, "application/json", "{\"error\":\"Password must use printable ASCII characters\"}"); return; }
                }
                command.type = PortalCommandType::SET_WIFI_PASSWORD;
                std::strncpy(command.text, password.c_str(), sizeof(command.text) - 1);
                if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
                command = {};
            }
            command.type = PortalCommandType::SET_WIFI_ENABLED;
            command.enabled = arg_bool("wifi_enabled");
        }
        else { s_http.send(400, "application/json", "{\"error\":\"Unknown action\"}"); return; }

        if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
        s_http.send(202, "application/json", "{\"accepted\":true}");
    }

    const char* pairing_result_name(RemotePairingResult result)
    {
        switch (result) {
            case RemotePairingResult::Waiting: return "waiting";
            case RemotePairingResult::Success: return "success";
            case RemotePairingResult::TimedOut: return "timed_out";
            default: return "idle";
        }
    }

#if POPUP_CONTROLLER_FEATURE_ADJUSTABLE_SOURCES
    struct PotSnapshot {
        bool available = false;
        int rh_ms = 0;
        int brightness = 0;
    };
    PotSnapshot s_pots;
    bool s_pots_requested = false;

    void send_pots()
    {
        portENTER_CRITICAL(&s_snapshot_lock);
        s_pots_requested = true;
        const auto pots = s_pots;
        portEXIT_CRITICAL(&s_snapshot_lock);
        String body = "{}";
        if (pots.available) body = "{\"rh_offset_ms\":" + String(pots.rh_ms) + ",\"brightness_percent\":" + String(pots.brightness) + "}";
        s_http.send(200, "application/json", body);
    }
#endif

    void send_remote_status()
    {
        if (!is_remote_module_supported()) {
            String result = "{\"connected\":" + String(bool_json(copy_snapshot().external_expander_connected));
            result += ",\"presses\":[";
            for (uint8_t input = 1; input <= 4; ++input) {
                if (input > 1) result += ",";
                result += String(remote_input_press_count(input));
            }
            s_http.send(200, "application/json", result + "]}");
            return;
        }
        String body = "{";
        body += "\"supported\":" + String(bool_json(is_remote_module_supported()));
        body += ",\"connected\":" + String(bool_json(is_remote_module_connected()));
        body += ",\"paired\":" + String(bool_json(has_paired_remote()));
        body += ",\"remote_id\":" + String(get_paired_remote_id());
        body += ",\"pairing_state\":" + json_string(pairing_result_name(get_remote_module_pairing_result()));
        body += ",\"remaining_ms\":" + String(get_remote_module_pairing_remaining_ms());
        body += ",\"frame_sequence\":" + String(get_remote_module_received_frame_sequence());
        body += ",\"pairing_attempt\":" + String(get_remote_module_pairing_attempt_sequence());
        body += ",\"last_button\":" + String(get_remote_module_last_received_button());
        body += ",\"last_frame_paired\":" + String(bool_json(was_remote_module_last_frame_paired()));
        body += "}";
        s_http.send(200, "application/json", body);
    }

    void start_remote_pairing()
    {
        if (!is_remote_module_connected()) { s_http.send(409, "application/json", "{\"error\":\"Remote receiver unavailable\"}"); return; }
        PortalCommand command{};
        command.type = PortalCommandType::START_REMOTE_PAIRING;
        if (!enqueue_portal_command(command)) { s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}"); return; }
        s_http.send(202, "application/json", "{\"accepted\":true}");
    }

    bool parse_timing_deletions(const String& value, uint64_t& mask)
    {
        mask = 0;
        if (value.isEmpty()) return true;

        int start = 0;
        while (start < value.length()) {
            const int separator = value.indexOf(',', start);
            const int end = separator < 0 ? value.length() : separator;
            const String token = value.substring(start, end);
            if (token.isEmpty()) return false;
            for (unsigned int i = 0; i < token.length(); ++i) {
                if (!isDigit(token[i])) return false;
            }
            const long decivolt = token.toInt();
            if (decivolt < config::pop_up::timing_calibration::MIN_BATTERY_VOLTAGE_DV ||
                decivolt > config::pop_up::timing_calibration::MAX_BATTERY_VOLTAGE_DV) return false;
            mask |= UINT64_C(1) << static_cast<uint8_t>(
                decivolt - config::pop_up::timing_calibration::MIN_BATTERY_VOLTAGE_DV);
            if (separator < 0) break;
            start = separator + 1;
        }
        return true;
    }

    void save_timing_calibration_from_portal()
    {
        PortalCommand command{};
        command.type = PortalCommandType::SAVE_TIMING_CALIBRATION;
        command.enabled = s_http.arg("clear_all") == "true";
        if (!command.enabled &&
            (!parse_timing_deletions(s_http.arg("rh_delete"), command.values64[0]) ||
             !parse_timing_deletions(s_http.arg("lh_delete"), command.values64[1]))) {
            s_http.send(400, "application/json", "{\"error\":\"Invalid timing calibration deletion list\"}");
            return;
        }
        if (!enqueue_portal_command(command)) {
            s_http.send(503, "application/json", "{\"error\":\"Command queue full\"}");
            return;
        }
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
        if (s_http.arg("board") != config::board::ID)
        {
            strncpy(s_upload_error, "bundle board does not match this controller", sizeof(s_upload_error) - 1);
            return false;
        }
        return true;
    }

    void handle_firmware_upload()
    {
        if (s_reboot_pending) return;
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
        if (s_reboot_pending) {
            s_http.send(409, "text/plain", "reboot pending");
            return;
        }
        if (!s_upload_succeeded)
        {
            s_http.send(400, "text/plain", s_upload_error[0] ? s_upload_error : "firmware upload failed");
            return;
        }
        s_http.send(200, "application/json", "{\"ok\":true}");
    }

    void request_update_reboot()
    {
        if (s_reboot_pending || !s_upload_succeeded || s_updater.active())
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
        s_http.on("/assets/config.css", HTTP_GET, [] {
            String css(portal_assets::CONFIG_CSS);
            css += portal_assets::CONFIG_POPUP_CSS;
            css += portal_assets::CONFIG_TIMING_CSS;
            css += portal_assets::PORTAL_PAGE_CSS;
            set_asset_cache_policy();
            s_http.send(200, "text/css; charset=utf-8", css);
        });
        s_http.on("/assets/app.js", HTTP_GET, [] {
            set_asset_cache_policy();
            s_http.sendHeader("Content-Encoding", "gzip");
            s_http.send_P(200, "application/javascript; charset=utf-8",
                          portal_assets::APP_JS, portal_assets::APP_JS_SIZE);
        });
        const char* pages[] = {"statistics", "manufacturing", "errors", "configuration", "configuration-pop-up", "configuration-adjustments", "configuration-inputs", "configuration-safety", "configuration-power", "configuration-calibration", "configuration-wifi", "diagnostic-recorder", "diagnostics"};
        for (const char* page : pages)
        {
            const String path = String('/') + page;
            s_http.on(path.c_str(), HTTP_GET, [page] { send_page(page); });
        }
        s_http.on("/api/status", HTTP_GET, send_status);
#if POPUP_CONTROLLER_FEATURE_ADJUSTABLE_SOURCES
        s_http.on("/api/pots", HTTP_GET, send_pots);
#endif
        s_http.on("/api/statistics", HTTP_GET, send_statistics);
        s_http.on("/api/manufacturing", HTTP_GET, send_manufacturing);
        s_http.on("/api/errors", HTTP_GET, send_errors);
        s_http.on("/api/export", HTTP_GET, send_data_export);
        s_http.on("/api/errors/clear", HTTP_POST, clear_errors);
        s_http.on("/api/reboot", HTTP_POST, request_reboot);
        s_http.on("/api/factory-reset", HTTP_GET, []() {
            s_http.send(200, "application/json", has_factory_baseline() ?
                "{\"mode\":\"shipment\"}" : "{\"mode\":\"settings\"}");
        });
        s_http.on("/api/factory-reset", HTTP_POST, request_factory_reset);
        s_http.on("/api/shipment-finalization", HTTP_GET, send_shipment_finalization_status);
        s_http.on("/api/shipment-finalization", HTTP_POST, request_shipment_finalization);
        s_http.on("/assets/shipment-label.js", HTTP_GET, [] {
            s_http.send_P(200, "application/javascript", portal_assets::LABEL_JS);
        });
        s_http.on("/shipment-label", HTTP_GET, send_shipment_label_bridge);
        s_http.on("/api/diagnostic-recorder/status", HTTP_GET, recorder_status);
        s_http.on("/api/diagnostic-recorder/start", HTTP_POST, [] { recorder_command(true); });
        s_http.on("/api/diagnostic-recorder/stop", HTTP_POST, [] { recorder_command(false); });
        s_http.on("/api/diagnostic-recorder/events", HTTP_GET, [] { recorder_csv(false); });
        s_http.on("/api/diagnostic-recorder/download", HTTP_GET, [] { recorder_csv(true); });
        s_http.on("/api/diagnostics", HTTP_GET, send_diagnostics);
        s_http.on("/api/diagnostics/remote-module-installed", HTTP_POST, update_remote_module_installed);
        s_http.on("/api/configuration", HTTP_GET, send_configuration);
        s_http.on("/api/led/preview", HTTP_POST, preview_led);
        s_http.on("/api/configuration", HTTP_POST, update_configuration);
        s_http.on("/manufacturing/unlock", HTTP_GET, unlock_manufacturing_access);
        s_http.on("/manufacturing/lock", HTTP_GET, lock_manufacturing_access);
        s_http.on("/api/manufacturing/test", HTTP_POST, shipment_test_status);
        s_http.on("/api/manufacturing/wifi-override", HTTP_GET, send_manufacturing_wifi_override);
        s_http.on("/api/manufacturing/wifi-override", HTTP_POST, update_manufacturing_wifi_override);
        s_http.on("/calibration/battery-voltage", HTTP_GET, send_battery_voltage_calibration_page);
        s_http.on("/calibration/motor-current", HTTP_GET, send_motor_current_calibration_page);
        s_http.on("/calibration/controller-identity", HTTP_GET, send_controller_identity_page);
        s_http.on("/api/calibration/battery-voltage", HTTP_GET, send_battery_voltage_calibration);
        s_http.on("/api/calibration/motor-current", HTTP_GET, send_motor_current_calibration);
        s_http.on("/api/calibration/motor-current/test", HTTP_POST, start_motor_current_calibration);
        s_http.on("/api/calibration/motor-current/save", HTTP_POST, save_motor_current_calibration_from_portal);
        s_http.on("/api/calibration/controller-identity", HTTP_GET, send_controller_identity);
        s_http.on("/api/calibration/controller-identity", HTTP_POST, save_controller_identity_from_portal);
        s_http.on("/api/calibration/timing/save", HTTP_POST, save_timing_calibration_from_portal);
        s_http.on("/api/remote", HTTP_GET, send_remote_status);
        s_http.on("/api/remote/pair", HTTP_POST, start_remote_pairing);
#if POPUP_CONTROLLER_FEATURE_WEB_OTA
        s_http.on("/firmware", HTTP_GET, [] {
            set_html_cache_policy();
            s_http.send_P(200, "text/html; charset=utf-8", portal_assets::FIRMWARE_HTML);
        });
        s_http.on("/api/update/application", HTTP_POST, finish_firmware_upload, handle_firmware_upload);
        s_http.on("/api/update/reboot", HTTP_POST, request_update_reboot);
#else
        s_http.on("/firmware", HTTP_GET, [] { s_http.send(404, "text/plain", "Web firmware update is not supported on this board."); });
#endif
        s_http.on("/generate_204", HTTP_GET, [] { s_http.sendHeader("Location", "/", true); s_http.send(302); });
        s_http.on("/hotspot-detect.html", HTTP_GET, send_home);
        s_http.onNotFound([] { s_http.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true); s_http.send(302); });
    }
}

bool PortalServer::start(const char* hostname)
{
    if (running_) return true;
    if (!s_routes_registered)
    {
        const char* header_keys[] = {"Cookie", "If-None-Match"};
        s_http.collectHeaders(header_keys, 2);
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
        reboot_controller();
    }
#endif
}

void PortalServer::update_snapshot()
{
    const uint32_t now_ms = millis();
#if POPUP_CONTROLLER_FEATURE_ADJUSTABLE_SOURCES
    // Keep ADS7138 transactions on the main task and out of active motion.
    static uint32_t last_pot_check_ms = 0;
    if (now_ms - last_pot_check_ms >= config::adjustments::POT_SAMPLE_INTERVAL_MS) {
        last_pot_check_ms = now_ms;
        portENTER_CRITICAL(&s_snapshot_lock);
        const bool requested = s_pots_requested;
        s_pots_requested = false;
        portEXIT_CRITICAL(&s_snapshot_lock);
        if (requested) {
            PotSnapshot pots;
            pots.available = is_local_expander_connected() &&
                RH_POP_UP.get_target() == PopUpState::IDLE && LH_POP_UP.get_target() == PopUpState::IDLE;
            if (pots.available) {
                pots.rh_ms = read_rh_offset_pot_ms();
                pots.brightness = lroundf(read_brightness_pot_volts() * 100.0f / 3.3f);
            }
            portENTER_CRITICAL(&s_snapshot_lock);
            s_pots = pots;
            portEXIT_CRITICAL(&s_snapshot_lock);
        }
    }
#endif
    if (s_last_snapshot_ms != 0 && now_ms - s_last_snapshot_ms < 3000U) return;

    PortalSnapshot next;
    next.bench_mode = is_controller_bench_mode_enabled();
    next.light_switch = get_light_switch_state();
    next.rh_state = RH_POP_UP.get_state();
    next.lh_state = LH_POP_UP.get_state();
    next.battery_raw_voltage_v = read_uncalibrated_battery_voltage();
    float battery_a = 1.0f;
    float battery_b = 0.0f;
    (void)get_battery_voltage_calibration(battery_a, battery_b);
    next.battery_voltage_v = (battery_a * next.battery_raw_voltage_v) + battery_b;
    const TemperatureReadResult hotspot_reading = read_temperature(TemperatureSensorRole::Hotspot);
    const TemperatureReadResult ambient_reading = read_temperature(TemperatureSensorRole::Ambient);
    const String hotspot = temperature_text(hotspot_reading);
    const String ambient = temperature_text(ambient_reading);
    hotspot.toCharArray(next.hotspot_temperature, sizeof(next.hotspot_temperature));
    ambient.toCharArray(next.ambient_temperature, sizeof(next.ambient_temperature));
    next.hotspot_supported = hotspot_reading.supported;
    next.hotspot_connected = hotspot_reading.connected;
    next.hotspot_read_ok = hotspot_reading.read_ok;
    next.ambient_supported = ambient_reading.supported;
    next.ambient_connected = ambient_reading.connected;
    next.ambient_read_ok = ambient_reading.read_ok;
    next.external_expander_connected = is_external_expander_connected();
    next.local_expander_connected = is_local_expander_connected();
    next.fault_expander_connected = is_fault_expander_connected();
    next.remote_module_io_connected = is_remote_module_io_connected();
    next.remote_module_radio_connected = is_remote_module_radio_connected();
    if (config::features::HAS_FAULT_EXPANDER && next.fault_expander_connected)
    {
        next.rh_motor_fault = is_fault_expander_signal_active(FaultExpanderSignal::RH_MOTOR_FAULT);
        next.lh_motor_fault = is_fault_expander_signal_active(FaultExpanderSignal::LH_MOTOR_FAULT);
        next.rh_sense_fault = is_fault_expander_signal_active(FaultExpanderSignal::RH_SENSE_FAULT);
        next.lh_sense_fault = is_fault_expander_signal_active(FaultExpanderSignal::LH_SENSE_FAULT);
        next.illumination_fault = is_fault_expander_signal_active(FaultExpanderSignal::ILLUMINATION_FAULT);
    }
    next.rh_motion_locked_out = RH_POP_UP.is_motion_locked_out();
    next.lh_motion_locked_out = LH_POP_UP.is_motion_locked_out();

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
