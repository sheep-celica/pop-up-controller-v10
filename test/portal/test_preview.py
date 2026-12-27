from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
import json
from pathlib import Path
import re
import socket
import sys
import tempfile
import unittest
from unittest.mock import patch
from urllib.error import HTTPError
from urllib.request import build_opener, ProxyHandler

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
from portal_assets import Assets, FIXTURES, WIFI
from portal_bundle import WEB
from portal_preview import CASES, PATHS, PAGES, Preview, serve
import portal_visual_test as visual


class PreviewTests(unittest.TestCase):
    def setUp(self):
        self.server = (WIFI / "portal_server.cpp").read_text(encoding="utf8")
        self.preview = Preview("configuration-calibration@manufacturing")

    def test_inventory(self):
        ids = re.findall(r'"([\w-]+)"', self.server.split("char* pages[] = {")[1].split("}")[0])
        paths = {"/" + name for name in ids}
        paths.update(re.findall(r's_http.on\("(/calibration/[^"]+)"', self.server))
        self.assertEqual(set(PATHS), paths | {"/dev/components", "/", "/firmware", "/shipment-label"})
        self.assertEqual(len(CASES), len(set(CASES)))
        for page in PAGES:
            self.assertIn(page + "@default", CASES)
            self.assertTrue(PAGES[page][0])
            html = self.preview.assets.html(page)
            if page == "shipment-label":
                self.assertNotIn("17321", html)
                continue
            if page != "firmware":
                self.assertIn(f'data-page="{page}"', html)
            self.assertLess(html.index("config.css"), html.index("app.css"))
            for url in re.findall(r'(?:href|src)="(/assets/[^"]+)"', html):
                path, stamp = url.split("?v=")
                self.assertEqual(stamp, self.preview.data["status"]["build_timestamp"])
                self.assertIn(path, self.preview.assets.files)
        self.assertIn("1.2.3", self.preview.assets.html("home"))
        self.assertEqual(self.preview.assets.files["/assets/config.css"], "".join(
            (WEB / "css" / name).read_text(encoding="utf8")
            for name in ("config.css", "popup.css", "timing.css", "page.css")))

    def test_asset_handlers(self):
        routes = re.findall(r's_http.on\("(/assets/[^"]+)", HTTP_GET, (.*?)\}\);', self.server, re.S)
        expected = {
            "/assets/app.css": ["APP_CSS"],
            "/assets/config.css": ["CONFIG_CSS", "CONFIG_POPUP_CSS", "CONFIG_TIMING_CSS", "PORTAL_PAGE_CSS"],
            "/assets/app.js": ["APP_JS", "APP_JS_SIZE"],
            "/assets/shipment-label.js": ["LABEL_JS"],
        }
        self.assertCountEqual([path for path, _ in routes], expected)
        for path, handler in routes:
            self.assertEqual(re.findall(r"portal_assets::(\w+)", handler), expected[path])
            status, body, mime = self.preview.respond("GET", path)
            self.assertEqual(status, 200)
            self.assertEqual(body, self.preview.assets.files[path])
            self.assertIn(mime, handler)

    def test_label_result_viewport(self):
        preview = Preview("shipment-label@default")
        status, html, mime = preview.respond("POST", "/preview-label", b"image=data:image/png;base64,AAAA")
        self.assertEqual((status, mime), (200, "text/html"))
        self.assertIn("width=device-width", html)
        self.assertIn('alt="Synthetic label"', html)

    def test_contracts(self):
        d = self.preview.data
        registered = set(re.findall(r's_http.on\("/api/([^"]+)", HTTP_GET', self.server))
        self.assertEqual(registered, set(d) | {"export", "diagnostic-recorder/events", "diagnostic-recorder/download"})
        for api, value in d.items():
            if api == "factory-reset":
                self.assertEqual(value["mode"], "shipment")
                continue
            function = {"diagnostic-recorder/status": "recorder_status", "remote": "send_remote_status",
                        "shipment-finalization": "send_shipment_finalization_status",
                        "calibration/battery-voltage": "send_battery_voltage_calibration",
                        "calibration/motor-current": "send_motor_current_calibration",
                        "calibration/controller-identity": "send_controller_identity"}.get(
                            api, "send_" + api.replace("-", "_").replace("/", "_"))
            body = self.server.split("void " + function + "(")[1].split("\n    }")[0]
            fields = set(re.findall(r'\\"(\w+)\\":', body)) - {"error", "presses"}
            if api == "configuration":
                fields -= {"voltage_v", "samples", "down_time_ms"}
                for side in ("rh_timing", "lh_timing"):
                    fields.add(side)
                    for point in value[side]:
                        self.assertEqual(set(point), {"voltage_v", "samples", "down_time_ms"})
                        self.assertTrue(11 <= point["voltage_v"] <= 15 and point["down_time_ms"] > 0)
                self.assertEqual(len(value["remote_actions"]), 4)
            if api == "errors":
                fields -= set(Preview("errors@long").data["errors"]["entries"][0])
            self.assertEqual(set(value), fields, api)
            for field in re.findall(r'\\"(\w+)\\":.*?bool_json', body):
                self.assertIsInstance(value[field], bool, field)
            for field in re.findall(r'\\"(\w+)\\":.*?json_string', body):
                if field in value:
                    self.assertIsInstance(value[field], str, field)
        for case in CASES:
            variant = Preview(case)
            for api, value in d.items():
                self.assertEqual(variant.data[api].keys(), value.keys(), case)
                for field in value:
                    self.assertIs(type(variant.data[api][field]), type(value[field]), (case, field))

    def test_bad_assets(self):
        with self.assertRaises(ValueError):
            Assets.checked("__UNRESOLVED__")

    def test_loopback_and_shutdown(self):
        client = build_opener(ProxyHandler({}))
        with serve(self.preview) as base:
            self.assertTrue(base.startswith("http://127.0.0.1:"))
            with self.assertRaises(HTTPError) as error:
                client.open(base + "/api/not-real")
            self.assertIn(b"Unknown GET", error.exception.read())
            error.exception.close()
            with client.open(base + "/api/configuration", b"action=safety&timeout_ms=3200") as r:
                self.assertEqual(json.load(r), {"accepted": True})
            with client.open(base + "/api/configuration") as r:
                self.assertEqual(json.load(r)["pop_up_timeout_ms"], 3200)
        with self.assertRaises(OSError):
            socket.create_connection(("127.0.0.1", int(base.rsplit(":", 1)[1])), timeout=.25)
        self.assertEqual(Preview("home@default").config["pop_up_timeout_ms"], 2500)

    def test_transitions(self):
        p = Preview("configuration-safety@recovery")
        for code in (503, 200):
            self.assertEqual(p.respond("GET", "/api/configuration")[0], code)
        self.assertEqual(p.respond("GET", "/calibration/motor-current")[0], 403)
        self.assertEqual(p.respond("POST", "/api/unregistered")[0], 404)
        self.assertEqual(p.respond("POST", "/api/factory-reset")[0], 400)
        p.respond("POST", "/api/remote/pair")
        self.assertEqual(p.respond("GET", "/api/remote")[1]["pairing_state"], "success")
        for action in ("start", "stop"):
            p.respond("POST", "/api/diagnostic-recorder/" + action)
            self.assertEqual(p.respond("GET", "/api/diagnostic-recorder/status")[1]["active"], action == "start")
        p = self.preview
        p.respond("POST", "/api/manufacturing/wifi-override", b"enabled=true")
        self.assertTrue(p.config["manufacturing_wifi_override"])
        p.respond("POST", "/api/calibration/timing/save", b"rh_delete=118")
        self.assertEqual(len(p.config["rh_timing"]), 2)
        p.respond("POST", "/api/shipment-finalization")
        self.assertEqual(p.respond("GET", "/api/shipment-finalization")[1]["status"], "succeeded")

    def test_cli(self):
        with redirect_stderr(StringIO()), redirect_stdout(StringIO()), patch.object(visual, "execute") as execute:
            for args in ([], ["--case", ""], ["--case", "home"], ["--case", "home@typo"]):
                with patch.object(sys, "argv", ["test", *args]), self.assertRaises(SystemExit):
                    visual.main()
            with patch.object(sys, "argv", ["test", "--list"]):
                visual.main()
            execute.assert_not_called()
            with patch.object(sys, "argv", ["test", "--case", CASES[0], "--case", CASES[0]]):
                visual.main()
            execute.assert_called_once_with([CASES[0]], compare=False)

    def test_failure_reports(self):
        def fail():
            raise RuntimeError("simulated launch failure")

        with tempfile.TemporaryDirectory() as tmp, redirect_stdout(StringIO()), redirect_stderr(StringIO()):
            root = Path(tmp)
            for _ in range(2):
                self.assertEqual(visual.execute(["home@default"], root, fail), 1)
            self.assertEqual(len(list(root.iterdir())), 2)
            for report in root.iterdir():
                data = json.loads((report / "manifest.json").read_text(encoding="utf8"))
                self.assertEqual(len(data["results"]), 2)
                html = (report / "index.html").read_text(encoding="utf8")
                self.assertIn("simulated launch failure", html)
                self.assertIn("python -m playwright install chromium", html)

    def test_layout_failures(self):
        from playwright.sync_api import sync_playwright
        with sync_playwright() as pw, pw.chromium.launch() as browser:
            page = browser.new_page(viewport={"width": 390, "height": 844}, is_mobile=True, has_touch=True)
            page.set_content("""<!doctype html><meta name="viewport" content="width=device-width,initial-scale=1">
                <div style="width:700px">Overflow</div><input id="dup"><input id="dup">
                <div style="width:10px;overflow:hidden">Clipped</div>
                <button style="pointer-events:none">Hidden</button>""")
            errors = page.evaluate((FIXTURES / "audit.js").read_text(encoding="utf-8-sig"))["errors"]
            for check in ("Duplicate ID", "Page overflow", "Clipped", "Unnamed", "Obscured"):
                self.assertIn(check, str(errors))


if __name__ == "__main__":
    unittest.main()
