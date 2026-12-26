"""Offline rendering of production portal assets."""
from hashlib import sha256
from pathlib import Path
import re

from portal_bundle import bundle

ROOT = Path(__file__).resolve().parents[1]
FIXTURES = ROOT / "test/portal"
WIFI = ROOT / "src/services/wifi"


class Assets:
    def __init__(self, status):
        self.version = status["firmware"]
        assets = bundle(status["build_timestamp"])
        self.home = assets["INDEX_HTML"]
        self.page = assets["PAGE_HTML"]
        self.update = assets["FIRMWARE_HTML"]
        self.files = {
            "/assets/config.css": "".join(assets[key] for key in (
                "CONFIG_CSS", "CONFIG_POPUP_CSS", "CONFIG_TIMING_CSS", "PORTAL_PAGE_CSS")),
            "/assets/app.css": assets["APP_CSS"],
            "/assets/app.js": assets["APP_JS"],
            "/assets/shipment-label.js": assets["LABEL_JS"],
        }
        self.digest = sha256("\0".join([self.html("home"), self.html("template"),
                                       self.html("firmware"), *self.files.values()]).encode()).hexdigest()
        for value in self.files.values():
            self.checked(value)

    @staticmethod
    def checked(value):
        if re.search(r'__[A-Z_]+__|BUILD_TIMESTAMP', value):
            raise ValueError("Unresolved asset placeholder")
        return value

    def html(self, page):
        if page == "shipment-label":
            # Never submit the device bridge form to the workstation printer.
            return ('<!doctype html><meta name="viewport" content="width=device-width,initial-scale=1">'
                    '<form id="label-job" method="post" action="/preview-label">'
                    '<input type="hidden" name="image" id="image"></form>'
                    '<p id="unit" data-serial="000001" data-ssid="Preview" data-password="">Opening preview...</p>'
                    '<script src="/assets/shipment-label.js"></script>')
        template = {"home": self.home, "firmware": self.update}.get(page, self.page)
        return self.checked(template.replace("__PAGE__", page).replace("__FW__", self.version))
