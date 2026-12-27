import ast
import gzip
from pathlib import Path
import re
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
from portal_bundle import WEB, bundle, generate
from portal_assets import Assets


def decode(path):
    source = path.read_text(encoding="ascii")
    arrays = re.findall(r'const char (\w+)\[\] =\n(.*?)\n;', source, re.S)
    assets = {name: b"".join(ast.literal_eval("b" + line) for line in body.splitlines())
              for name, body in arrays}
    assets["APP_JS"] = gzip.decompress(assets["APP_JS"])
    return {name: data.decode() for name, data in assets.items()}


class BundleTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = shutil.copytree(WEB, Path(temp.name) / "web")
        self.target = Path(temp.name) / "build" / "assets.inc"

    def test_preview_matches_embedded(self):
        generate(self.target, "stamp", self.root)
        assets = decode(self.target)
        preview = Assets({"firmware": "dev", "build_timestamp": "stamp"})
        self.assertEqual(preview.home, assets["INDEX_HTML"])
        self.assertEqual(preview.page, assets["PAGE_HTML"])
        self.assertEqual(preview.update, assets["FIRMWARE_HTML"])
        self.assertEqual(preview.files, {
            "/assets/app.js": assets["APP_JS"],
            "/assets/app.css": assets["APP_CSS"],
            "/assets/shipment-label.js": assets["LABEL_JS"],
            "/assets/config.css": assets["CONFIG_CSS"] + assets["CONFIG_POPUP_CSS"]
            + assets["CONFIG_TIMING_CSS"] + assets["PORTAL_PAGE_CSS"],
        })
        for value in assets.values():
            self.assertNotIn("/preview-label", value)
            self.assertNotIn("/dev/components", value)
            self.assertNotIn("Component examples", value)
            self.assertNotIn("{{css/", value)
            self.assertNotIn("{{js/", value)

    def test_determinism_and_dependencies(self):
        generate(self.target, "stamp", self.root)
        original = self.target.read_bytes()
        modified = self.target.stat().st_mtime_ns
        (self.root / "js/audit.js").write_text("DEVELOPMENT_ONLY")
        generate(self.target, "stamp", self.root)
        self.assertEqual(self.target.stat().st_mtime_ns, modified)
        self.target.unlink()
        generate(self.target, "stamp", self.root)
        self.assertEqual(original, self.target.read_bytes())
        sample = '// \u2192 )JS" \\ " ??/ 123\n'
        (self.root / "js/update.js").write_bytes(sample.replace("\n", "\r\n").encode())
        generate(self.target, "stamp", self.root)
        self.assertIn(sample, decode(self.target)["FIRMWARE_HTML"])
        self.assertNotEqual(original, self.target.read_bytes())

    def test_invalid_inputs(self):
        path = self.root / "css/app.css"
        for value in (b"", b"x\0y"):
            path.write_bytes(value)
            with self.assertRaises(ValueError):
                bundle("stamp", self.root)
        path.unlink()
        with self.assertRaises(FileNotFoundError):
            generate(self.target, "stamp", self.root)
        (self.root / "index.html").write_text("{{../test/portal/audit.js}}")
        with self.assertRaisesRegex(ValueError, "Unknown inline"):
            bundle("stamp", self.root)
