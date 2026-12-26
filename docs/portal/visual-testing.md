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

The preview reads the embedded raw strings via [the adapter](../../scripts/portal_assets.py). Synthetic build metadata supplies the version and cache keys. Config, pop-up, timing and page styles concatenate in that order before app.css. The update page uses its own firmware header. The label bridge uses the embedded QR and label scripts with a synthetic form that posts back to the preview and displays the PNG locally. It cannot submit a printer job.

The [preview](../../scripts/portal_preview.py) simulates polling and writes in memory. Role comes from the fixture. The device unlock mechanism is excluded. The capture runner restricts requests to its own server, blocks service workers and WebSockets and resets browser and server state for each view. Firmware upload uses an in-memory ZIP of dummy bytes. Reboot, shipment, recorder and export responses simulate browser feedback only. They cannot establish persistence, physical measurements, factory eligibility, complete export fidelity or successful device operations.

## Targeted captures

```powershell
python scripts/portal_visual_test.py --list
python scripts/portal_visual_test.py --case configuration-safety@default --case configuration-safety@advanced
python scripts/portal_visual_test.py --case configuration-calibration@customer --case configuration-calibration@manufacturing
```

Each selection requires a registered page and state. Duplicate selections run once. Trace changed markup, shared selectors, data and navigation to visible consumers. Record the reason for selecting them in your review. Use only relevant states, including an open dialog or a customer absence check when appropriate. For invisible infrastructure changes prefer route and fixture tests. Use matching earlier evidence for comparisons when useful.

Chromium runs at 390×844 with mobile touch and 1440×900 with desktop input, scale 1, en-US, UTC and reduced motion. Keep the same platform, installed system fonts and pinned browser for comparisons. Normal screenshots cover the full document. Open dialogs use the viewport and only their active controls are audited. Use viewport capture for future sticky or scrolled cases too. The audit allows internal timing-table scrolling, native input scrolling and label hits on associated controls. Document any additional exception narrowly.

The runner waits for page and state content, fonts and stable geometry. It checks request and script failures, overflow, clipped content, accessible labels, focus and control hit points. Selected interactions use keyboard activation. Targets below 44×44 CSS pixels including labels produce warnings. These checks are heuristics. Inspect both full-resolution images down to the last action. Check wrapping, contrast, units, focus, touch area, alignment, spacing, role visibility and placement. Fix regressions and repeat affected cases. Never auto-approve a baseline.

The absolute gallery path prints before and after each run. Open `index.html` directly under `artifacts/portal-visual/<UTC timestamp>-<suffix>/`. Keep the directory together. The static gallery links to the PNGs and `manifest.json`, including revision, working tree status, asset hashes, environment and per-view results. Failed or missing captures return a nonzero exit code. Prior runs and failure evidence are retained. Report the exact gallery path, actual images reviewed, findings and verification gaps separately from the automated result.

## Page and request inventory

Each page supports `@default`. The ID is the URL without its leading slash except for home (`/`) and the three calibration subpages (`/calibration/<suffix>`). Firmware and shipment-label use route IDs because their standalone documents have no body page ID. API names below omit `/api/`. Reads include polling. Writes use POST. The [fixture JSON](../../test/portal/responses.json) lists the response fields by endpoint, including optional board features. [Tests](../../test/portal/test_preview.py) compare the fields with server handlers and check case types. Extend these alongside the readiness and interaction rules in [the runner](../../scripts/portal_visual_test.py).

| Page ID | Reads and required data | Writes | Ready evidence |
|---|---|---|---|
| home | Embedded firmware version | None | Firmware badge |
| configuration | factory-reset mode on demand | factory-reset | Reset opener |
| manufacturing | manufacturing identity, export download | None | Export button |
| configuration-pop-up | configuration position, offsets, delays, source and pots | configuration | Advanced toggle |
| configuration-adjustments | configuration brightness, source and pots | configuration | Brightness slider |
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
