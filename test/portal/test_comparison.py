from contextlib import nullcontext, redirect_stdout
from io import StringIO
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
import sys
import tempfile
import unittest

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
import portal_visual_test as visual
from portal_preview import Preview, serve


class ComparisonTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.run = Path(temp.name)
        self.refs = self.run / "references"
        self.refs.mkdir()
        self.current = self.run / "mobile.png"
        self.reference = self.refs / "mobile.png"
        self.image = Image.new("RGBA", (3, 2), "black")
        self.image.save(self.current)

    def compare(self):
        item = dict(image="mobile.png", settings={"font": "test"}, errors=[])
        visual.compare_image(self.run, item, self.refs)
        self.assertEqual(bool(item["errors"]), item["comparison"] != "identical")
        return item

    def test_unavailable(self):
        self.assertEqual(self.compare()["comparison"], "unreviewed")
        self.assertFalse(list(self.refs.iterdir()))
        self.image.save(self.reference)
        self.reference.with_suffix(".json").write_text("{}")
        self.assertEqual(self.compare()["comparison"], "unreviewed")

    def test_pixels_and_dimensions(self):
        self.image.save(self.reference)
        self.reference.with_suffix(".json").write_text('{"font":"test"}')
        original = self.reference.read_bytes()
        self.assertEqual(self.compare()["changed_pixels"], 0)
        self.image.putpixel((0, 0), (0, 1, 0, 255))
        self.image.save(self.current)
        result = self.compare()
        self.assertEqual(result["changed_pixels"], 1)
        with Image.open(self.run / result["diff"]) as diff:
            self.assertEqual(diff.getpixel((0, 0)), (255, 255, 255))
        Image.new("RGBA", (2, 3), "black").save(self.current)
        self.assertEqual(self.compare()["changed_pixels"], 4)
        self.assertEqual(self.reference.read_bytes(), original)

    def test_compare_exit_and_gallery(self):
        def capture(browser, run, item, preview):
            item.update(image=item["view"] + ".png", full_page=True, font="test", font_sample="test")
            self.image.save(run / item["image"])

        def execute():
            with patch.object(visual, "capture", capture), redirect_stdout(StringIO()):
                return visual.execute(["home@default"], self.run / "reports",
                                      lambda: nullcontext(SimpleNamespace(version="test")), compare=True, baselines=self.refs)

        self.assertEqual(execute(), 1)
        report = next((self.run / "reports").iterdir())
        self.assertIn("unreviewed", (report / "index.html").read_text(encoding="utf8"))
        for view in visual.VIEWS:
            self.image.save(self.refs / (view + ".png"))
            (self.refs / (view + ".json")).write_bytes((report / (view + ".json")).read_bytes())
        self.assertEqual(execute(), 0)
        self.image.putpixel((1, 1), (255, 0, 0, 255))
        self.assertEqual(execute(), 1)
        html = next(p for p in (self.run / "reports").glob("*/index.html")
                    if "different" in p.read_text(encoding="utf8"))
        for suffix in ("reference", "diff"):
            self.assertIn("mobile." + suffix + ".png", html.read_text(encoding="utf8"))

    def test_gallery_controls(self):
        with serve(Preview("components@default")) as base, visual.chromium() as browser:
            for name, (width, height) in visual.VIEWS.items():
                mobile = name == "mobile"
                page = browser.new_page(viewport=dict(width=width, height=height),
                                        has_touch=mobile, is_mobile=mobile)
                page.goto(base + "/dev/components")
                toggle = page.locator("[name=enabled]")
                if mobile:
                    page.locator(".toggle-row").first.tap()
                else:
                    toggle.press("Space")
                self.assertFalse(toggle.is_checked())
                self.assertTrue(page.locator("[name=locked]").is_disabled())
                page.locator("#position").press("ArrowRight")
                self.assertEqual(page.locator("[data-adjustment-output]").inner_text(), "+1 ms")
                page.locator("#more").press("Enter")
                self.assertTrue(page.locator("#options").is_visible())
                page.locator("[name=delay]").fill("30")
                self.assertTrue(page.locator("#range-error").is_hidden())
                page.close()
