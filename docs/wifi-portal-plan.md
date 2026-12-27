# Pop-up Controller V10 Wi-Fi portal implementation plan

Save as `docs/wifi-portal-plan.md`. Run blocks 1–4 in order, one fresh Codex session per block, against the same working tree. Each block should leave a usable repository. The owner can stop after block 2 and still have a working visual review workflow.

## Progress and handoff

| Block | Deliverable | Status | Handoff |
|---|---|---|---|
| 1 | Offline preview, targeted screenshots and review rules | Complete | 8 portal, 12 other Python and 26 native tests passed. Markdown and gallery links checked. Inspected Safety advanced and Calibration customer/manufacturing at both sizes in `artifacts/portal-visual/20261226T232359415Z-9dabb3/`. Safety repeat `20261226T232401442Z-19aafb` identical. Existing small targets, tiny mobile chart labels and joined manufacturing Wi-Fi help text remain for UI review. No hardware checks or baseline approval. |
| 2 | Readable frontend sources and production asset parity | Complete | Shared web bundle, all 5 builds, incremental rebuild, 3 Wi-Fi binaries, 13 portal, 12 other Python, 26 native tests and links passed. Rev E has 7,152 OTA bytes free. Inspected home, configuration, firmware and shipment-label defaults at both sizes in `artifacts/portal-visual/20261226T233005751Z-0e257f/` (identical to `20261226T232855857Z-87f988`). Rechecked label viewport fix in `20261226T233036169Z-a4a904`. Existing small breadcrumb and reset targets remain. No hardware checks or baseline approval. |
| 3 | Shared design system, component gallery and regression comparisons | Complete | Shared controls, SVG home icons, higher contrast, separated switch help and preview-only gallery. Rev C/E builds, 26 native, 17 portal and 12 other Python tests passed. Rev E has 10,112 OTA bytes free. Reviewed 22 cases at both sizes in `artifacts/portal-visual/20261226T234643483Z-dc11ec/` and matching home/gallery runs. Fieldset audit and toggle fixes rechecked in `20261226T234743184Z-e6e2e9` (8 cases passed). Compact targets and mobile chart text remain. Synthetic comparisons only. No baseline approval or hardware checks. |
| 4 | Customer feedback and manufacturing workflow | Complete | Form feedback, upload recovery and role-gated overview in web/js, offline fixtures and workflow tests, evidence table in manufacturing-workflow.md. Rev C/E builds, 26 native, 21 portal, 12 other Python and link checks passed. Rev E has 2,016 OTA bytes free. Reviewed 27 states at both sizes. Main gallery `artifacts/portal-visual/20261227T000752891Z-4213f9/` with rejected-save mock fixed in `20261227T000836534Z-db848f`. Latest shipment checks passed in `20261227T000920069Z-b91a0b`. Compact targets and small mobile chart labels remain. No persistence acknowledgement, hardware checks or baseline approvals. |

Update only your row. Record completion or partial status, checks, the final run directory and any unresolved dependency in a few lines. Keep detailed usage in permanent documentation. The next agent should read the shared rules, previous handoff and its own block. No previous chat is required.

## Reusable Codex prompt

Replace N with the block number.

```text
Implement block N only from docs/wifi-portal-plan.md. Read AGENTS.md,
the plan's shared rules, the preceding handoff and your assigned block.
Check the current code and working tree first. Preserve unrelated work.
Implement and verify the block, including its tests and documentation.
For visual work render only affected pages and relevant states at the
two prescribed sizes. Open and inspect the actual images, correct issues
and rerun as needed. Never approve baselines yourself. Update your handoff
row and stop before the next block. Report changes, test results, images
actually inspected, the exact report path and anything still unverified.
Do not flash hardware, contact a controller or run production operations.
```

## Shared rules for every block

### Scope and constraints

- Follow current repository instructions, including release notes in `docs/changes-since-last-release.md`. Recheck filenames, route names, build environments and API contracts against the local checkout. The starting points below refer to the supplied V10 snapshot.
- Keep the portal usable directly on the ESP32 access point without internet. Keep vanilla HTML, CSS and JavaScript. No CDN, remote fonts, runtime framework or production test assets.
- Preserve motor behavior, timing, safety limits, NVS data, calibration calculations, access checks, shipment semantics, Wi-Fi activation and firmware update protocols. Keep production actions behind their existing checks and confirmations. Flag missing backend capabilities separately.
- Use Python tooling compatible with Windows PowerShell. Keep browser dependencies outside the firmware build. Document installation from a clean checkout. Use synthetic data exclusively. Exclude credentials, customer exports, real identities and device logs from fixtures, images and reports.
- Commands and paths below are the intended interface to implement. They may not exist yet. Run from the repository root. Respect the project's current build and native test instructions. Run relevant Python tests and the documentation link checker. Build the production firmware when changing firmware assets or the build pipeline. Distinguish browser simulation from hardware verification.

### Exactly two required views

| Name | CSS viewport | Browser settings |
|---|---|---|
| mobile | 390 × 844 | Chromium, touch enabled, mobile viewport |
| desktop | 1440 × 900 | Chromium, desktop input |

Use device scale factor 1, fixed locale, consistent fonts and reduced motion. Record the browser version and platform. Capture full pages for normal screens. Capture the actual viewport for dialogs, sticky actions, overlays and scrolled states where full-page images hide positioning problems. No additional widths are required.

### Select the smallest affected set

1. Trace changed markup, selectors, shared helpers, data and navigation to the pages that visibly consume them. Record the reason for the selection. A copy change on Safety needs Safety. A change to a shared switch needs the screens that use the changed switch. A link change needs its containing page and any changed destination.
2. Select only relevant variants. For example, a manufacturing-only control needs the visible manufacturing state and a customer absence check. A modified dialog needs its open state. Do not iterate every fixture for each selected page.
3. For shared infrastructure use targeted automated parity tests across assets and routes. Render only pages with a plausible visual impact. If a truly global change affects every page, enumerate the actual consumers explicitly. Never silently expand a selection to the entire portal. Pure documentation and invisible backend changes need no screenshots.
4. For existing UI capture a before run when useful, especially for refactors. An existing matching run can serve as the reference. For new UI use an existing approved component or screenshot. Always inspect the final images at both sizes. Review the rendered result at readable scale, including the bottom of long pages.
5. Check hierarchy, alignment, spacing, text wrapping, labels and units, touchability, focus, contrast, state visibility and action placement. Fix regressions and repeat only the affected cases. A passing script cannot certify visual quality. If rendering or image inspection is unavailable, state the gap and leave visual verification incomplete.

## Block 1 — Offline preview and visual verification

**Outcome** — A developer can inspect real portal pages without connecting a controller. Future agents can render a precise selection and leave permanent local evidence. Avoid production UI changes in this block.

### Build the local preview

- Inspect `src/services/wifi/portal_server.cpp`, `portal_assets.cpp`, `portal_script.cpp` and the three `portal_*styles.cpp` files. Inventory route, body page ID, API requests, required response fields and a readiness assertion for each page. Include all existing pages in the registry, even those with no API calls.
- Implement `scripts/portal_preview.py` and shared Python helpers. Bind only to loopback. Support an automatically allocated port for tests. The browser runner starts and closes its own server. Provide a manual preview with a documented URL and fixture selection.
- Use the actual embedded assets. Mirror server substitutions, including firmware version, page ID, build timestamp and cache query strings. In the reviewed snapshot config.css concatenates CONFIG_CSS, CONFIG_POPUP_CSS, CONFIG_TIMING_CSS and PORTAL_PAGE_CSS, then the HTML loads app.css separately. Preserve this order initially. Handle raw string boundaries explicitly and fail on missing assets or unresolved placeholders. Keep this adapter replaceable in block 2.
- Implement fixtures under `test/portal/`. Use the real response shapes and units. Simulate GETs, POSTs, polling and state transitions in isolated memory. Reject unknown requests with a clear error. Block external network access in the runner. Never fall through to a real device. Reset state per case and viewport.
- Make the normal state available for every route. Add the variants below as selectable cases for the existing behavior. Extend them alongside new features. Validate registration and response schemas without opening every page.

| Area | Useful selectable cases |
|---|---|
| Home, configuration, information | Long version or identity, factory reset dialog |
| Pop-up, LED, safety, power, Wi-Fi | Advanced open, dependent controls, invalid input, polling, disable confirmation |
| Remote inputs | Empty, paired, pairing, missing module |
| Calibration | Customer, manufacturing, timing expanded, shipment pending or complete |
| Battery, motor current, identity | Samples, running, failure, locked and unlocked |
| Diagnostics, recorder, errors, statistics | Healthy, fault, recording, empty log, long error, large counters |
| Firmware update | Idle, selected file, progress, failure |
| Shared requests | Delayed response, unavailable API, recovery |

### Implement the screenshot runner

Pin Playwright in a dedicated development requirements file. Document setup and the following interface in `docs/portal/visual-testing.md`. Use stable page IDs from the frontend and supply a discoverable case list.

```powershell
python -m pip install -r test/portal/requirements.txt
python -m playwright install chromium
python scripts/portal_preview.py
python scripts/portal_visual_test.py --list
python scripts/portal_visual_test.py --case configuration-safety@default --case configuration-safety@advanced
python scripts/portal_visual_test.py --case configuration-calibration@customer --case configuration-calibration@manufacturing
```

- Require repeatable explicit `--case PAGE@STATE` selections. Reject empty, unknown or invalid selections. Deduplicate identical cases. No automatic full-suite rendering. Listing cases must not launch a browser.
- Drive the actual UI to open controls and dialogs. Wait for state-specific content, loaded fonts and stable layout with bounded timeouts. Avoid arbitrary sleeps and network-idle waits on polling pages. Reject unexpected skeletons, blank pages, generic error fallbacks and wrong roles. Explicitly assert expected failures in negative cases.
- Fail on unexpected JavaScript errors, failed requests, page overflow, unintended clipping, obscured interactive controls and inaccessible form names. Check focus and keyboard operation on changed controls. Use actionable diagnostics with selectors and dimensions. Allow intentional scroll containers and overlays through narrow documented exceptions. Flag touch targets smaller than 44 CSS px including the clickable label, and review contrast. Keep warnings distinct from failures.
- Continue independent cases after a failure. Return a nonzero exit code for failed checks or missing captures. Save available evidence even when Chromium fails to launch. Provide the exact browser setup command in that error.

### Output contract

Every capture invocation creates a new directory under the same repo-relative root. Allocate it before browser startup. Use UTC with milliseconds plus a random suffix and exclusive directory creation. Preserve previous runs, including partial failures. Never clean them automatically.

```text
artifacts/portal-visual/
  20261227T141530123Z-a1b2c3/
    index.html
    manifest.json
    configuration-safety/
      advanced/
        mobile.png
        desktop.png
```

- Git-ignore the run root only. Keep fixtures and approved references separate. Resolve paths from the repository location. Print the absolute report path at the start and finish.
- Generate a self-contained offline gallery with relative image links, case names, sizes, pass/fail details and full-resolution links. Opening index.html directly in Windows must work without the preview server. Embed report data or render static HTML to avoid local fetch restrictions.
- Record timestamps, revision and dirty status when available, asset digest, browser details, selection, assertions, warnings, errors and image paths in the manifest. A report should clearly separate automated results from the agent's inspection report.

### Compact AGENTS.md change

Once the runner works, replace the existing portal bullet with these lines. Keep detailed instructions in the linked document. Preserve the existing approval rule. Add the design reference in block 3 when it exists.

```markdown
- Portal UI — reuse shared components. Get approval for page-specific CSS.
  Follow [visual testing](docs/portal/visual-testing.md). Render only affected
  pages/states at 390×844 and 1440×900. Inspect both images, fix and rerun.
  Report the run path and gaps. Never auto-approve visual baselines.
```

**Exit checks** — Use Safety advanced and Calibration customer/manufacturing as the three commissioning cases for the new runner. Inspect six images. Repeat one case to prove output isolation. Test invalid selection, unknown API call, missing asset, simulated browser failure and a deliberately overflowing test element. Use temporary test data for negative checks. Verify report links, clean shutdown and ignored artifacts. No production firmware edits required.

## Block 2 — Maintainable source files and build integration

**Outcome** — Developers edit readable frontend files. Preview and firmware consume equivalent output. Keep this migration visually neutral.

1. Record existing asset sizes, representative responses and the firmware build size. Inventory substitutions, escaping, content types, cache handling, stylesheet order, script scope and inline dependencies.
2. Move templates to `web/index.html` and `web/page.html`. Organize readable CSS and JS under `web/css/` and `web/js/`. Use explicit file order. Preserve existing function scope, IDs, event binding and cascade. Keep duplicates until block 3 where consolidation can be reviewed independently.
3. Add a deterministic Python asset generator wired into PlatformIO before compilation. Preserve the public symbols in `include/services/wifi/portal_assets.h` where practical. Generate once into a build directory with dependency tracking. Prevent stale, missing or double-compiled definitions. Keep native tests and clean Windows builds working.
4. Preserve offline operation and existing asset endpoints. Use safe string encoding for UTF-8, quotes, backslashes and raw string terminators. Prefer straightforward bundling. Only add minification when a reliable parser and measured benefit justify it. Never strip comments or whitespace using a regex over arbitrary JavaScript.
5. Replace the temporary preview extractor with the same production bundle generator. Keep fixture injection outside production assets. Verify output against compiled or decoded embedded bytes after accounting for dynamic placeholders. Remove obsolete duplicated sources once parity is proven.
6. Document editing, rebuilds and generated-file ownership. Compare clean and incremental builds, flash, static RAM and served bytes. Investigate material growth and check OTA slot headroom using the actual partition configuration.

**Exit checks** — Test deterministic output, changed-input rebuilds, escaping, missing inputs, route mapping and production exclusion of development files. Compare affected before/after screens when markup, cascade or behavior changes. For byte-identical assets use parity evidence to avoid unrelated rendering. Verify one affected template per changed rendering path when smoke testing the new adapter. Record size deltas and build results.

## Block 3 — Design system and visual regression review

**Outcome** — New screens can be assembled from established components. Changes to shared styling are easy to review.

### Establish the reference

- Write `docs/portal/design-system.md` and link it from the visual testing guide. Add its link to the compact portal rule if needed. Document which existing page or gallery example to follow for navigation, settings, read-only data, procedures and confirmations.
- Preserve the dark palette, centered 760 px shell, prominent home navigation, quieter subpage breadcrumbs and single-row settings. Use one surface per meaningful group. Avoid nested decorative cards. Keep advanced options collapsed and warnings beside their triggering controls.
- Start from the existing background #0D0E10, surface #17181B, raised #1E2024, text #F4F4F5, muted #96999F and accent #E5484D. Define semantic success, warning, danger, focus, disabled and border tokens. Verify actual foreground/background contrast, especially primary buttons. Pair color with text or icons.
- Use a 4/8/12/16/20/24/32 px spacing scale and 9/11/14 px control, inner and card radii. Aim for 28–36 px page headings, 18 px section headings, 15–16 px labels, 16 px inputs, 13–14 px descriptions and at least 12 px meaningful metadata. Adjust for measured readability. Preserve a generous clickable area around compact toggles.
- Specify stacking, long-value wrapping, numeric units, tabular figures, focus rings, reduced motion and disabled states. Use local SVG icons with consistent 24-unit viewboxes, strokes and currentColor. Replace inconsistent homepage glyphs. Give icon-only actions accessible names.

### Consolidate incrementally

1. Map existing selectors and helpers to consumers. Resolve duplicated HTML style blocks, switch definitions, button variants, fields, error and configuration cards. Preserve intentional differences. Avoid new inline rules and specificity overrides.
2. Assign one owner per component. Reuse shared rendering helpers for setting rows, toggles, numeric fields with units, sliders, selects, disclosures, data rows, badges, alerts, dialogs, action areas, progress and empty states. Keep dynamic values escaped and labels correctly associated. Preserve form serialization and keyboard behavior.
3. Build a preview-only `/dev/components` gallery using production helpers and CSS. Include default, checked, disabled, invalid, busy, long-copy and destructive states. Exclude fixtures, gallery routes and sample markup from firmware. Render only gallery sections touched by a change and their affected production consumers.
4. Work in small batches by component family. Inspect changed screens before moving on. Avoid a simultaneous redesign of individual pages. Track intended visual differences in the handoff.

### Optional comparison mode to implement

Add `--compare` to the same explicit case command. Store owner-approved PNGs and metadata separately under `test/portal/baselines/`. Document manual promotion of individual reviewed images. Do not seed or replace approved references without owner approval.

- Compare matching cases and viewports under compatible browser, OS and font settings. Freeze dynamic fixture values and animations. Report incompatible or missing references as unreviewed. Never present them as passing comparisons.
- Include reference, current image, diff and changed-pixel count in the new run gallery. Document tolerance and handle dimension changes explicitly. Fail comparison mode on unexpected differences or unavailable requested comparisons. Ordinary captures remain usable without references.
- Test comparison logic with temporary synthetic images. Keep the approved directory read-only during routine runs.

**Exit checks** — Verify changed consumers in both views, keyboard and touch interactions, no duplicate control IDs, production exclusion of gallery assets, size impact and comparison behavior for identical, changed and missing images. Document remaining exceptions and ownership.

## Block 4 — Customer feedback and manufacturing workflow

**Outcome** — Customers can tell whether settings took effect. Manufacturing has a clear path from identification to shipment without exposing production controls to customers.

### Customer interactions

- Inspect the configuration POST handler and persistence path first. The current UI places “Configuration accepted.” near the top. Place visible status beside the Save action, including at the bottom of long forms. Use an accessible live region. Reserve “Saved” for confirmed persistence. Retain “Accepted” if the backend only acknowledges a request.
- Track dirty state against normalized values. Disable unchanged submissions where appropriate. Show saving, success and retryable failure. Prevent duplicate writes, preserve edits on failure and avoid clearing newer edits after a slow response. Warn before abandoning unsaved edits where supported. Respect intentional navigation, reboot and Wi-Fi shutdown.
- Derive connection feedback from existing requests where possible. Distinguish connected, reconnecting, disconnected and expected restart. Avoid additional high-frequency polling. Mark stale values visibly, block unavailable operations and preserve entered values through reconnection. Never automatically replay a write, motor test, reset, upload or shipment operation.
- Keep firmware upload progress and recovery instructions visible. Ensure overlays, keyboards and action areas do not hide focused inputs or confirmation actions. Review long pages in the scrolled state.

### Manufacturing workflow

- Trace `manufacturing_access` and server-side authorization for every relevant action. Determine how the home page can obtain the role reliably. If the role is available only in configuration data, place the entry there until the home page has an authoritative source. Default to hidden while unknown. Keep customer calibration features and existing deep links working.
- Provide a dedicated manufacturing overview with a subtle mode badge and shared navigation patterns. Link to existing identity, battery, motor current, timing, diagnostics, optional remote checks, export and shipment procedures. Reuse their existing implementations. Keep destructive finalization separate and explicitly confirmed.
- Define a table in the permanent docs mapping each checklist row to its API evidence, completion condition, optionality and link. Distinguish pending, complete, failed, unavailable and not applicable. A default coefficient does not prove calibration. Starting a download does not prove a file was saved. Use an unknown or manual check when evidence is unavailable.
- Keep the checklist informational unless existing firmware enforces a prerequisite. Do not invent shipment blockers. Preserve current locking and access transitions. Verify direct navigation, role loss and denied actions using mocks and relevant server tests. Flag any missing server-side protection explicitly.

**Exit checks** — Exercise affected forms through edit, revert, delayed success, failure, retry and connection loss. Verify customer absence and manufacturing visibility, incomplete data, optional module absence, locked identity, pending and completed shipment. Use mocked writes only. Render the relevant visible states and inspect both sizes, including dialogs and long forms. Run production build, relevant tests and size checks. List any remaining physical-device checks separately.

## Final handoff standard

Each agent should leave a short summary of files changed, checks passed or failed, actual page/state pairs inspected, the absolute path to the latest relevant gallery, any earlier useful run paths and unresolved issues. Preserve prior reports and user edits. Keep the next session independent of chat history.
