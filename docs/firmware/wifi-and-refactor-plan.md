# Wi-Fi And Firmware Refactor Plan

## Status

This document is the implementation plan for adding Wi-Fi to Pop-up Controller V10 and incrementally improving the firmware structure.

The production Wi-Fi target is Revision F ESP32-S3. Revision C, Revision E, and the non-production classic-ESP32 Revision F build keep Wi-Fi compiled out.

This plan takes architectural and visual inspiration from `C:\Git\celica-display-module`, especially its board profiles, dark web interface, SoftAP lifecycle, background network task, command queue, and firmware-update flow. Display-specific code must not be copied into this firmware.

## Goals

- Add a local Wi-Fi configuration and service portal.
- Keep motor and light-switch behavior independent from network availability.
- Enable Wi-Fi only on verified board profiles through a compile-time capability.
- Add Wi-Fi as an additional diagnostics entry point while preserving Revision F's physical debug-button workflow.
- Reuse existing product services for configuration, statistics, errors, manufacturing data, and diagnostics.
- Make the shared firmware easier to extend to later PCB revisions without creating revision-specific forks.
- Preserve one shared production `setup()` and `loop()` across board targets.

## Non-Goals For The First Implementation

- Connecting the controller to an existing Wi-Fi network in station mode.
- Internet or cloud connectivity.
- Remote access outside the controller's local SoftAP.
- Enabling Wi-Fi on Revision C or Revision E.
- Rewriting the whole firmware into a new class hierarchy.
- Moving safety-critical motor logic into web handlers or a network task.

## Required Runtime Behavior

### Normal Vehicle Mode

The portal runs as a protected-by-proximity local SoftAP. The initial version intentionally has no Wi-Fi password.

- On boot, Wi-Fi starts OFF.
- Wi-Fi starts only after both HEAD and HOLD have remained logically inactive for at least 5 continuous seconds.
- If either HEAD or HOLD remains logically active for at least 3 continuous seconds, Wi-Fi shuts down.
- Any condition change resets the applicable qualification timer.
- After a shutdown caused by HEAD or HOLD, both signals must again remain inactive for 5 continuous seconds before Wi-Fi restarts.
- A transition between HEAD and HOLD must not be interpreted as OFF unless both inputs are actually inactive for the full qualification period.
- Short noise pulses must not start or stop Wi-Fi.
- Stopping Wi-Fi must stop HTTP, DNS, and mDNS, disconnect the SoftAP, and set the radio to `WIFI_OFF`.
- Connected clients do not override the HEAD/HOLD shutdown rule.
- Wi-Fi failure must never block or disable normal pop-up control.

### Bench Mode

Bench mode is intended for at-home testing and servicing.

- Wi-Fi is requested ON continuously whenever bench mode is active.
- HEAD and HOLD do not affect Wi-Fi availability in bench mode.
- The five-second start and three-second stop qualifications are bypassed.
- Motor movement remains disabled according to the existing bench-mode safety behavior.
- Entering bench mode requests Wi-Fi immediately after the Wi-Fi service is initialized.
- Leaving forced bench mode and rebooting returns to the normal vehicle-mode policy.

### Shipment Finalization And Sleep

- Wi-Fi must be OFF during shipment-finalization mode unless a later, explicitly designed service workflow requires it.
- An active Wi-Fi client alone must not indefinitely prevent normal vehicle-mode power management.
- A firmware update may inhibit sleep and shutdown only while a validated update session is active.
- All update-in-progress flags must have a bounded inactivity timeout so an abandoned upload cannot keep the controller awake forever.

## SoftAP Identity

### Unique ID

Each controller has a generated Wi-Fi identity stored in its own NVS namespace.

- On boot, load the unique ID from NVS.
- If no valid ID exists, generate one using the ESP32 hardware random source and persist it immediately.
- Use a fixed-width, human-readable uppercase hexadecimal representation.
- Use at least 32 random bits; 8 hexadecimal characters is the initial recommendation.
- Validate the stored format and length before using it.
- Regenerate only when the key is missing or invalid, or through an explicit protected service action.
- Ordinary configuration resets must define whether they preserve this identity. The recommended default is to preserve it.
- A true full-NVS erase will remove it, so the next boot generates a new identity.
- Do not derive it solely from a MAC address or manufacturing serial number.

Recommended NVS model:

```text
namespace: wifi_identity
key: unique_id
value example: A1B2C3D4
```

### SSID

The SSID format is:

```text
Pop-up Controller <UNIQUE_ID>
```

Example:

```text
Pop-up Controller A1B2C3D4
```

The implementation must respect the ESP32 SSID length limit and must build the name into a bounded buffer.

### Initial Security Policy

- The initial SoftAP has no password.
- The portal must clearly display that the network is open and local.
- Sensitive or destructive operations still require application-level confirmation and safety checks.
- The design should leave room for an optional stored WPA2 password later without changing the Wi-Fi service boundary.
- No secrets, private vehicle data, or credentials should be exposed by default.

## Portal Information Architecture

Reuse the dark theme, responsive layout, navigation patterns, cards, forms, notices, dialogs, and general styling from the display module. Copy and adapt shared CSS deliberately; remove display-specific rules and content.

The portal should be usable on a phone and should remain functional without internet access.

### Overview

Show a concise live controller summary:

- firmware version and build timestamp;
- compiled board ID and display name;
- unique Wi-Fi ID and current SSID;
- bench-mode state;
- HEAD/HOLD/OFF state;
- RH and LH pop-up state and motion state;
- battery voltage;
- available temperature readings;
- current error count;
- Wi-Fi uptime and connected-client count.

### Statistics

Expose the existing `StatisticsCounters` through a read-only product API:

- boot count and total runtime;
- RH/LH cycle counts;
- RH/LH accumulated movement time;
- RH/LH error counts;
- local button press counts;
- remote-input press counts.

Clearing statistics must use the existing statistics service, require a confirmation dialog, and use the same authorization/safety policy as the serial command.

### Manufacturing

Display:

- manufacture date;
- product serial number;
- board serial number;
- recorded board revision;
- intended car model;
- compiled board ID and firmware version;
- generated Wi-Fi unique ID.

Manufacturing data is currently write-once and must remain owned by the logging/manufacturing service. The page should be read-only after provisioning. Initial provisioning, if exposed over Wi-Fi, must:

- be available only when manufacturing data is absent;
- require explicit confirmation;
- validate every field;
- call a reusable product API rather than write NVS in the HTTP handler;
- never overwrite existing manufacturing data.

### Errors

Show the stored error log in newest-first order with human-readable names and raw codes where useful.

- Add a read-only structured accessor to `ErrorLogManager`; do not parse serial-formatted log output.
- Show whether a new error has occurred since boot.
- Clearing errors requires confirmation and must call the existing error service.
- Clearing an error log must not silently clear unrelated fault lockouts unless that is already the documented product behavior.

### Configuration

Use a configuration landing page with several focused subpages rather than one long form.

Initial grouping:

1. **Pop-up behavior**
   - sleepy-eye mode behavior;
   - sleepy-eye position override;
   - timing/calibration values that are safe for user adjustment;
   - light-switch movement delays if they are intentionally configurable.
2. **Inputs and remote**
   - remote input mappings;
   - remote-input behavior while headlights are active;
   - paired remote information and pairing action where supported.
3. **Safety and faults**
   - motor stall protection;
   - illumination fault reporting;
   - relevant fault thresholds and lockout status.
4. **Power and bench mode**
   - idle sleep/power-off timeout;
   - forced bench mode;
   - current detected bench-mode status.
5. **Calibration**
   - battery-voltage calibration;
   - motor-current calibration;
   - pop-up timing calibration;
   - clear/save actions with explicit confirmation.
6. **Wi-Fi**
   - unique ID and SSID;
   - radio and client status;
   - future optional password setting;
   - identity regeneration only as an advanced protected action.

Every setting must have one typed product API shared by serial and Wi-Fi. HTTP handlers may parse, validate request shape, and report errors, but must not become the owner of business logic or persistence.

### Diagnostics

Revision F retains its user-facing debug button. Wi-Fi adds a second diagnostics entry surface and should call the same diagnostic service APIs.

- Add an explicit `HAS_DEBUG_BUTTON` board capability.
- Disable physical debug-button registration on boards without that capability.
- Do not infer debug-button availability from an expander pin that may serve a different board function.
- Expose diagnostic state and available tests through structured product APIs.
- Preserve existing entry preconditions, abort behavior, fault lockouts, and stored diagnostic records.
- Switch-input diagnostics may be run from the portal.
- Motion diagnostics remain rejected in bench mode under the current safety policy.
- Motion diagnostics require vehicle voltage, light switch OFF, idle pop-ups, sleepy-eye OFF, and no motion lockout.
- Starting a diagnostic requires an explicit confirmation explaining whether motion is possible.
- The web layer must not reproduce diagnostic sequencing.
- While a non-bench diagnostic is active, the normal HEAD/HOLD Wi-Fi shutdown policy still applies. Any test that requires continuous portal control must be designed so loss of Wi-Fi is safe.

### Firmware Update

Support firmware upload over the local portal.

Initial safety policy:

- Firmware updates are permitted only in bench mode.
- The portal rejects update start outside bench mode with a clear explanation.
- Once an update starts, Wi-Fi remains requested ON because bench mode ignores HEAD/HOLD.
- Motor movement remains disabled throughout the update.
- Power management and restart paths must not interrupt a validated active upload.
- The upload has a bounded inactivity timeout and aborts cleanly.
- Serial output should report update stages and failures.

Update validation requirements:

- Stream uploads in bounded chunks; never buffer a complete image in RAM.
- Validate image type, size, target board identity, and available partition capacity before activation.
- Prevent a Revision F image from being installed on Revision F ESP32-S3 and vice versa.
- Verify a cryptographic digest after writing, following the display module's updater pattern.
- Reboot only after the response has been sent and serial output has been flushed.
- Preserve the currently running image until the new image is completely written and accepted.
- On targets supporting rollback, keep the new image pending until normal initialization and essential startup checks pass.
- Document recovery through wired flashing if an update or web-assets upload fails.

Before implementation, verify the OTA partition layout for every Wi-Fi-enabled environment. Revision F classic ESP32 and Revision F ESP32-S3 may require different partition definitions.

If the portal assets live in a filesystem partition:

- package firmware and web-assets artifacts distinctly;
- validate both against the board target;
- keep a minimal recovery/update page compiled into the application;
- do not activate a partially written filesystem image;
- update release bundles and manifests to identify OTA-compatible artifacts.

## Proposed Firmware Architecture

### Board Selection And Capabilities

Adopt the useful parts of the display module's board-profile approach:

- Select a board header from each PlatformIO environment instead of growing a central revision `#if/#elif` chain.
- Require each board profile to define all mandatory feature macros.
- Use numeric compile-time macros where source and dependencies must be omitted.
- Expose readable `config::features` aliases for normal C++ code.
- Prefer capability checks over revision checks.

Initial capability additions:

```text
POPUP_FEATURE_WIFI
POPUP_FEATURE_DEBUG_BUTTON
POPUP_FEATURE_WEB_OTA
```

Initial matrix:

| Target | Wi-Fi | Web OTA | Physical debug button |
| --- | --- | --- | --- |
| Revision C | Off | Off | On |
| Revision E | Off | Off | On |
| Revision E ESP32-S3 | Off | Off | On |
| Revision F | Off | Off | On |
| Revision F ESP32-S3 | On | On | On |

This matrix must be verified against actual assembled hardware before implementation; board profile pin names alone are not sufficient evidence that a physical control exists.

### Light-Switch Service

Consolidate HEAD/HOLD ownership into a small light-switch service.

Responsibilities:

- own and update the two debounced inputs;
- expose `HEAD`, `HOLD`, and `OFF` as a normalized product state;
- expose stable-state durations using the loop timestamp;
- provide helpers such as `is_off_for(duration)` and `is_active_for(duration)`;
- let motion, Wi-Fi, power, diagnostics, and remote-input safety consume the same state;
- separate input sampling from motor reactions.

Input sampling must continue in bench mode even though motion reactions are disabled.

### Wi-Fi Activation Policy

Implement the timing policy as a network-independent state machine.

Inputs:

- compile-time feature availability;
- bench-mode status;
- shipment-finalization status;
- normalized light-switch state;
- current monotonic time.

Output:

- Wi-Fi requested ON or OFF.

The state machine must contain no ESP32 Wi-Fi, HTTP, DNS, filesystem, motor, or NVS calls. This makes timing and rollover behavior host-testable.

Priority order:

1. Feature unavailable: OFF.
2. Shipment-finalization mode: OFF.
3. Bench mode: ON.
4. Normal mode: apply five-second OFF qualification and three-second HEAD/HOLD qualification.

### Wi-Fi Service

Create a focused service under `src/services/wifi/`.

Responsibilities:

- start and stop the SoftAP;
- own captive DNS, HTTP, and mDNS;
- run network processing in a low-priority FreeRTOS task;
- accept explicit requested-running state from the activation policy;
- use `WiFi.persistent(false)`;
- expose small status snapshots;
- fail without affecting motor control.

Network handlers must communicate mutations to the main firmware context through a bounded command queue. Shared snapshots may use a short-lived mutex or a copied immutable snapshot. The motor-control path must never block waiting for HTTP work.

Avoid copying the display module's monolithic, display-coupled `WifiProvisioning` interface. Split portal routes by domain where useful:

```text
src/services/wifi/
  wifi_service.*
  wifi_activation_policy.*
  portal_server.*
  portal_commands.*
  routes/
    status_routes.*
    statistics_routes.*
    manufacturing_routes.*
    error_routes.*
    configuration_routes.*
    diagnostics_routes.*
    update_routes.*
```

The exact file count can remain smaller initially; the important boundary is that domain behavior stays in product services.

### Application Lifecycle

Keep `main.cpp` as a readable orchestration layer rather than immediately introducing a large application object.

Target shape:

```text
setup()
  setup_board_early()
  setup_core_services()
  setup_inputs()
  setup_product_services()
  setup_optional_services()

loop()
  sample_inputs(now)
  update_safety_and_motion(now)
  update_diagnostics(now)
  update_optional_services(now)
  update_reporting(now)
  update_power_management(now)
```

Required ordering properties:

- HEAD/HOLD are sampled before motion and Wi-Fi policy decisions.
- Bench mode disables motion reactions, not input observation.
- Network work never runs synchronously in the motion path.
- Diagnostics can suppress normal motion logic without suppressing input sampling.
- Power management consumes normalized product state instead of separately interpreting raw GPIO where possible.

### Product APIs And Persistence

- NVS remains owned by the relevant product service.
- Wi-Fi identity gets a dedicated namespace and store.
- Web routes must not open unrelated `Preferences` namespaces directly.
- Statistics, error logs, manufacturing data, diagnostics, calibration, and configuration need structured getters/setters where only print-oriented APIs currently exist.
- Serial and Wi-Fi surfaces must call the same business APIs.
- Full-NVS erase must continue to reboot directly with `ESP.restart()` and must not call helpers that repopulate NVS first.
- Configuration schema changes must include validation and migration behavior.

## Incremental Code Cleanup

Perform cleanup only where it supports the implementation or removes demonstrated duplication.

- Move hard-coded input debounce durations into named configuration.
- Make stable-state queries const and use the loop's `now_ms` instead of calling `millis()` repeatedly.
- Prefer `is_active()` and `is_inactive()` terminology over electrical `is_high()` and `is_low()` in product logic.
- Remove unused cross-layer includes from input backends.
- Replace duplicated raw HEAD/HOLD interpretation with the light-switch service where safety behavior remains equivalent.
- Register optional inputs only when the board declares the corresponding capability.
- Keep electrical facts in board profiles and shared behavioral defaults in common configuration.
- Keep command and HTTP parsing thin.
- Do not mix broad formatting or naming rewrites into functional Wi-Fi commits.

## Implementation Checklist

### Phase 0: Confirm Hardware And Product Decisions

- [ ] Confirm Revision F ESP32-S3 has a usable 2.4 GHz antenna and RF layout.
- [x] Confirm Revision F has a user-facing physical debug button.
- [ ] Confirm the proposed open SoftAP is acceptable for the initial release.
- [ ] Confirm the SSID spelling and format `Pop-up Controller <UNIQUE_ID>`.
- [ ] Confirm whether ordinary factory reset preserves the generated Wi-Fi ID.
- [ ] Inventory every setting that must appear in the first configuration portal release.
- [ ] Confirm whether manufacturing provisioning should be available over the open SoftAP or remain serial-only initially.
- [x] Inspect flash size and OTA partition capacity for Revision F ESP32-S3. (The existing 8 MB layout provides 3,342,336-byte OTA application slots; the current firmware uses about 1.02 MB.)
- [x] Decide whether portal assets use SPIFFS, LittleFS, or compiled-in compressed assets. (The portal currently uses compiled-in assets.)

### Phase 1: Board Profiles And Compile-Time Features

- [x] Change PlatformIO environments to select board headers directly.
- [x] Add required-feature validation to the board-config shim.
- [x] Add Wi-Fi, web-OTA, and physical-debug-button feature macros.
- [x] Enable Wi-Fi and web OTA only for the production Revision F ESP32-S3 target.
- [x] Keep physical debug-button registration enabled for Revision F targets.
- [x] Ensure C/E builds omit unnecessary Wi-Fi library dependencies.
- [x] Build all board environments.

### Phase 2: Light-Switch Consolidation

- [x] Add a normalized light-switch service using the existing debounced inputs.
- [x] Move HEAD/HOLD/OFF state interpretation into that service.
- [x] Separate input sampling from motor reaction tasks.
- [x] Continue sampling HEAD/HOLD in bench mode.
- [ ] Migrate motion behavior without changing its timing.
- [ ] Migrate remote-input and sleepy-eye safety checks.
- [ ] Migrate diagnostics preconditions.
- [ ] Migrate power-management checks where raw electrical reads are not required for wake safety.
- [ ] Document any remaining intentional raw GPIO reads.

### Phase 3: Wi-Fi Identity And Activation Policy

- [x] Add a dedicated Wi-Fi identity store and NVS namespace.
- [x] Generate a random ID when missing or invalid.
- [x] Persist and validate the fixed-width ID.
- [x] Build the SSID in a bounded buffer.
- [x] Implement the pure Wi-Fi activation state machine.
- [x] Implement bench-mode always-on priority.
- [x] Implement shipment-mode forced-off priority.
- [x] Implement five-second normal-mode start qualification.
- [x] Implement three-second normal-mode stop qualification.
- [ ] Add rollover-safe host tests for all timing transitions.

### Phase 4: Minimal Wi-Fi Service

- [x] Add Revision F Wi-Fi source and build dependencies.
- [x] Start an open SoftAP with the generated SSID.
- [x] Set `WiFi.persistent(false)` before radio setup.
- [x] Add clean start/stop behavior including `WIFI_OFF`.
- [x] Add captive DNS and mDNS hostname.
- [x] Run radio lifecycle processing in a low-priority task.
- [x] Add bounded inter-task commands and status snapshots.
- [x] Keep allocation or AP startup failure non-fatal in the implementation.
- [ ] Confirm repeated start/stop cycles do not write Arduino Wi-Fi state to NVS.
- [ ] Measure motor-loop timing while the portal is under load.

### Phase 5: Portal Foundation And Styling

- [x] Reuse and adapt the display module's dark theme.
- [x] Remove display-specific CSS and JavaScript.
- [x] Add responsive navigation and shared page layout.
- [x] Add consistent notices, validation messages, and loading states.
- [ ] Add a compiled-in recovery/update page if filesystem assets are used.
- [x] Add overview/status API and page.
- [x] Display the open-network warning.
- [ ] Verify phone captive-portal behavior without internet access.

### Phase 6: Read-Only Service Pages

- [x] Add structured statistics access and statistics page.
- [x] Add structured manufacturing-data access and manufacturing page.
- [x] Add structured error-log access and errors page.
- [ ] Add diagnostics status and stored-result access. (Live diagnostic status is exposed; stored-result access remains.)
- [x] Avoid parsing serial log output in web code.
- [ ] Verify all reads remain responsive during normal firmware activity.

### Phase 7: Configuration And Mutations

- [ ] Inventory serial-configurable behavior and map each item to a product API.
- [x] Add configuration landing page and subpages.
- [ ] Add typed validation shared by serial and web surfaces.
- [x] Route mutations through the main firmware context.
- [ ] Add confirmation for destructive actions.
- [ ] Add statistics clear action.
- [ ] Add error-log clear action.
- [ ] Add safe calibration save/clear actions.
- [ ] Add remote pairing/mapping actions where supported.
- [ ] Add manufacturing provisioning only if approved in Phase 0.
- [ ] Test NVS failure and partial-request handling.

### Phase 8: Wi-Fi Diagnostics

- [ ] Refactor diagnostic entry and selection into reusable service APIs.
- [ ] Add portal diagnostic entry/exit controls.
- [ ] Add switch-input test controls and live results.
- [ ] Add motion-test controls with all existing safety preconditions.
- [ ] Reject motion diagnostics in bench mode.
- [ ] Add explicit motion warning and confirmation.
- [ ] Preserve immediate abort on HEAD/HOLD or fault activity.
- [ ] Verify losing Wi-Fi cannot leave a diagnostic waiting in an unsafe state.
- [ ] Verify Revision F diagnostics remain accessible through both the physical debug button and Wi-Fi.

### Phase 9: Firmware Update

- [x] Verify the existing 8 MB Revision F ESP32-S3 OTA partition layout.
- [x] Extend release metadata with board identity, application path, size, and SHA-256 digest.
- [x] Add streaming application-image upload.
- [x] Validate size and compiled target identity before activation.
- [x] Add incremental and read-back digest verification.
- [x] Restrict update initiation to bench mode.
- [x] Inhibit sleep, shutdown, and ordinary restart paths only during a bounded active update.
- [x] Add upload inactivity timeout and clean abort.
- [x] Add post-update reboot flow after sending the HTTP response.
- [ ] Add rollback acceptance after essential startup checks where supported.
- [x] Confirm no filesystem-assets update is required because portal assets are compiled in.
- [ ] Test interrupted uploads and wired recovery.
- [ ] Test rejection of cross-target Revision F images.

### Phase 10: Documentation And Release Verification

- [ ] Update the root README with Wi-Fi availability and portal access.
- [ ] Update architecture documentation.
- [ ] Update behavior documentation with bench and vehicle Wi-Fi policy.
- [x] Document portal firmware update and wired recovery.
- [ ] Document the open SoftAP security model.
- [x] Update build-and-flash documentation for the compiled-assets and OTA workflow.
- [x] Update release bundle generation and manifest documentation.
- [x] Add concise bullets to `docs/changes-since-last-release.md` as work lands.
- [x] Build every PlatformIO environment.
- [ ] Perform Revision F classic ESP32 hardware smoke testing.
- [ ] Perform Revision F ESP32-S3 hardware smoke testing.

## Verification Matrix

### Activation Policy

- [ ] Boot in normal mode with switch OFF: starts after 5 seconds, not earlier.
- [ ] Boot in normal mode with HEAD active: remains off.
- [ ] Boot in normal mode with HOLD active: remains off.
- [ ] Noise during OFF qualification resets the start timer.
- [ ] Activity shorter than 3 seconds does not stop running Wi-Fi.
- [ ] HEAD or HOLD active for 3 seconds stops Wi-Fi.
- [ ] Returning to OFF requires a fresh 5-second qualification.
- [ ] HEAD-to-HOLD transitions cannot accidentally qualify as OFF.
- [ ] `millis()` rollover does not break timing.
- [ ] Bench mode requests Wi-Fi continuously regardless of HEAD/HOLD.
- [ ] Shipment-finalization mode keeps Wi-Fi off.

### Safety And Responsiveness

- [ ] Motor behavior is unchanged with Wi-Fi compiled out.
- [ ] Motor behavior is unchanged with Wi-Fi on and idle.
- [ ] Motor behavior is unchanged during HTTP traffic.
- [ ] AP failure does not disturb inputs or motion.
- [ ] Filesystem failure leaves a recovery/status path where designed.
- [ ] Web requests cannot directly command motors outside product safety APIs.
- [ ] All destructive actions have explicit confirmation and server-side validation.
- [ ] Power loss during configuration does not corrupt unrelated NVS data.

### Portal And Update

- [ ] SSID remains stable across ordinary reboots.
- [ ] Full-NVS erase generates a new ID on next boot.
- [ ] Portal works on common phone browsers without internet access.
- [ ] Statistics, manufacturing data, and errors match serial output/source data.
- [ ] Configuration changes survive reboot.
- [ ] Diagnostic records remain readable after reboot.
- [ ] Update is rejected outside bench mode.
- [ ] Correct update succeeds and boots.
- [ ] Wrong-board update is rejected before activation.
- [ ] Interrupted update retains a recoverable firmware image.

## Open Decisions

- [ ] Preserve or regenerate the Wi-Fi ID during the ordinary factory-reset command.
- [x] Exact mDNS hostname format: `controller.local`.
- [ ] Whether to offer an optional WPA2 password in the first release or only leave the storage/API seam. The portal can now be disabled persistently, but the SoftAP remains open when enabled.
- [ ] Whether manufacturing provisioning over an open SoftAP is acceptable.
- [x] Whether portal assets use a filesystem or compiled compressed resources. (Compiled-in resources are in use.)
- [ ] Whether a later release should permit OTA outside bench mode with additional safeguards.
- [ ] Which configuration fields are considered installer-only and need an advanced section or extra confirmation.

## Recommended Delivery Sequence

Deliver the work as small reviewable changes:

1. Board capabilities and debug-button correction.
2. Light-switch service and bench-mode input sampling.
3. Wi-Fi identity and host-tested activation policy.
4. Minimal SoftAP lifecycle.
5. Portal foundation and read-only pages.
6. Configuration and destructive service actions.
7. Wi-Fi diagnostics.
8. Bench-only firmware update.
9. Documentation, release tooling, and full hardware verification.

Each stage should preserve successful builds for every board target and should update `docs/changes-since-last-release.md` when user-visible behavior lands.
