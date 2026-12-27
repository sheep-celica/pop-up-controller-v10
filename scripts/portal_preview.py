"""Loopback-only preview. All state belongs to one short-lived server."""
import argparse
from collections import Counter
from contextlib import contextmanager
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import re
from threading import Event, Thread
from urllib.parse import parse_qsl, urlsplit

from portal_assets import Assets, FIXTURES

# Page ID -> readiness selector and additional states. Firmware and the label
# bridge have standalone documents without data-page attributes.
PAGES = {
    "components": ("#examples", "feedback dialog"),
    "home": ("#fw-version", "long"),
    "configuration": ("#factory-reset-open", "factory-reset manufacturing overview incomplete shipped initial testing passed"),
    "manufacturing": ("[data-export-controller]", "long"),
    "configuration-pop-up": ("#advanced-toggle", "advanced dependent"),
    "configuration-adjustments": ("#brightness-percent", "dependent"),
    "configuration-safety": ("#stall-expand", "advanced invalid disable accepted saving rejected disconnected delayed unavailable recovery"),
    "configuration-power": ("#sleep-total", "dependent polling scrolled restart"),
    "configuration-wifi": ("#wifi-reveal", "disable invalid shutdown"),
    "configuration-inputs": ("#remote-state", "empty paired pairing missing"),
    "configuration-calibration": ("#timing-chart", "customer manufacturing confirm completed timing-expanded shipment-pending shipment-complete"),
    "calibration-battery-voltage": ("#battery-cal-capture", "samples accepted"),
    "calibration-motor-current": ("#motor-cal-rh-run", "running failure verified"),
    "calibration-controller-identity": (".battery-cal-page", "locked unlocked submitting"),
    "diagnostics": ("#remote-installed", "healthy fault"),
    "diagnostic-recorder": ("#rec-action:enabled", "recording"),
    "errors": ("#page-content .panel", "empty long"),
    "statistics": ("#statistics-inputs", "large"),
    "firmware": ("#bundle:enabled", "idle selected progress failure"),
    "shipment-label": ("#preview", ""),
}
CASES = [f"{page}@{state}" for page, (_, states) in PAGES.items()
         for state in ["default", *states.split()]]
URLS = {p: "/" + p for p in PAGES}
URLS["components"] = "/dev/components"
URLS["home"] = "/"
for page in ("battery-voltage", "motor-current", "controller-identity"):
    URLS["calibration-" + page] = "/calibration/" + page
PATHS = {path: page for page, path in URLS.items()}
MOTOR = "calibration/motor-current"
IDENTITY = "calibration/controller-identity"
BATTERY = "calibration/battery-voltage"
REC = "diagnostic-recorder/status"
SHIP = "shipment-finalization"
OVERRIDE = "manufacturing/wifi-override"


class Preview:
    def __init__(self, case):
        if case not in CASES:
            raise ValueError(f"Unknown case {case}")
        page, state = case.split("@")
        self.page, self.state = page, state
        self.calls = Counter()
        self.release = Event()
        data = self.data = json.loads((FIXTURES / "responses.json").read_text())
        c = self.config = data["configuration"]
        c["manufacturing_access"] = (page.startswith("calibration-") or page == "shipment-label"
                                     or state in ("manufacturing", "overview", "initial", "testing", "passed", "incomplete", "shipped", "confirm", "completed", "shipment-pending", "shipment-complete"))
        if state in ("shipment-complete", "shipped") or page == "shipment-label":
            c["shipment_mode"] = True
            data[SHIP].update(status="succeeded", shipment_mode=True)
        if state == "long":
            if page == "home":
                data["status"]["firmware"] = "1.2.3-preview.12345678"
            elif page == "manufacturing":
                data[page]["board_serial"] = "PREVIEW-000000000042"
            else:
                entry = dict(boot_count=42, code=17, timestamp_ms=32001, battery_mv=12600,
                             temperature_decic=245, name="Synthetic right motor position sensing timeout during movement")
                data["errors"].update(count=1, new_since_boot=True, entries=[entry])
        if state == "large":
            data["statistics"] = dict.fromkeys(data["statistics"], 4294967295)
        if state == "fault":
            data["diagnostics"].update(rh_motor_fault=True, new_error_since_boot=True, error_count=1)
        if state == "recording":
            data[REC].update(active=True, id=1, elapsed=12000)
        if state in ("empty", "missing", "pairing"):
            data["remote"].update(paired=False, remote_id=0, connected=state != "missing")
        if state in ("initial", "testing", "passed"):
            c.update(battery_calibrated=True, rh_current_scale=1.02, lh_current_scale=0.98)
        if state == "incomplete":
            data["diagnostics"]["remote_module_installed"] = False
            c.update(rh_timing=[], battery_calibrated=False)
        if state in ("unlocked", "incomplete", "submitting"):
            data[IDENTITY].update(locked=False, board_serial="", serial_number="", manufacture_date="")
        if state == "dependent":
            c.update(wink_queue_enabled=False, led_software=False, sleepy_override_enabled=True, two_stage_remote_sleep_enabled=False)
        if state == "timing-expanded":
            for side in ("rh", "lh"):
                c[side + "_timing"] = [dict(voltage_v=11 + n/10, samples=n+1, down_time_ms=590-4*n)
                                       for n in range(32)]
        self.assets = Assets(data["status"])

    def read(self, key):
        d = self.data
        count = self.calls[key]
        if key == "configuration" and (count == 1 or self.state == "unavailable"):
            if self.state == "delayed":
                self.release.wait(0.6)
            if self.state in ("unavailable", "recovery"):
                return 503, {"error": "Synthetic outage"}
        if key == "status" and self.state == "polling":
            d[key]["idle_remaining_s"] = max(0, 3541 - min(count, 2))
        if key == BATTERY and self.state == "samples":
            voltage = 12 + count/10
            d[key].update(raw_voltage_v=voltage, voltage_v=voltage)
        if key == MOTOR and d[key]["status"] == "running" and self.state != "running":
            failed = self.state == "failure"
            d[key].update(status="failed" if failed else "complete", revision=d[key]["revision"]+1,
                          reason="Synthetic test failure" if failed else "", sample_count=100,
                          active_current_a=2, uncorrected_current_a=2)
        if key == SHIP and d[key]["status"] == "running" and self.state != "shipment-pending":
            d[key].update(status="succeeded", shipment_mode=True)
            self.config["shipment_mode"] = True
        if key == "remote" and d[key]["pairing_state"] == "waiting" and self.state != "pairing":
            d[key].update(pairing_state="success", paired=True, remote_id=1234, remaining_ms=0)
        if key == "export":
            # Only a synthetic download for exercising the browser action.
            status = d["status"]
            return 200, dict(export=dict(schema="popup-controller-export", schema_version=2,
                                         restoration_supported=False, generated_at=None,
                                         generated_at_source="unavailable", controller_uptime_ms=120000),
                             identity=dict(firmware_version=status["firmware"], board_id=status["board_id"],
                                           board_name=status["board_name"], hardware_revision="F",
                                           build_timestamp=status["build_timestamp"],
                                           wifi_unique_id=status["unique_id"], ssid=status["ssid"]),
                             capabilities={}, manufacturing=d["manufacturing"], factory_baseline={},
                             configuration=self.config, calibration=d[BATTERY], statistics=d["statistics"],
                             errors=d["errors"], current_state=status, diagnostics=d["diagnostics"],
                             remote_module=d["remote"])
        if key in ("diagnostic-recorder/events", "diagnostic-recorder/download"):
            if not d[REC]["complete"]:
                return 409, "No completed recording"
            return 200, "sequence,time_ms,category,source,previous_value,new_value,previous_duration_ms\n"
        if key in d:
            return 200, d[key]
        return 404, {"error": "Unknown GET /api/" + key}

    def configure(self, args):
        c = self.config
        action = args.get("action")
        flags = {"safety": ["sleepy_headlights", "remote_headlights", "stall_enabled"],
                 "sleepy": ["override_enabled", "wink_queue_enabled"], "power": ["two_stage_remote_sleep"]}
        aliases = dict(timeout_ms="pop_up_timeout_ms", current_a="stall_current_a",
                       duration_ms="stall_duration_ms", blanking_ms="stall_blanking_ms",
                       brightness_percent="illumination_brightness_percent", override_enabled="sleepy_override_enabled",
                       position="sleepy_override_position",
                       head_delay_ms="light_switch_head_delay_ms", off_delay_ms="light_switch_off_delay_ms",
                       remote_initial_duration_s="remote_sleep_initial_duration_s",
                       remote_poll_interval_ms="remote_sleep_poll_interval_ms",
                       remote_rx_time="remote_sleep_rx_time", remote_calibration="remote_sleep_calibration",
                       remote_initial_threshold_dbm="remote_sleep_initial_threshold_dbm",
                       remote_long_threshold_dbm="remote_sleep_long_threshold_dbm",
                       two_stage_remote_sleep="two_stage_remote_sleep_enabled",
                       rh_offset_ms="rh_sleepy_eye_offset_ms", lh_offset_ms="lh_sleepy_eye_offset_ms")
        if action in ("adjustments", "sleepy"):
            c["led_software" if action == "adjustments" else "rh_software"] = args.get("source") != "pot"
        if action == "remote":
            c["remote_actions"] = [int(args[f"action{i}"]) for i in range(1, 5)]
        if action == "wifi":
            c["wifi_enabled"] = args.get("wifi_enabled") in ("on", "1", "true")
            self.data["status"]["wifi_enabled"] = c["wifi_enabled"]
        for name in flags.get(action, []):
            args.setdefault(name, "false")
        for name, value in args.items():
            field = aliases.get(name, name)
            if field not in c or field.startswith(("manufacturing", "shipment", "unique")):
                continue
            if type(c[field]) is bool:
                c[field] = value in ("true", "on", "1")
            elif type(c[field]) in (float, int):
                c[field] = float(value)
            elif type(c[field]) is str:
                c[field] = value

    def write(self, key, args):
        d = self.data
        if key == "led/preview":
            value = args.get("brightness_percent", "")
            if args.get("source") != "pot" and not re.fullmatch(r"[0-9]{1,2}|100", value):
                return 400, {"error": "Invalid brightness"}
            return 202, {"accepted": True}
        if self.state == "rejected" and key == "configuration":
            return 503, {"error": "Command queue full"}
        if self.state in ("saving", "submitting") and key in ("configuration", IDENTITY):
            self.release.wait(15)
        if key == "configuration":
            if args.get("action") not in ("sleepy", "remote", "adjustments", "safety", "power", "calibration", "wifi"):
                return 400, {"error": "Unknown configuration action"}
            if args["action"] == "calibration" and not self.config["manufacturing_access"]:
                return 403, {"error": "Manufacturing access required"}
            self.configure(args)
            if args.get("action") == "calibration":
                d[BATTERY].update(battery_a=self.config["battery_a"], battery_b=self.config["battery_b"])
        elif key == "errors/clear":
            d["errors"].update(count=0, entries=[], new_since_boot=False)
        elif key == IDENTITY:
            if d[key]["locked"]:
                return 409, {"error": "Locked"}
            d[key].update({k: v for k, v in args.items() if k in d[key]}, locked=True)
        elif key == MOTOR + "/test":
            d[MOTOR].update(status="running", motor=args["motor"], duration_ms=int(args["duration_ms"]))
        elif key == MOTOR + "/save":
            for side in ("rh", "lh"):
                scale = float(args[side + "_scale"])
                d[MOTOR][side + "_scale"] = self.config[side + "_current_scale"] = scale
        elif key == "calibration/timing/save":
            for side in ("rh", "lh"):
                deleted = args.get(side + "_delete", "").split(",")
                name = side + "_timing"
                self.config[name] = [p for p in self.config[name] if args.get("clear_all") != "true"
                                     and str(round(p["voltage_v"]*10)) not in deleted]
        elif key == "manufacturing/test":
            if self.state == "initial":
                return 200, dict(detected=0, wake=0, active=0, ready=False, rail=False, positions=0, position=255)
            done = self.state == "passed"
            return 200, dict(detected=4095 if done else 31, wake=4094 if done else 14,
                             active=1, ready=True, rail=False, positions=127 if done else 7, position=2)
        elif key == OVERRIDE:
            d[key]["enabled"] = self.config["manufacturing_wifi_override"] = args["enabled"] == "true"
            return 200, d[key]
        elif key == SHIP:
            d[key].update(status="running")
        elif key == "remote/pair":
            d["remote"].update(pairing_attempt=d["remote"]["pairing_attempt"]+1,
                               pairing_state="waiting", remaining_ms=15000)
        elif key == "diagnostics/remote-module-installed":
            d["diagnostics"]["remote_module_installed"] = args["installed"] == "true"
        elif key in ("diagnostic-recorder/start", "diagnostic-recorder/stop"):
            active = key.endswith("start")
            d[REC].update(active=active, complete=not active, stopped=not active, id=1)
        elif key == "update/application":
            if self.state == "failure":
                return 400, "Synthetic upload failure"
            if self.state == "progress":
                self.release.wait(15)
            return 200, {"ok": True}
        elif key == "update/reboot":
            return 200, {"ok": True}
        elif key == "factory-reset":
            if args.get("confirmation") != "RESET" or args.get("mode") != d[key]["mode"]:
                return 400, {"error": "Invalid confirmation"}
            defaults = json.loads((FIXTURES / "responses.json").read_text())
            self.config.update(defaults["configuration"], rh_timing=[], lh_timing=[])
            d["errors"] = defaults["errors"]
            return 200, {"complete": True}
        elif key == "reboot":
            return 202, "Reboot requested."
        else:
            return 404, {"error": "Unknown POST /api/" + key}
        return 202, {"accepted": True}

    def respond(self, method, path, body=b""):
        get = method == "GET"
        if get and path == "/dev/components":
            html = self.assets.html("components").replace("/assets/app.js", "/dev/examples.js")
            return 200, html, "text/html"
        if get and path == "/dev/examples.js":
            source = self.assets.files["/assets/app.js"]
            examples = (FIXTURES / "components.js").read_text(encoding="utf8")
            # Exercise private renderers in their original closure without exporting a device API.
            head, marker, tail = source.rpartition("  loadPage();")
            if not marker:
                raise ValueError("Missing portal entry point")
            return 200, head + examples + tail, "application/javascript"
        if get and path in self.assets.files:
            return 200, self.assets.files[path], "text/css" if path.endswith(".css") else "application/javascript"
        if path == "/preview-label" and not get and self.config["shipment_mode"]:
            image = dict(parse_qsl(body.decode())).get("image", "")
            if re.fullmatch("data:image/png;base64,[a-zA-Z0-9+/=]+", image):
                html = ('<!doctype html><meta name="viewport" content="width=device-width,initial-scale=1">'
                        f'<img id="preview" alt="Synthetic label" src="{image}">')
                return 200, html, "text/html"
        key = path.removeprefix("/api/")
        if (path.startswith("/calibration/") or key in (MOTOR, BATTERY, IDENTITY, MOTOR+"/test",
                MOTOR+"/save", SHIP, OVERRIDE, "manufacturing/test", "/shipment-label")) and not self.config["manufacturing_access"]:
            return 403, {"error": "Manufacturing access required"}, "application/json"
        if path == "/shipment-label" and not self.config["shipment_mode"]:
            return 409, "Shipment finalization has not completed", "text/plain"
        if get and path in PATHS:
            return 200, self.assets.html(PATHS[path]), "text/html"
        if not path.startswith("/api/"):
            return 404, f"Unknown {method} {path}", "text/plain"
        self.calls[key] += 1
        try:
            code, result = self.read(key) if get else self.write(key, dict(parse_qsl(body.decode(), keep_blank_values=True)))
        except (KeyError, ValueError):
            return 400, "Invalid synthetic request", "text/plain"
        return code, result, ("application/json" if isinstance(result, dict) else
                              "text/csv" if key.startswith("diagnostic-recorder/") else "text/plain")


@contextmanager
def serve(preview, port=0):
    class Handler(BaseHTTPRequestHandler):
        def do_GET(self):
            if self.headers.get("Host") not in (f"127.0.0.1:{server.server_port}", f"localhost:{server.server_port}"):
                self.send_error(403, "Loopback preview only")
                return
            path = urlsplit(self.path).path
            body = self.rfile.read(int(self.headers.get("Content-Length", 0)))
            if path == "/api/update/application":
                body = b""
            code, result, mime = preview.respond(self.command, path, body)
            payload = (json.dumps(result) if isinstance(result, dict) else result).encode()
            self.send_response(code)
            self.send_header("Content-Type", mime + "; charset=utf-8")
            self.send_header("Content-Length", str(len(payload)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Security-Policy", "default-src 'self' 'unsafe-inline' data:; form-action 'self'; connect-src 'self'")
            if path in ("/api/export", "/api/diagnostic-recorder/download") and code == 200:
                self.send_header("Content-Disposition", "attachment")
            self.end_headers()
            try:
                self.wfile.write(payload)
            except (BrokenPipeError, ConnectionResetError, ConnectionAbortedError):
                pass  # The progress fixture can outlive its browser context.

        do_POST = do_GET

        def log_message(self, *args):
            pass

    with ThreadingHTTPServer(("127.0.0.1", port), Handler) as server:
        thread = Thread(target=server.serve_forever, args=(0.05,), daemon=True)
        thread.start()
        try:
            yield f"http://127.0.0.1:{server.server_port}"
        finally:
            preview.release.set()
            server.shutdown()
            thread.join()


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--case", choices=CASES, default="home@default")
    parser.add_argument("--port", type=int, default=8000)
    args = parser.parse_args()
    preview = Preview(args.case)
    with serve(preview, args.port) as base:
        print(base + URLS[preview.page] + ("#" + preview.state if preview.page == "components" else ""), flush=True)
        try:
            Event().wait()
        except KeyboardInterrupt:
            pass
