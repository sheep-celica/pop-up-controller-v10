# Reviewing the Wi-Fi portal offline

Run from the repository root in PowerShell. Use Python 3.14 in an isolated environment outside the checkout. The preview and case list need only Python. Install the browser once for captures and portal tests.

```powershell
py -3.14 -m venv "$env:LOCALAPPDATA\popup-portal-venv"
& "$env:LOCALAPPDATA\popup-portal-venv\Scripts\Activate.ps1"
python -m pip install -r test/portal/requirements.txt
python -m playwright install chromium
python -m unittest discover -s test/portal
python scripts/check_markdown_links.py
```

## Manual preview

```powershell
python scripts/portal_preview.py
python scripts/portal_preview.py --port 0 --case configuration-calibration@manufacturing
```

Run one command at a time. Open the printed address (default http://127.0.0.1:8000/). Port 0 selects a free loopback port. Ctrl+C shuts down the server and discards changes. The case selects initial API data and the starting URL. Perform interactions manually, such as opening Safety settings and choosing Continue. The capture runner performs those steps automatically. Use only synthetic inputs. Never provide a controller address, real firmware, passwords, production exports or logs.

The preview uses the same bundle as firmware with synthetic build metadata. See [editing and rebuilding assets](#editing-and-rebuilding-assets).

The [preview](../../scripts/portal_preview.py) simulates polling and writes in memory. Role comes from the fixture. The device unlock mechanism is excluded. The capture runner restricts requests to its own server, blocks service workers and WebSockets and resets browser and server state for each view. Firmware upload uses an in-memory ZIP of dummy bytes. Reboot, shipment, recorder and export responses simulate browser feedback only. They cannot establish persistence, physical measurements, factory eligibility, complete export fidelity or successful device operations.

## Targeted captures

Follow the [design system](design-system.md). Select only the affected gallery section and production consumers. The preview-only cases are `components@default` for settings, `components@feedback` for data and actions and `components@dialog` for the open confirmation.

```powershell
python scripts/portal_visual_test.py --list
python scripts/portal_visual_test.py --case configuration-safety@default --case configuration-safety@advanced
python scripts/portal_visual_test.py --case configuration-calibration@customer --case configuration-calibration@manufacturing
```

Each selection requires a registered page and state. Duplicate selections run once. Trace changed markup, shared selectors, data and navigation to visible consumers. Record the reason for selecting them in your review. Use only relevant states, including an open dialog or a customer absence check when appropriate. For invisible infrastructure changes prefer route and fixture tests. Use matching earlier evidence for comparisons when useful.

Chromium runs at 390×844 with mobile touch and 1440×900 with desktop input, scale 1, en-US, UTC and reduced motion. Keep the same platform, installed system fonts and pinned browser for comparisons. Normal screenshots cover the full document. Open dialogs use the viewport and only their active controls are audited. Use viewport capture for future sticky or scrolled cases too. The audit allows internal timing-table scrolling, native input scrolling and label hits on associated controls. Document any additional exception narrowly.

The runner waits for page and state content, fonts and stable geometry. It checks request and script failures, overflow, clipped content, accessible labels, focus and control hit points. Selected interactions use keyboard activation. Targets below 44×44 CSS pixels including labels produce warnings. These checks are heuristics. Inspect both full-resolution images down to the last action. Check wrapping, contrast, units, focus, touch area, alignment, spacing, role visibility and placement. Fix regressions and repeat affected cases. Never auto-approve a baseline.

The absolute gallery path prints before and after each run. Open `index.html` directly under `artifacts/portal-visual/<UTC timestamp>-<suffix>/`. Keep the directory together. The static gallery links to the PNGs and `manifest.json`, including revision, working tree status, asset hashes, environment and per-view results. Failed or missing captures return a nonzero exit code. Prior runs and failure evidence are retained. Report the exact gallery path, actual images reviewed, findings and verification gaps separately from the automated result.

## Comparing reviewed images

Run `python scripts/portal_visual_test.py --case components@default --compare` after installing the pinned requirements, including Pillow. Both views are required. The runner fixes the browser date to 2026-01-01 UTC, stops the polling example after its first change, substitutes synthetic email text and disables animations during capture. It checks duplicate IDs and respects disabled fieldsets.

Ordinary successful captures write a settings JSON beside each PNG. After explicit owner approval of **one reviewed image**, manually copy that PNG and its same-stem JSON from the run into `test/portal/baselines/<page>/<state>/`, retaining the names (for example `mobile.png` and `mobile.json`). Create the directory if needed. Review and commit only that pair. Each replacement requires fresh owner approval. Routine runs only read this directory.

Matching requires the same case, viewport, capture mode, OS, Chromium version, scale, locale, time zone, motion preference, CSS font stack and rendered font sample. Keep installed fonts consistent. Missing, unreadable or incompatible references are unreviewed and fail comparison mode. The report retains the current image and, for compatible references, a copy of the reference and a black and white diff. White marks any changed RGBA pixel with zero tolerance, including pixels in only one image when dimensions differ. Images align at the top left. Any difference fails. Ordinary captures need no references.

## Page and request inventory

Each page supports `@default`. The ID is the URL without its leading slash except for home (`/`) and the three calibration subpages (`/calibration/<suffix>`). Firmware and shipment-label use route IDs because their standalone documents have no body page ID. API names below omit `/api/`. Reads include polling. Writes use POST. The [fixture JSON](../../test/portal/responses.json) lists the response fields by endpoint, including optional board features. [Tests](../../test/portal/test_preview.py) compare the fields with server handlers and check case types. Extend these alongside the readiness and interaction rules in [the runner](../../scripts/portal_visual_test.py).

| Page ID | Reads and required data | Writes | Ready evidence |
|---|---|---|---|
| home | Embedded firmware version | None | Firmware badge |
| configuration | factory-reset mode on demand | factory-reset | Reset opener |
| manufacturing | manufacturing identity, export download | None | Export button |
| configuration-pop-up | configuration wink queue, position, offsets, delays, source and pots | configuration | Advanced toggle |
| configuration-adjustments | configuration brightness, source and pots | configuration, led/preview | Brightness slider |
| configuration-inputs | configuration actions, remote connection, ID and pairing state | configuration, remote/pair | Receiver state |
| configuration-safety | configuration permissions, timeout, stall current and durations | configuration | Stall disclosure |
| configuration-power | configuration idle and radio settings, status idle_remaining_s | configuration, reboot | Sleep total and countdown |
| configuration-wifi | configuration SSID, unique_id and optional enabled flag | configuration | Password reveal |
| configuration-calibration | configuration voltage, coefficients, timing arrays, manufacturing_access, override and shipment_mode, shipment-finalization status and export | calibration/timing/save, manufacturing/wifi-override, shipment-finalization | Chart points and role-specific controls |
| calibration-battery-voltage | calibration/battery-voltage raw and corrected volts, A and B | configuration | Capture button |
| calibration-motor-current | calibration/motor-current motor, revision, status, currents and reason during test, diagnostics on fault | calibration/motor-current/test and /save | RH run button |
| calibration-controller-identity | calibration/controller-identity lock and production fields | calibration/controller-identity | Lock message or editable form |
| diagnostics | diagnostics sensors, connections, faults, runtime and errors, export | diagnostics/remote-module-installed | Module switch |
| diagnostic-recorder | diagnostic-recorder/status flags, counts and milliseconds, events and download CSV | diagnostic-recorder/start and /stop | Enabled start or stop action |
| errors | errors boot counts and entries in ms, mV and tenths of °C | errors/clear | Empty message or error list |
| statistics | statistics runtime seconds, move milliseconds and counters | None | Input counters |
| firmware | status board ID, chip, board name and firmware | update/application, update/reboot | Enabled ZIP selector |
| shipment-label | Synthetic unit attributes and label script | Local preview form only | Decoded label image |

Timing tables are already visible in this firmware. The timing-expanded fixture supplies more rows. Safety provides shared delayed, unavailable and recovery cases. Recovery reloads after the expected outage. The progress fixture holds the upload response while the UI displays progress.

## Editing and rebuilding assets

Edit UTF-8 files in [web](../../web). Restart the preview after changes. The [bundle generator](../../scripts/portal_bundle.py) uses the Python standard library. Its SOURCES lists production files in concatenation order. HTML expands only listed INLINE paths such as `{{js/update.js}}` in place. Line endings normalize to LF. Shared badge and form styles live in app.css. The firmware generator gzip-compresses app.js and serves it with Content-Encoding gzip and an explicit byte length. Preview serves the same decoded script. No minification or browser tools run during the build.

Install [PlatformIO](../firmware/build-and-flash.md) and run from the checkout root in PowerShell. Use Rev E to exercise Wi-Fi on a 4 MB board. The default Rev C disables Wi-Fi.

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e pop-up-controller-v10-rev-e -t clean
& $pio run -e pop-up-controller-v10-rev-e
```

The [pre-build hook](../../scripts/pio_build_info.py) reads all listed inputs before compilation and replaces `.pio/build/<environment>/generated/portal_assets.inc` only when content changes. Leave this generated file out of version control. Only [portal_assets.cpp](../../src/services/wifi/portal_assets.cpp) includes it. SCons tracks that dependency. Native tests skip generation. The timestamp normally changes on each build. To compare incremental builds set `$env:POP_UP_BUILD_TIMESTAMP='2026-01-01T00:00:00Z'` in a temporary PowerShell session for both builds. Close that session afterwards to avoid reusing cache keys.

### Response contract

- Home and shared pages substitute trusted firmware version and registered page IDs directly for `__FW__` and `__PAGE__` where present. The build timestamp fills versioned asset URLs. HTML uses UTF-8 and no-store.
- Config, pop-up, timing and page CSS form /assets/config.css in that order. /assets/app.css follows, then template inline styles where present. /assets/app.js retains its single function scope and runs at the end of the body. Firmware uses its own inline update script. CSS and app JavaScript use text/css and application/javascript with UTF-8. A matching v query permits immutable public caching for one year. Other versions use no-cache.
- /assets/shipment-label.js joins the licensed QR library and label closure in that order and retains application/javascript without explicit cache headers. The server still constructs the protected form dynamically. Only the preview substitutes a synthetic local form and displays its decoded PNG. The image-only result has a mobile viewport and the audit accepts a loaded synthetic label without body text.
- The generator encodes non-ASCII UTF-8 bytes, quotes, question marks, backslashes and controls as fixed-width octal escapes in C++ strings. NUL, missing and blank inputs fail the build. Fixtures and browser code stay outside the production manifest.

### Migration measurements

Response body bytes with synthetic version 1.2.3 and the fixed timestamp above, excluding headers. Only CSS rule line breaks changed, including inline styles.

| Response | Before | After |
|---|---:|---:|
| / | 3471 | 3485 |
| /configuration | 6862 | 6932 |
| /firmware | 9042 | 9042 |
| /assets/config.css | 45981 | 46448 |
| /assets/app.css | 5583 | 5657 |
| /assets/app.js | 124606 | 124606 |
| /assets/shipment-label.js | 23481 | 23481 |

Rev E clean builds increased flash from 1,296,237 to 1,296,861 bytes (+624 for 625 added line breaks with alignment). Static RAM stayed at 70,260 bytes. firmware.bin grew from 1,302,944 to 1,303,568 bytes, leaving **7,152 bytes** in either [0x140000 OTA slot](../../partitions/popup_controller_4MB.csv). Check the actual binary before adding more assets. A fixed-timestamp repeat skipped asset compilation. Editing app.css and restoring it each rebuilt the asset object and the restored image matched clean build sizes. All ten NUL-terminated bundle values were found once each in the Rev E binary. Rev C stayed at 418,629 flash and 27,180 static RAM bytes.
