"""Loopback-only checks for configuration writes and manufacturing access."""
from pathlib import Path
import sys
import unittest

from playwright.sync_api import expect, sync_playwright

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
from portal_preview import Preview, serve
from portal_assets import WIFI


class WorkflowTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.runtime = sync_playwright().start()
        cls.browser = cls.runtime.chromium.launch()

    @classmethod
    def tearDownClass(cls):
        cls.browser.close()
        cls.runtime.stop()

    def setUp(self):
        self.mock = Preview("configuration@overview")
        self.base = self.enterContext(serve(self.mock))
        self.page = self.browser.new_page()
        self.addCleanup(self.page.close)
        self.page.set_default_timeout(3000)
        self.page.route("**/*", lambda route: route.continue_()
                        if route.request.url.startswith(self.base + "/") else route.abort())

    def test_wink_queue(self):
        p = self.page
        p.goto(self.base + "/configuration-pop-up")
        toggle = p.locator("[name=wink_queue_enabled]")
        limit = p.locator("[name=max_queued_winks]")
        save = p.get_by_role("button", name="Save configuration")
        expect(toggle).to_be_checked()
        expect(limit).to_have_value("2")
        for value in ("-1", "2.5", "6", ""):
            limit.fill(value)
            self.assertFalse(limit.evaluate("el => el.checkValidity()"))
        limit.fill("5")
        toggle.uncheck()
        expect(limit).to_be_disabled()
        save.click()
        expect(p.get_by_text("Accepted", exact=False)).to_be_visible()
        p.reload()
        expect(toggle).not_to_be_checked()
        expect(limit).to_have_value("5")
        toggle.check()
        limit.fill("0")
        save.click()
        expect(p.get_by_text("Accepted", exact=False)).to_be_visible()
        p.reload()
        expect(toggle).to_be_checked()
        expect(limit).to_have_value("0")

    def test_led_preview(self):
        p = self.page
        endpoint = self.base + "/api/led/preview"
        previews = []
        p.on("request", lambda r: previews.append(r.post_data) if r.url == endpoint else None)
        with p.expect_response(endpoint):
            p.goto(self.base + "/configuration-adjustments")
        slider = p.locator("#brightness-percent")
        initial = slider.input_value()
        self.assertEqual(previews, ["brightness_percent=" + initial])
        with p.expect_response(lambda r: r.url == endpoint and r.request.post_data == "brightness_percent=0"):
            slider.evaluate("""s => {
                for (let i = 100; i >= 0; --i) {
                    s.value = i;
                    s.dispatchEvent(new Event('input'));
                }
            }""")
        self.assertLessEqual(len(previews), 3)
        with p.expect_response(endpoint):
            p.locator("[name=source]").select_option("pot")
        self.assertEqual(previews[-1], "source=pot")
        count = len(previews)
        for _ in range(2):
            with p.expect_response(self.base + "/api/pots"):
                pass
        self.assertEqual(len(previews), count)
        self.assertEqual(self.mock.config["illumination_brightness_percent"], int(initial))

    def test_forms(self):
        p = self.page
        writes = []
        save = p.locator("#configuration-form button[type=submit]")
        status = p.locator("#feedback")

        def intercept(route):
            if route.request.method == "GET":
                return route.continue_()
            writes.append(route)

        p.route(self.base + "/api/configuration", intercept)
        for area, selector in (("safety", "#pop-up-timeout"), ("power", "#long-threshold"),
                               ("pop-up", "[name=lh_offset_ms]"), ("adjustments", "#brightness-percent"),
                               ("inputs", "#configuration-form select"), ("wifi", "#wifi-password")):
            with self.subTest(area=area):
                writes.clear()
                p.goto(self.base + "/configuration-" + area)
                field = p.locator(selector).first
                expect(save).to_be_disabled()
                original = field.input_value()
                if area == "safety":
                    field.fill(original + ".0")
                    expect(save).to_be_disabled()
                if area == "wifi":
                    field.fill("synthetic")
                elif area == "inputs":
                    field.select_option(index=0 if field.evaluate("e=>e.selectedIndex") else 1)
                else:
                    field.press("ArrowUp")
                changed = field.input_value()
                expect(save).to_be_enabled()

                def set_value(value):
                    field.evaluate("""(e,v)=>{
                        e.value=v;
                        for(const type of ["input","change"]) e.dispatchEvent(new Event(type,{bubbles:true}));
                    }""", value)

                set_value(original)
                expect(save).to_be_disabled()
                set_value(changed)
                save.click()
                expect(status).to_contain_text("Saving")
                p.evaluate("document.querySelector('#configuration-form').requestSubmit()")
                expect(save).to_be_disabled()
                set_value(original)
                writes[0].fulfill(status=202, json={"accepted": True})
                expect(status).to_contain_text("newer edits")
                expect(field).to_have_value(original)
                save.click()
                expect(status).to_contain_text("Saving")
                writes[1].fulfill(status=503)
                expect(status).to_contain_text("retry")
                expect(field).to_have_value(original)
                save.click()
                expect(status).to_contain_text("Saving")
                writes[2].abort()
                expect(status).to_contain_text("Disconnected")
                expect(save).to_be_disabled()
                p.evaluate("window.dispatchEvent(new Event('online'))")
                expect(status).to_contain_text("Connected")
                expect(field).to_have_value(original)
                self.assertEqual(len(writes), 3)
                save.click()
                expect(status).to_contain_text("Saving")
                writes[3].fulfill(status=202, json={"accepted": True})
                expect(status).to_contain_text("Accepted")
                expect(save).to_be_disabled()

    def test_pre_shipment(self):
        p = self.page
        endpoint = self.base + "/api/manufacturing/test"
        self.mock.config.update(rh_current_scale=1.0, rh_current_offset_a=0.25, lh_current_scale=0.99)
        p.goto(self.base + "/configuration?production")
        with p.expect_request(endpoint) as first:
            p.get_by_text("Pre-shipment test").click()
        self.assertEqual(first.value.post_data, "restart=1")
        expect(p.locator("#c2")).to_have_text("Check")
        expect(p.locator("#c3")).to_have_text("Pass")
        expect(p.locator("#w4")).to_have_text("Retry")
        expect(p.locator("#d5")).to_have_text("?")
        expect(p.locator("#finish")).to_be_hidden()
        self.mock.state = "passed"
        self.mock.config["rh_current_scale"] = 1.01
        with p.expect_request(lambda r: r.url == endpoint and r.post_data == "restart=1"):
            p.locator("#restart").click()
        expect(p.locator("#score")).to_have_text("All 34 checks passed")
        expect(p.locator("#finish")).to_be_visible()
        self.mock.config["manufacturing_access"] = False
        expect(p).to_have_url(self.base + "/configuration")
        self.assertEqual(self.mock.calls["manufacturing/wifi-override"], 0)

    def test_overview(self):
        p = self.page
        url = self.base + "/configuration?production"
        self.mock.data["shipment-finalization"]["status"] = "failed"
        p.goto(url)
        expect(p.locator("[aria-label=Production]")).to_contain_text("Failed")
        expect(p.locator("[aria-label=Production]")).to_contain_text("locked")
        p.get_by_text("Finalization").click()
        expect(p.locator("#shipment-finalization-open")).to_be_in_viewport()
        self.mock.config["manufacturing_access"] = False
        p.locator("#shipment-finalization-open").click()
        p.locator("[data-shipment-confirm]").click()
        expect(p).to_have_url(self.base + "/configuration")
        p.goto(url)
        expect(p.locator("#factory-reset-open")).to_be_visible()
        expect(p.locator("#production, [aria-label=Production]")).to_have_count(0)
        self.mock.config["manufacturing_access"] = True
        p.reload()
        expect(p.locator("[aria-label=Production]")).to_be_visible()
        self.mock.config["manufacturing_access"] = False
        p.evaluate("document.dispatchEvent(new Event('visibilitychange'))")
        expect(p).to_have_url(self.base + "/configuration")

    def test_evidence_and_pending_shipment(self):
        p = self.page
        self.mock.state = "shipment-pending"
        self.mock.config.pop("battery_calibrated")
        self.mock.data["diagnostics"]["remote_module_installed"] = False
        p.goto(self.base + "/configuration?production")
        expect(p.get_by_text("Battery voltage")).to_contain_text("Unavailable")
        expect(p.get_by_text("Remote")).to_contain_text("Not applicable")
        p.get_by_text("Finalization").click()
        p.locator("#shipment-finalization-open").click()
        self.assertEqual(self.mock.data["shipment-finalization"]["status"], "idle")
        with p.expect_response(self.base + "/api/shipment-finalization") as response:
            p.locator("[data-shipment-confirm]").click()
        self.assertEqual(response.value.status, 202)
        expect(p.locator("#shipment-finalization-open")).to_be_disabled()
        expect(p.locator("#shipment-label-open")).to_be_hidden()
        self.assertEqual(self.mock.data["shipment-finalization"]["status"], "running")

    def test_guards(self):
        server = (WIFI / "portal_server.cpp").read_text(encoding="utf8")
        self.mock.config["manufacturing_access"] = False
        for path in ("calibration/battery-voltage", "calibration/motor-current",
                     "calibration/controller-identity", "shipment-label"):
            self.assertEqual(self.mock.respond("GET", "/" + path)[0], 403)
        for path in ("calibration/controller-identity", "calibration/motor-current/test",
                     "calibration/motor-current/save", "shipment-finalization",
                     "manufacturing/wifi-override", "configuration"):
            handler = server.split(f's_http.on("/api/{path}", HTTP_POST, ')[1].split(");")[0]
            body = server.split("void " + handler + "()")[-1].split("\n    }")[0]
            self.assertIn("!has_manufacturing_access()", body)
            self.assertIn("send(403", body)
            self.assertEqual(self.mock.respond("POST", "/api/" + path, b"action=calibration")[0], 403)
