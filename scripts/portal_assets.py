"""Adapter for the current firmware C++ raw literals."""
from hashlib import sha256
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
FIXTURES = ROOT / "test/portal"
WIFI = ROOT / "src/services/wifi"
CSS = ("CONFIG_CSS", "CONFIG_POPUP_CSS", "CONFIG_TIMING_CSS", "PORTAL_PAGE_CSS")


def literal(source, name, stamp):
    start = re.search(rf'const char {name}\[\](?: PROGMEM)?\s*=\s*', source)
    if not start:
        raise ValueError(f"Missing asset {name}")
    pos = start.end()
    chunks = []
    while True:
        match = re.compile(r'R"(\w*)\(').match(source, pos)
        if not match:
            raise ValueError(f"Expected raw string in {name}")
        end = ')' + match[1] + '"'
        stop = source.index(end, match.end())
        chunks.append(source[match.end():stop])
        pos = stop + len(end)
        if source.startswith(';', pos):
            break
        macro = re.compile(r'\s+BUILD_TIMESTAMP\s+').match(source, pos)
        if not macro:
            raise ValueError(f"Unknown literal boundary in {name}")
        chunks.append(stamp)
        pos = macro.end()
    value = ''.join(chunks)
    if not value.strip():
        raise ValueError(f"Empty asset {name}")
    return value


class Assets:
    def __init__(self, status):
        self.version = status["firmware"]
        source = "\n".join((WIFI / f"portal_{part}.cpp").read_text(encoding="utf8")
                           for part in ("assets", "script", "config_styles", "page_styles", "timing_styles"))
        update = (ROOT / "include/services/wifi/firmware_update_page.h").read_text(encoding="utf8")
        stamp = status["build_timestamp"]
        self.home = literal(source, "INDEX_HTML", stamp)
        self.page = literal(source, "PAGE_HTML", stamp)
        self.update = literal(update, "HTML", stamp)
        label = ""
        for file in ("qrcode", "shipment_label"):
            raw = (WIFI / (file + ".inc")).read_text(encoding="utf8").strip()
            label += literal("const char LABEL[] = " + raw + ";", "LABEL", stamp)
        self.files = {
            "/assets/config.css": "".join(literal(source, key, stamp) for key in CSS),
            "/assets/app.css": literal(source, "APP_CSS", stamp),
            "/assets/app.js": literal(source, "APP_JS", stamp),
            "/assets/shipment-label.js": label,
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
