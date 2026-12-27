"""Capture explicit cases only. Reports are immutable across invocations."""
import argparse
from hashlib import sha256
from contextlib import contextmanager
from datetime import datetime, timezone
from html import escape
from io import BytesIO
import json
import platform
import secrets
import subprocess
import sys
from zipfile import ZipFile

from portal_assets import FIXTURES, ROOT
from portal_preview import CASES, PAGES, URLS, Preview, serve

RUNS = ROOT / "artifacts/portal-visual"
VIEWS = {"mobile": (390, 844), "desktop": (1440, 900)}
SETUP = "python -m pip install -r test/portal/requirements.txt\npython -m playwright install chromium"


def bundle(status):
    buffer = BytesIO()
    board = dict(board_id=status["board_id"], chip=status["chip"], application={"path": "demo.bin"})
    with ZipFile(buffer, "w") as archive:
        archive.writestr("flash_manifest.json", json.dumps(dict(project="pop-up-controller-v10",
                         manifest_format=2, build_version="1.2.4", boards=[board])))
        archive.writestr("demo.bin", b"synthetic data only" * 8192)
    return dict(name="preview.zip", mimeType="application/zip", buffer=buffer.getvalue())


def prepare(page, preview, assertions):
    key, state = preview.page, preview.state
    loc = page.locator

    def ready(selector):
        loc(selector).first.wait_for()
        assertions.append(selector)

    def activate(selector, key="Enter"):
        control = loc(selector)
        control.focus()
        if not control.evaluate("e => document.activeElement === e"):
            raise ValueError(f"Cannot focus {selector}")
        control.press(key)
        assertions.append(f"{key} on {selector}")

    if state in ("unavailable", "recovery"):
        ready("#offline-title:text-is('Controller unavailable')")
        if state == "unavailable":
            return
        page.reload()
    if key not in ("firmware", "shipment-label"):
        ready(f'body[data-page="{key}"]')
    ready(PAGES[key][0])
    if key == "components" and state == "dialog":
        activate("#discard")
        ready("#discard-dialog[open]")
    if key == "configuration":
        if state in ("overview", "incomplete", "shipped", "initial", "testing", "passed"):
            activate("#production")
            ready('[aria-label="Production"]')
            if state in ("initial", "testing", "passed"):
                activate('a[href="/configuration?test"]')
                ready("#score:not(:empty)")
                if state == "passed":
                    ready("#finish")
        elif state == "manufacturing":
            ready("#production")
        elif loc("#production").count():
            raise ValueError("Customer production link")
    if key == "configuration-safety" and state in ("accepted", "saving", "rejected", "disconnected"):
        loc("#pop-up-timeout").fill("3142")
        if state == "disconnected":
            page.evaluate("window.dispatchEvent(new Event('offline'))")
        else:
            activate("#configuration-form button[type=submit]")
        ready("#feedback:has-text('" + dict(accepted="Accepted", saving="Saving", rejected="retry",
                                             disconnected="Disconnected")[state] + "')")
        page.evaluate("window.scrollTo(0,document.body.scrollHeight)")
    if state == "advanced":
        safety = key == "configuration-safety"
        activate("#stall-expand" if safety else "#advanced-toggle")
        activate("[data-stall-confirm]" if safety else "[data-advanced-confirm]")
        ready("#stall-fields:enabled" if safety else "#advanced-body")
    elif state == "factory-reset":
        activate("#factory-reset-open")
        ready("#factory-reset-confirmation:enabled")
    elif state == "disable":
        wifi = key.endswith("wifi")
        activate('[name="wifi_enabled"]' if wifi else "#stall-enabled", "Space")
        ready("#wifi-warning[open]" if wifi else "#stall-disable-warning[open]")
    elif state == "invalid":
        field = "#wifi-password" if key.endswith("wifi") else "#pop-up-timeout"
        loc(field).fill("1")
        ready(field + ":invalid")
    if key == "configuration-power":
        ready('#idle-countdown:not(:has-text("Checking"))')
        if state == "polling":
            first = loc("#idle-countdown").inner_text()
            page.wait_for_function("v=>document.querySelector('#idle-countdown').innerText !== v", arg=first)
    if state == "dependent":
        ready({"configuration-power": "#configuration-form:has(#two-stage-settings[hidden])",
               "configuration-adjustments": "#brightness-percent:disabled",
               "configuration-pop-up": "form:has([name=override_enabled]:checked) [name=max_queued_winks]:disabled"}[key])
    if key == "configuration-inputs":
        text = {"missing": "Receiver unavailable", "empty": "No remote paired",
                "pairing": "No remote paired"}.get(state, "Paired")
        ready(f'#remote-state:text-is("{text}")')
        if state == "pairing":
            activate("#pair-remote")
            activate("[data-pair-next]")
            ready("#pair-progress[open]")
    if key == "configuration-calibration":
        ready("#timing-chart .chart-point")
        role = state in ("manufacturing", "confirm", "completed", "shipment-pending", "shipment-complete")
        for selector in ("#manufacturing-wifi-override", "#calibration-procedures-title", "#shipment-finalization-open"):
            expected = role and not (state == "shipment-complete" and selector == "#shipment-finalization-open")
            if loc(selector).count() != int(role) or loc(selector).is_visible() != expected:
                raise ValueError(f"Wrong manufacturing access for {selector}")
        assertions.append("manufacturing" if role else "customer")
        if state in ("confirm", "completed"):
            activate("#shipment-finalization-open")
            ready("#shipment-finalization-dialog[open]")
            if state == "completed":
                with page.expect_download() as download:
                    activate("[data-shipment-confirm]")
                if download.value.failure() or "/api/export?" not in download.value.url:
                    raise ValueError("Missing synthetic shipment export")
                assertions.append("Synthetic export received")
                ready("#shipment-finalization-complete[open]")
        if state == "shipment-pending":
            activate("#shipment-finalization-open")
            activate("[data-shipment-confirm]")
            ready("#shipment-finalization-open:disabled")
        elif state == "shipment-complete":
            ready("#shipment-label-open")
        elif state == "timing-expanded":
            ready(".timing-data-row:nth-child(32)")
    if key == "calibration-battery-voltage" and state == "accepted":
        loc("#battery-cal-a").fill("1.02")
        activate("#battery-cal-save")
        ready("#battery-cal-save-notice:has-text('Check the reading')")
    if state == "samples":
        for i in range(3):
            loc("#battery-cal-reference").fill(str(12.2+i/10))
            activate("#battery-cal-capture")
            ready(f"#battery-cal-measurements tr:nth-child({i+1}) button")
    if key == "calibration-motor-current" and state != "default":
        loc("#motor-cal-resistance").fill("1")
        loc("#motor-cal-duration").fill("5000")
        activate("#motor-cal-rh-run")
        if state == "verified":
            for side in ("rh", "lh"):
                if side == "lh":
                    activate("#motor-cal-lh-run")
                ready(f"#motor-cal-{side}-state:has-text('Test complete')")
                loc(f"#motor-cal-{side}-voltage").fill("2.1")
            activate("#motor-cal-save")
            ready("#motor-cal-save-notice:has-text('values verified')")
        else:
            ready("#motor-cal-rh-progress" if state == "running" else '#motor-cal-rh-state:has-text("Synthetic test failure")')
    if key == "calibration-controller-identity":
        ready("#identity-form" if state in ("unlocked", "submitting") else "text=Provisioned and permanently locked")
        if state == "submitting":
            loc("#identity-product-serial").fill("123")
            loc("#identity-board-serial").fill("MOCK")
            activate("#identity-save")
            activate("[data-identity-confirm]")
            ready("#identity-notice:has-text('Submitting')")
    if key == "firmware" and state in ("selected", "progress", "failure"):
        loc("#bundle").set_input_files(bundle(preview.data["status"]))
        ready("#details")
        if state != "selected":
            page.once("dialog", lambda dialog: dialog.accept())
            activate("#install")
            ready("#progress" if state == "progress" else '#message:has-text("Synthetic upload failure")')
    if key == "errors":
        ready(".error-list" if state == "long" else "text=No errors this boot")
    if key == "diagnostic-recorder":
        ready('#rec-action:text-is("Stop recording")' if state == "recording" else '#rec-action:text-is("Start recording")')
    if key == "diagnostics" and state != "fault":
        if loc("text=New error reported this boot").count():
            raise ValueError("Unexpected diagnostic fault")
    if state == "large":
        ready(".statistics-page:has-text('4,294,967,295')")
    if state == "long" and key != "errors":
        ready("text=preview.12345678" if key == "home" else "text=PREVIEW-000000000042")
    if state == "fault":
        ready("text=New error reported this boot")
    if key == "shipment-label":
        page.wait_for_function("document.querySelector('#preview')?.naturalWidth > 0")
    if state == "shutdown":
        activate('[name="wifi_enabled"]', "Space")
        activate("#wifi-warning [data-dialog-confirm]")
        activate("#configuration-form button[type=submit]")
        ready("#feedback:has-text('off after reboot')")
    if state == "restart":
        activate("#reboot-open")
        activate("#reboot-dialog [data-dialog-confirm]")
        ready("#feedback:has-text('Restart expected')")
        page.evaluate("window.scrollTo(0,document.body.scrollHeight)")
    if state == "scrolled":
        loc('[name="remote_long_threshold_dbm"]').focus()
        page.evaluate("window.scrollTo(0,document.body.scrollHeight)")
    if state == "disconnected":
        ready("#notice:has-text('Disconnected')")
    elif loc("#offline-title, #notice:visible").count():
        raise ValueError("Unexpected error fallback")


def stabilize(page):
    page.evaluate("() => Promise.race([document.fonts.ready.then(()=>true), "
                  "new Promise((_,reject)=>setTimeout(()=>reject(Error('Font timeout')),3000))])")
    page.wait_for_function("""() => {
        const layout = Array.from(document.querySelectorAll('body *'), e =>
            [e.offsetWidth,e.offsetHeight,e.offsetLeft,e.offsetTop].join(',')).join('|');
        window.steady = window.previous === layout ? window.steady+1 : 0;
        window.previous = layout;
        return window.steady >= 3;
    }""")


def capture(browser, run, item, preview):
    view = item["view"]
    mobile = view == "mobile"
    errors = item["errors"]
    with serve(preview) as base, browser.new_context(
            viewport=dict(zip(("width", "height"), VIEWS[view])), is_mobile=mobile, has_touch=mobile,
            locale="en-US", timezone_id="UTC", reduced_motion="reduce", device_scale_factor=1,
            service_workers="block") as context:
        def guard(route):
            if route.request.url.startswith(base + "/"):
                route.continue_()
            else:
                errors.append("Blocked external request")
                route.abort()

        def response(r):
            if r.status < 400:
                return
            if (r.status == 503 and preview.state in ("unavailable", "recovery", "rejected")
                    and r.url == base + "/api/configuration"):
                return
            if r.status == 400 and preview.state == "failure" and r.url.startswith(base+"/api/update/application?"):
                return
            errors.append(f"{r.status} {r.url.split('?')[0]}")

        context.route("**/*", guard)
        context.route_web_socket("**/*", lambda ws: (errors.append("Blocked websocket"), ws.close()))
        context.on("response", response)
        def failed(r):
            # Chromium hands the navigation to the download checked in prepare().
            if (preview.state == "completed" and r.failure == "net::ERR_ABORTED"
                    and r.url.startswith(base + "/api/export?") and r.is_navigation_request()):
                return
            errors.append(f"{r.failure} {r.url.split('?')[0]}")

        context.on("requestfailed", failed)
        page = context.new_page()
        page.clock.set_fixed_time(datetime(2026, 1, 1, tzinfo=timezone.utc))
        page.set_default_timeout(5000)
        page.on("pageerror", lambda exc: errors.append(str(exc)))
        page.on("console", lambda msg: errors.append(msg.text) if msg.type == "error"
                and not msg.text.startswith("Failed to load resource:") else None)
        try:
            page.goto(base + URLS[preview.page] + ("#" + preview.state if preview.page == "components" else ""))
            prepare(page, preview, item["assertions"])
            page.locator('a[href^="mailto:"]').evaluate_all("""links => links.forEach(link => {
                if (link.textContent.includes('@')) link.textContent = 'support@example.invalid';
            })""")
            stabilize(page)
            item["font"] = page.evaluate("getComputedStyle(document.body).fontFamily")
            sample = page.evaluate("""() => {
                const ctx = document.createElement('canvas').getContext('2d');
                ctx.font = getComputedStyle(document.body).font;
                ctx.fillText('Firmware 0123456789 ms', 0, 30);
                return ctx.canvas.toDataURL();
            }""")
            item["font_sample"] = sha256(sample.encode()).hexdigest()
            scrolled = preview.state in ("scrolled", "restart") or (preview.page == "configuration-safety" and
                preview.state in ("accepted", "saving", "rejected", "disconnected"))
            item["full_page"] = not page.locator("dialog[open]").count() and not scrolled
            if item["full_page"]:
                page.evaluate("window.scrollTo({top:0,behavior:'instant'})")
            audit = page.evaluate((FIXTURES / "audit.js").read_text(encoding="utf-8-sig"))
            errors.extend(audit["errors"])
            item["warnings"].extend(audit["warnings"])
            item["assertions"].append("fonts, layout, clipping, names, focus, hit testing")
            stabilize(page)
        except Exception as exc:
            errors.append(str(exc))
        path = run / preview.page / preview.state / (view + ".png")
        path.parent.mkdir(exist_ok=True, parents=True)
        item.setdefault("full_page", not page.locator("dialog[open]").count())
        page.screenshot(path=path, full_page=item["full_page"], animations="disabled")
        if not path.stat().st_size:
            raise ValueError("Empty capture")
        item["image"] = path.relative_to(run).as_posix()


def now():
    return datetime.now(timezone.utc)


def git(*args):
    try:
        return subprocess.check_output(["git", *args], cwd=ROOT, text=True, stderr=subprocess.DEVNULL).strip()
    except (OSError, subprocess.CalledProcessError):
        return None


def compare_image(run, item, baselines):
    from PIL import Image, ImageChops

    current = run / item["image"]
    baseline = baselines / item["image"]
    item["comparison"] = "unreviewed"
    try:
        settings = json.loads(baseline.with_suffix(".json").read_text(encoding="utf8"))
        if settings != item["settings"]:
            item["errors"].append("Incompatible reference settings")
            return
        with Image.open(baseline) as source, Image.open(current) as capture_png:
            before, after = source.convert("RGBA"), capture_png.convert("RGBA")
    except (OSError, ValueError) as exc:
        item["errors"].append(f"Missing or invalid reference: {exc}")
        return
    ref = current.with_suffix(".reference.png")
    diff = current.with_suffix(".diff.png")
    before.save(ref)
    item.update(reference=ref.relative_to(run).as_posix(), diff=diff.relative_to(run).as_posix(),
                reference_size=before.size, current_size=after.size)
    common = (0, 0, min(before.width, after.width), min(before.height, after.height))
    channels = ImageChops.difference(before.crop(common), after.crop(common)).split()
    mask = channels[0]
    for channel in channels[1:]:
        mask = ImageChops.lighter(mask, channel)
    # Count the union outside the overlap, including pure black padding.
    changed = Image.new("L", tuple(map(max, before.size, after.size)))
    for image in (before, after):
        changed.paste(255, (0, 0, *image.size))
    changed.paste(mask.point(lambda v: 255 if v else 0), (0, 0))
    changed.convert("RGB").save(diff)
    count = changed.histogram()[255]
    item["changed_pixels"] = count
    item["comparison"] = "different" if count else "identical"
    if before.size != after.size:
        item["errors"].append(f"Dimensions changed from {before.size} to {after.size}")
    if count:
        item["errors"].append(f"{count} changed pixels")


def report(run, data):
    (run / "manifest.json").write_text(json.dumps(data, indent=2), encoding="utf8")
    html = ['<!doctype html><meta charset="utf-8"><title>Portal review</title>',
            '<style>body{font:16px system-ui;margin:2em}img{max-width:100%}pre{white-space:pre-wrap}</style>',
            '<h1>Automated portal checks</h1><p>Visual inspection is reported separately. No baseline approval.</p>',
            '<a href="manifest.json">Run manifest</a>']
    for row in data["results"]:
        status = "FAIL" if row["errors"] or not row["image"] else "PASS"
        html.append(f'<h2>{status} · {row["case"]} · {row["view"]} {row["size"]}</h2>')
        for field in ("assertions", "errors", "warnings"):
            html.append(f'<pre>{field}: {escape(chr(10).join(row[field]))}</pre>')
        if "comparison" in row:
            html.append(f'<p>Comparison {row["comparison"]}, changed pixels {row.get("changed_pixels", "unknown")}</p>')
            for field in ("reference", "diff"):
                if field in row:
                    html.append(f'<a href="{row[field]}">{field}<br><img src="{row[field]}"></a>')
        if row["image"]:
            html.append('<a href="{0}">Current at full resolution<br><img src="{0}"></a>'.format(row["image"]))
    (run / "index.html").write_text("\n".join(html), encoding="utf8")


@contextmanager
def chromium():
    from playwright.sync_api import sync_playwright
    with sync_playwright() as pw, pw.chromium.launch() as browser:
        yield browser


def execute(selection, root=RUNS, launch=chromium, compare=False, baselines=FIXTURES / "baselines"):
    run = root / (now().strftime("%Y%m%dT%H%M%S%f")[:-3] + "Z-" + secrets.token_hex(3))
    run.mkdir(parents=True, exist_ok=False)
    print(run / "index.html", flush=True)
    dirty = git("status", "--porcelain")
    results = [dict(case=case, view=view, size=f"{w}×{h}", assertions=[], warnings=[], errors=[], image=None)
               for case in selection for view, (w, h) in VIEWS.items()]
    data = dict(start=now().isoformat(), revision=git("rev-parse", "HEAD"),
                dirty=None if dirty is None else bool(dirty), platform=platform.platform(),
                selection=selection, results=results, browser=None, asset_digest=None)
    report(run, data)
    try:
        data["asset_digest"] = Preview("home@default").assets.digest
        with launch() as browser:
            data["browser"] = "Chromium " + browser.version
            for item in results:
                try:
                    preview = Preview(item["case"])
                    item["digest"] = preview.assets.digest
                    capture(browser, run, item, preview)
                    if not item["errors"]:
                        item["settings"] = {key: item[key] for key in
                                            ("case", "view", "size", "font", "font_sample", "full_page")}
                        item["settings"].update(browser=data["browser"], platform=data["platform"],
                                                locale="en-US", timezone="UTC", scale=1, motion="reduce")
                        (run / item["image"]).with_suffix(".json").write_text(
                            json.dumps(item["settings"], indent=2), encoding="utf8")
                        if compare:
                            compare_image(run, item, baselines)
                except Exception as exc:
                    item["errors"].append(str(exc))
                print(item["case"], item["view"], item["errors"], item["warnings"], flush=True)
                report(run, data)
    except Exception as exc:
        message = f"{exc}\nBrowser setup: {SETUP}"
        print(message, file=sys.stderr)
        for item in results:
            if not item["image"]:
                item["errors"].append(message)
    finally:
        data["end"] = now().isoformat()
        report(run, data)
        print(run / "index.html", flush=True)
    return int(any(row["errors"] or not row["image"] for row in results))


def main():
    parser = argparse.ArgumentParser()
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--list", action="store_true")
    group.add_argument("--case", action="append", choices=CASES, metavar="PAGE@STATE")
    parser.add_argument("--compare", action="store_true")
    args = parser.parse_args()
    if args.list and args.compare:
        parser.error("--compare requires --case")
    if args.list:
        print(*CASES, sep="\n")
        return 0
    return execute(list(dict.fromkeys(args.case)), compare=args.compare)


if __name__ == "__main__":
    sys.exit(main())
