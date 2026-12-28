# Changes Since Last Release

## v3.3.0 (draft)

Changes since `v3.2.0`.

### Sleepy-eye and remote inputs

- Adjusted the seven-position knob thresholds on ESP32-S3 boards so physical positions 6 and 7 register correctly in movement and the pre-shipment test. Classic ESP32 thresholds are unchanged.
- The paired remote shipment check now accepts a shared wake pulse up to 250 ms before frame decoding. Local and external-expander button checks are unchanged.

### Revision F

- Added temporary serial diagnostics. `readSleepyEyeKnob` reports physical ADC readings on all boards. On Revision F ESP32-S3, `traceRemoteWake` records paired frames and shared wake edges for 10 seconds without changing radio routing. Normal button actions remain enabled.

- Revision F now keeps a paired remote press received during startup while the light switch is settling in OFF. Holding the button through wake-up no longer requires a second press after the OFF delay.
- Revision F in USB bench mode keeps movement inhibited while a motor driver signals a fault below 5 V, without recording a permanent lockout. At 5 V or above, a continuing driver fault must qualify for 200 ms. Position sensing and normal vehicle operation are unchanged.

### Wi-Fi portal

- Pop-up behavior now lets you turn the wink queue on or off and save a limit of 0 to 5 extra winks per headlight. The default remains on with two queued winks. Disabling the queue clears pending winks and keeps the saved limit. The current wink finishes normally.

- Opening LED settings or moving the brightness slider previews illumination for five seconds without moving the light switch. Each adjustment restarts the timer. Only Save LED settings persists changes.
- Configuration shows unsaved edits, connection state and queue acceptance beside Save. Firmware upload failures include recovery steps. The [manufacturing overview](firmware/manufacturing-workflow.md#portal-checks-before-shipment) links to existing checks and shipment confirmation. Offline tests cover delayed and denied requests, connection recovery and synthetic shipment exports.
- Portal navigation uses local SVG icons. Primary actions have higher contrast, switches have larger hit areas and manufacturing Wi-Fi help appears on its own line. The [design system](portal/design-system.md) includes an offline component gallery and [optional screenshot comparisons](portal/visual-testing.md#comparing-reviewed-images).
- After a firmware update, a normal reload picks up the latest Wi-Fi portal pages, styles and scripts. The browser can reuse styles and scripts between pages on the same build.

### Manufacturing and service

- Manufacturing overview now links to a [pre-shipment test](firmware/manufacturing-workflow.md#pre-shipment-test) for controller identity, electrical calibration, switch states, buttons, wake signals and all seven knob positions. The tables sit directly below their headings, with progress and restart controls at the top. Normal actions remain enabled. The portal build compresses app.js with gzip to fit the 4 MB boards.
- **Prepare unit label** now renders the Wi-Fi and serial stickers in the browser and submits one PNG to the standalone NIIMBOT B1 Pro service. Install the new service before using this firmware for label printing. The old shipment-label-job JSON endpoint has been removed. The local service also offers custom artwork and a blank two-sticker template at `/custom`.
- Added a [USB reset script](firmware/build-and-flash.md#reset-while-keeping-identity-and-electrical-calibration) for calibrated ESP32-S3 controllers. It backs up both NVS partitions and keeps only locked manufacturing identity and electrical calibration.
- Shipment finalization now checks for the factory NVS partition before clearing any data. The portal and serial log explain how to update older boards over USB. See [Build and Flash](firmware/build-and-flash.md#shipment-finalization-after-ota).

### Developer tools

- Firmware and offline preview now share [editable portal sources and a deterministic build](portal/visual-testing.md#editing-and-rebuilding-assets). The synthetic label preview uses the mobile viewport.
- Developers can [preview the Wi-Fi portal offline](portal/visual-testing.md) with synthetic controller data and capture selected mobile and desktop states in a local review gallery.
- The Markdown link checker skips links inside fenced code examples.
- Removed outdated hardware, installation and troubleshooting guides and the Wi-Fi portal plan.

## v3.2.0 (released)

Changes since `v3.1.0`.

### Revision E

- The Wi-Fi portal's Controller identity form now accepts Revision E, Revision E HotFix 1 and Revision E HotFix 2 alongside Revision F.
- Both Revision E variants request an 18 dBm Wi-Fi transmit power limit at each access point start and log the result. All Wi-Fi builds log the limit reported by the driver.
- Revision E now wakes both motor drivers when 12 V is applied after USB startup in bench mode. Current calibration waits for stable power and requires both driver fault inputs to be clear.

### Factory reset and firmware updates

- Factory reset on units without a valid shipment record now clears customer settings and learned timing while keeping current credentials, pairing, identity, electrical calibration, statistics and stored service records. The portal explains the selected reset before confirmation and reports the result after settings are written.
- Firmware update now uses the shared portal navigation and shows the selected ZIP, verified release details and a power warning before installation. Matching versions show **Reinstall firmware**.

### Diagnostics

- Replaced automatic diagnostic tests with the Wi-Fi [Diagnostic Recorder](firmware/diagnostic-tests.md). Record 30 seconds of normal inputs, motor and fault events, stop early, review events and download CSV. Wi-Fi stays available through recording and a 60-second download window. The serial print and clear commands now use the latest RAM recording. The Plotly viewer supports legacy logs only.
- The Diagnostic Recorder holds illumination steady until recording ends. This avoids repeated open-load errors from blinking when external LEDs are absent. Fault reporting remains active.
- Updated Diagnostics navigation and recorder actions to match the portal. Home and Diagnostics share a centered green recording icon. Recorder instructions now include Wi-Fi timing and a contact link for sharing logs. The event list uses colored category badges, optional snapshots and one timestamp per row. CSV and serial exports now have seven columns and one metadata section per recording.

## v3.1.0 (released)

- Wired buttons still react on release. The four external receiver inputs now trigger on the falling edge and use 10 ms sampling with 20 ms debounce to distinguish rapid taps. Queued winks keep the motor running through each confirmed return position and brake only after the final wink. Serial logs show queued, full, cancelled and started requests.

- All boards now queue up to two extra winks per headlight from buttons, remotes and the serial command. During a BOTH wink, pressing RH, BOTH, BOTH schedules two more winks on each side. Each headlight starts its next wink independently. Revision F filters repeated radio frames from held wink buttons.

- The regular Revision E ESP32 diagnostic build logs boot partitions and radio startup, delays bench Wi-Fi by two seconds, and suspends it after a bench brownout reset. Use `benchWifi status`, `benchWifi resume` and `benchWifi app0` for the same-image slot comparison.

- Revision E can select Potentiometer or Software independently for RH sleepy-eye alignment and LED brightness. Both selectors reuse the responsive Power page dropdown and default to the physical control. While idle, the portal displays physical readings on disabled sliders. Saved software values remain available when switching back. LH alignment stays adjustable in software.
- Revision E Remote inputs shows the four-button transmitter and highlights recognized inputs, including buttons with no action assigned. Pair the transmitter on the external receiver.

- Both Revision E targets now have experimental Wi-Fi portal and web OTA support with their existing partitions. The browser and Windows updater check the target board and chip. Install the first Wi-Fi build over USB.
- Revision E diagnostics report ADS7138 initialization and optional PCF8574 detection. Remote button mapping remains available without CC1101 pairing controls. The status API reports free heap, minimum free heap and Wi-Fi task stack headroom.

- Motor cycles and movement times now save 30 seconds after the first unsaved change, once both motors are idle. Sleep, power-off and reboot save pending changes early. Verified web OTA updates now use the same reboot path.
- Faults still save immediately. Each new fault updates one group of eight records in the 64-entry history. The first boot after upgrade migrates existing history. Older firmware cannot read the grouped format.

## Earlier changes through v3.0.2

- Portal subpages now use consistent spacing around the back arrow and parent link, with the current page name in white.

- Grouped the Configuration overview into Behavior & inputs and Controller settings, with compact links and a separate Reset to default settings row.

- Motor current calibration skips a channel with an active motor driver fault. Disconnected position sensors and latched motion faults alone do not block calibration. The portal reports fault details and the measured current change for weak signals.

- Added a Reboot button with confirmation below Save configuration on the Power page. Remote sleep settings now show polling controls directly and omit the Current state section. Saving Power settings selects Wake on Radio even if continuous listening was previously saved.

- Added automatic five-second health checks and recovery for the Revision F CC1101 remote module and its PCA9536 I/O expander, including explicit SPI peripheral reattachment during CC1101 recovery, per-attempt recovery logs, verified restoration of the saved PCA9536 output state, bounded disconnected-device polling, an error-LED suspension flash, and a three-flash remote status indication after recovery.

- Replaced the removed Revision F LED-brightness and RH offset potentiometers with persistent web adjustments, and added independent RH/LH sleepy-eye alignment controls from less open to more open.

- Added a verified shipment factory baseline in a dedicated NVS partition; factory reset now restores shipment-time Wi-Fi credentials, paired remote, manufacturing identity, and electrical calibration instead of preserving later customer changes, while continuing to preserve lifetime statistics.
- Added factory-baseline identity, pairing, calibration, manufacturing data, and Wi-Fi configuration to version 2 controller JSON exports.

- Preserved the provisioned Wi-Fi password through factory reset and re-enabled Wi-Fi so the controller's printed connection QR remains valid.
- Added manufacturing-token shipment finalization to the Calibration page, including read-only portal inspection and an automatic timestamped JSON export after cleanup.
- Shipment finalization now generates and verifies a unique 8-character Wi-Fi password when one has not been provisioned, saves it in the factory baseline, and reports specific cleanup failures in a portal-styled dialog instead of a generic browser alert.
- Expanded shipment cleanup to clear diagnostic records while preserving manufacturing data, paired remote identity, electrical calibration, and Wi-Fi identity/password.
- Added manufacturing-access controller identity provisioning to the Calibration page, with browser-local date defaults, constrained production fields, read-only controller details, confirmation, and permanent one-time locking. Manufacturing underscores are now preserved instead of converted to spaces.

- Added a standalone NIIMBOT B1 Pro USB label generator for two-up 25 x 15 mm controller labels, including Wi-Fi QR, credential, controller identity, preview, calibration, and direct-print modes.

- Shipment-mode JSON exports now include the Wi-Fi password for connection-label recovery, while ordinary exports omit the password from both current configuration and factory-baseline data.

- Fixed factory-baseline SSID reconstruction truncating the controller network name on printed labels, and refined shipment-mode portal actions to prevent text and dialog-button overflow.
- Added `http://controller.local/` to the Wi-Fi credential label so the portal address remains with the unit.

- Unified portal controls, bordered data tables, and color-coded configuration navigation; redesigned Wi-Fi and LED settings, moved sleepy-eye alignment into Pop-up behavior, and fixed Calibration failing to load when a pop-up timing table had no samples.

- Added a manufacturing-only, RAM-backed Wi-Fi override on the Calibration page that keeps the portal active with the light switch in HEAD or HOLD and always clears on restart or power loss.

- Added human-readable, versioned JSON controller-data exports from the Controller information and Diagnostics portal pages, including browser time, identity, configuration, calibration, statistics, errors, remote details, and live health data without exporting the Wi-Fi password.

- Restored the classic Revision F build target by correcting its board-profile path.
- Removed obsolete production-main backup, PlatformIO boilerplate, and unreferenced legacy verification harnesses.
- Removed the obsolete first-generation embedded portal script that was no longer served.
- Removed stale demo and version suffixes from the active portal source, symbols, CSS classes, and asset routes.
- Replaced completed Wi-Fi and multi-board planning documents with current architecture, behavior, build, and product documentation.

- Added identity-preserving factory reset from the Configuration danger zone and a 10-second light-switch-OFF debug-button hold; reset clears pop-up timing calibration, configuration, errors, and pairing while retaining lifetime statistics, battery and motor-current calibration, manufacturing data, and Wi-Fi ID/password.
- Moved the RH/LH pop-up time-to-go-down calibration tables and plot from advanced pop-up settings to the Calibration page.
- Clarified the Wi-Fi disable warning and removed redundant identity-management text from the Wi-Fi settings page.
- Renamed the portal's Inputs and remote page to Remote inputs, added a raw remote-signal indicator, and limited button highlighting to frames from the paired remote.
- Fixed the Calibration timing plot, added staged row/table deletion with explicit controller saving, and prevented raw or unpaired remote wake activity from extending the awake idle timeout.
- Improved staged timing-table deletion with muted rows and Undo, and strengthened remote-module sleep LED shutdown with per-LED writes and verified readback diagnostics.
- Added build-specific ETag revalidation for the portal JavaScript so navigation no longer retransmits the full application script while still refreshing it after firmware updates.
- Added a manufacturing-only guided motor-current calibration page with independent RH/LH tests, configurable resistance and duration, DMM-based scale calculation, and persisted two-channel saving.
- Added the manufacturing-only guided battery-voltage calibration page with live readings, removable DMM/controller samples, least-squares A/B calculation, manual adjustment, and persisted saving.
- Reworked the Calibration page with live voltage and read-only electrical calibration values; manufacturing procedure links now require a shared, persistent browser-access cookie and calibration writes enforce the same access check.
- Restyled the Diagnostics page and added a persisted remote-module-installed toggle that automatically enables when remote hardware is detected and suppresses absent-module health faults when disabled.
- Reworked the Configuration navigation into a full-width list with corrected SVG icons, clearer descriptions, and responsive navigation rows.
- Simplified disconnected portal pages with a compact controller-unavailable state and clearer recovery guidance.
- Restyled the portal Statistics page with compact lifetime metrics, an RH/LH movement comparison table, and grouped local and remote input counters.
- Reworked the portal Safety page around confirmed headlight overrides, a persisted pop-up timeout, and protected collapsible motor-stall settings; removed duplicate override controls from the Pop-up behavior and Inputs pages.
- Reworked and restyled the portal Pop-up behavior page with a fixed-position selector, protected advanced sensing settings, and live RH/LH timing tables with a scatter plot.
- Added inline `ms` and `µs` unit labels to the advanced Pop-up behavior timing inputs.
- Added persisted, independently configurable stable-HEAD and stable-OFF light-switch qualification delays, exposed them in the portal, and moved stall-protection controls out of the Pop-up behavior page for later placement on Safety and faults.
- Restyled the Wi-Fi configuration page with controller identity details, a confirmed disable flow, and an optional persisted network password with reveal and validation controls.
- Renamed the manufacturing page's board-revision label and added responsive diagnostic cards, improved empty states, current/previous boot-cycle sections, and a confirmed clear-errors action to the portal Errors page.
- Added a live A/B/C/D remote-control portal page with duplicate-capable action assignments, signal/button feedback, persisted no-action support, and a guided 15-second EV1527 pairing flow.
- Simplified the portal header, restyled the version badge, and clarified the firmware-update description.
- Moved the centered portal firmware version to the main page's top-right header, removed the redundant connection strip, and refined the Statistics and Diagnostics cards.
- Added a zero-prompt Wi-Fi flashing script that builds a fresh release bundle and updates a bench-mode controller through the dedicated `Wi-Fi ESP32` adapter.
- Extended Wi-Fi upload verification waits and post-reboot build-timestamp checks so slower flash verification does not produce a false timeout or accept an unchanged `dev` build.
- Accelerated OTA flash read-back verification with larger yielded reads and correctly cleared the active update session after successful verification.
- Added repeatable Wi-Fi flasher `--env` selection for faster board-specific development bundles.
- Replaced the portal's static diagnostic-state and controls panels with passive live board-health checks, and removed the ambiguous per-page Live badge.
- Added an overall Diagnostics health summary and board serial, current/total runtime, and manufacture-date age details; clarified remote, position-sensing, and pop-up lockout labels.
- Grouped each pop-up's motor-driver, position-sensing, and firmware-state health checks under one RH/LH section.
- Kept the RH and LH pop-up health groups together by moving illumination and runtime-error checks above them.

- Added native host tests for the Wi-Fi activation policy, covering qualification boundaries, policy priorities, restart behavior, HEAD/HOLD transitions, and `millis()` rollover arithmetic.
- Added bench-mode-only web firmware updates for Revision F ESP32-S3 using the existing multi-board release ZIP, with automatic target selection, streamed writes, SHA-256 and flash read-back verification, timeout handling, and guarded restart/power paths.
- Scoped production Wi-Fi and web OTA support to Revision F ESP32-S3; classic Revision F remains a non-production build target with network features compiled out.

- Added the Revision F local Wi-Fi service portal with captive DNS, mDNS, compiled-in responsive dark styling, and statistics, manufacturing, error, and diagnostic status pages.
- Added persistent Toggle-button press statistics to the Wi-Fi portal and serial statistics output.
- Allowed verified web firmware updates at normal vehicle voltage and simplified the firmware update page.
- Reordered the main portal navigation and renamed Manufacturing to Controller information.
- Centered the Statistics icon in its main portal navigation card.
- Fixed portal page loading, moved hardware readings out of the network task, simplified the header, and added `controller.local` access.
- Added focused portal configuration pages for pop-up behavior, remote inputs, safety, power, bench mode, calibration, and Wi-Fi status, with persisted changes routed through a bounded main-context command queue.
- Added configuration icons, styled safety confirmations, a segmented sleepy-eye position selector, persisted reboot-delayed Wi-Fi disable control, and enabled Revision F motor stall protection by default.
- Refactored input processing so bench mode continues sampling inputs without executing movement actions and centralized logical light-switch state for motion, diagnostics, and Wi-Fi policy.
- Added structured manufacturing, error-log, diagnostic-state, statistics, and Wi-Fi status APIs for the future web portal.

- Connected the Revision F ESP32-S3 paired EV1527 keyfob buttons to the four configurable remote-input actions, with input detection during pop-up movement and frame-processing timing diagnostics.
- Revision F ESP32-S3 now selects one remote receiver at boot: the new CC1101 module takes priority, with the legacy PCF8574 remote expander used as fallback.

### Revision F

- Added the initial classic-ESP32 Revision F firmware target, continuing Revision E behavior with the revised board pinout.
- Added the Revision F ESP32-S3 target with its remapped GPIOs and a temporary 10-second automatic deep-sleep timeout for hardware bring-up.
- Configured Revision F for its single hotspot temperature sensor; the Revision E ambient sensor is not present.
- Temporarily suppressed Revision F temperature-sensor malfunction errors for initial board bring-up while retaining sensor detection and readout.
- Added dual TCA6408A support for local buttons and LEDs at `0x20` and fault/debug inputs at `0x21`, including safe inactive LED output initialization.
- Added Revision F ESP32-S3 external remote-module bring-up: PCA9536 troubleshooting I/O, bounded CC1101 SPI identification, connection reporting, and automatic status-LED indication when both devices are present.
- Added EV1527 remote reception and persistent one-button pairing for the Revision F CC1101 module, with pair-button/serial activation and dedicated pair-LED feedback.
- Widened the CC1101 EV1527 receive bandwidth to improve range with frequency-tolerant 433.92 MHz SAW keyfobs.
- Corrected the CC1101 EV1527 receiver center frequency from 433.00 MHz to 433.92 MHz.
- Added remote-module receive indicators: GDO2 shows raw RF carrier activity, the debug LED flashes for valid EV1527 frames, and the status LED blinks for frames from the paired transmitter.
- Rate-limited decoded-frame LED feedback while signals are being captured and raised the CC1101 carrier-sense threshold to reduce GDO2 noise-floor indication.
- Increased decoded-frame LED feedback speed while preserving the existing on/off duty pattern.
- Added an awake-mode GDO0/shared-wake pulse timing test and a board-configured 100 ms target interval for future CC1101 Wake-on-Radio operation.
- Added a live CC1101 RSSI, carrier-sense, and clear-channel diagnostic for investigating continuously asserted carrier detection.
- Switched CC1101 carrier sensing from its insufficient absolute threshold to a 14 dB relative RSSI-rise threshold without reducing receiver gain.
- Extended the carrier-sense diagnostic with CC1101 configuration readback and physical GDO2 output-state sampling.
- Added an awake CC1101 Wake-on-Radio diagnostic using the board-configured 100 ms sampling target, with GDO0 wake-pulse measurement and automatic continuous-RX restoration.
- Added a serial timing test for measuring remote-module PCA9536 I2C and CC1101 SPI transaction latency.
- Moved Revision F battery sensing to GPIO25 with its 1 MOhm/100 kOhm divider and kept the sleepy-eye knob on native GPIO26 ADC input.
- Added a dedicated DRV8873 motor-driver type and Revision F current-sense configuration; firmware overcurrent shutdown defaults off while hardware nITRIP regulation remains active.

### Tooling

- Added the custom ESP32-S3 esptool package's `intelhex` runtime dependency to verification and release runners so clean GitHub environments can build release bundles reliably.
- Pinned the PlatformIO Espressif 32 platform to 6.10.0 so fresh local and GitHub Actions builds use the supported Arduino core instead of silently upgrading to an incompatible major version.
- Added a Plotly serial diagnostic viewer for switch and motion tests; generated plots are ignored by Git.
- The diagnostic viewer can now request saved tests directly from a controller over a serial port.

### Firmware

- Increased the default Revision F ESP32-S3 automatic deep-sleep timeout from 10 seconds to 15 minutes.
- Removed the persisted forced bench-mode override and its portal and serial controls; bench mode is now selected only from the measured supply voltage.
- Reworked the portal Power page with a days/hours/seconds controller sleep editor and a readable total delay summary.
- Added persisted Power-page controls for the remote receiver sleep mode, WOR polling and receive timing, radio calibration frequency, two-stage timing and wake qualification, and calibrated initial/long-term range profiles, plus live remote-sleep status.
- Expanded initial and long-term remote carrier thresholds to configurable -74 through -54 dBm values in 1 dB steps, and added the compact themed number steppers from the latest configuration demos to every numeric portal field.

- Added 200 ms continuous qualification for Revision E fault-expander signals; pending motor and sensing faults temporarily inhibit only the affected pop-up, while confirmed faults retain the existing latched lockout and error reporting.
- Added a persisted sleepy-eye position override so installations without the manual control module can use a fixed synchronized position through the serial app commands.
- `finalizeForShipment` now clears both RH/LH pop-up timing calibration tables while preserving manufacturing data and electrical calibration.
- Enabled Revision E firmware stall protection at 5.0 A, with the existing 200 ms startup blanking and 200 ms sustained-overcurrent qualification times.
- Added persisted `printMotorStallProtection` and `writeMotorStallProtection` commands for inspecting and changing the shared RH/LH Revision E runtime stall settings.
- `testMotorCurrent` now reports individual 1 ms startup samples through 99 ms, followed by timestamped 100 ms window extrema, and includes timestamped overall extrema in each motor summary.
- Corrected the RX480 remote inputs to active-high operation, so their assigned actions trigger when the receiver output goes HIGH on a button press instead of when it returns LOW on release; release-trigger behavior could repeatedly retrigger pop-up movement.
- LED brightness potentiometer adjustments now apply immediately while illumination ON/OFF transitions retain their smooth fade.
- Sleepy-eye mode is now saved before sleep or shutdown and restored on startup, including its indicator LED, without moving either pop-up.
- Increased the default automatic deep-sleep timeout for both Revision E targets from 30 seconds to 15 minutes.

## Older releases

### `v2.2.0` - 2026-08-18

#### Firmware

- Disabled firmware stall/overcurrent shutdown while retaining the DRV8243 hardware protections and separate motor-fault reporting.

### `v2.1.0` - 2026-08-15

#### Firmware

- Added the protected, service-only `finalizeForShipment` workflow, which clears manufacturing-test errors, all statistics, and bench configuration while preserving manufacturing data and calibration, then enters read-only serial maintenance mode until power is disconnected.
- Added the `readPotValues` serial command so applications can read RH offset and LED-adjust potentiometer values while tuning the hardware.
- Fixed the Revision E PlatformIO board define so the normal Revision E environment selects the DRV8243 board configuration.
- Added `calibrateMotorCurrent rh|lh|both [duration_ms]` measurement output and `saveMotorCurrentCalibration <rh|lh> <scale> <offset_a>` for app-calculated, per-motor persisted current-sense corrections. Measurement duration remains configurable and RH/LH operate sequentially for a shared bench resistor.
- Added `testMotorCurrent [duration_ms]` for sequential RH/LH vehicle current checks with 100 ms calibrated-current samples and per-motor summaries.
- Added `printMotorCurrentCalibration` to report the active RH/LH current-sense corrections to the app.
- External remote-input expander disconnect detection is much faster, so a missing or unplugged expander no longer stalls the main loop for several seconds.
- Runtime remote-expander disconnect handling was smoothed further, making disconnect detection effectively unnoticeable during normal operation.
- Bench mode now still detects whether the external expander is connected for diagnostics, while remote inputs remain inactive in bench mode.
- The `readTemperature` serial command now prints `Not Connected` when the LM75 temperature sensor is missing, and startup logs a `TEMP_SENSOR_MALFUNCTION` error in that case.
- Toggle button X4 also winks when sleepy eye mode is ON
- Firmware now supports separate compile-time board targets for Pop-up Controller V10 Revision C and Revision E, with board-specific config headers and PlatformIO environments.
- `printBuildInfo` and startup logs now expose the compile-time board target so future app-side firmware selection can use a stable board identity.
- Added temporary Revision E bring-up firmware with an ADS7138 internal-expander startup check, avoiding the old POWER_ON latch path.
- Added a Revision E RH motor-current verification pass that samples before, during, and after a full-speed motor run.
- Added initial Revision E DRV8243 motor-driver infrastructure with safe-start duty handling and board-gated setup/update hooks.
- Added a pop-up motor adapter layer so shared pop-up movement logic can target either the Revision C `MotorController` path or the Revision E DRV8243 path.
- Added Revision E fault-expander input support so the BH and toggle buttons can use TCA6408A inputs while Revision C keeps direct ESP32 GPIOs.
- Added board capability flags and made power/latch helpers board-aware so Revision E does not use Revision C-only latch behavior.
- Renamed board pin configuration around power, wake, direct buttons, and DRV8243 sleep control so unavailable or repurposed pins are represented by their actual hardware function.
- Enabled the Revision E RH pop-up offset potentiometer on ADS7138 channel 2 and assigned the LED-adjust potentiometer to channel 3, matching the physical board labels.
- Added named Revision E fault-expander channel mappings and a service API for reading motor, sense, and illumination fault signals.
- Moved battery-voltage divider scaling into board-specific hardware config, preserving Revision C's 22k/2k scale and adding Revision E's 100k/10k scale.
- Restored startup battery-voltage readout, startup summary logging, and the shared bench-mode loop guard using board-specific battery scaling.
- Restored production input registration, debug-button registration, remote-input registration, and external expander runtime detection in the shared bring-up main.
- Restored runtime statistics updates and serial command processing in the shared bring-up main.
- Idle power-off serial commands now report unsupported board features explicitly on boards without idle power-off support, and `printEverything` reflects unsupported idle power-off and missing temperature sensors more clearly.
- Refactored temperature monitoring around hotspot and ambient sensor roles, preserving Revision C hotspot LM75 behavior and adding Revision E TMP112 ambient/hotspot support.
- Restored Revision C power-latch setup and idle power-off checks in the shared main, and Revision E now reuses the stored idle timeout for automatic deep sleep with GPIO 13 LOW wake-up outside bench mode.
- Added polling-based Revision E fault-expander reporting for motor, sensing, and illumination faults, plus a `readFaults` serial command.
- RH/LH motor and sensing faults now latch the affected pop-up motor disabled until `clearErrors` or a power cycle, matching the existing timeout recovery flow.
- Revision E now primes the shared DRV8243 `nSLEEP` wake/reset pulse during motor setup so startup fault polling does not latch false motor faults before the first movement.
- Digital LED control for the INPUT, STATUS, and ERROR LEDs is now polarity-aware per board revision, so shared LED logic works correctly on both Revision C and active-low Revision E hardware.
- Added persisted `printIlluminationFaultReporting` and `writeIlluminationFaultReporting <true|false>` serial commands so illumination fault reporting can be disabled on boards installed without external LED modules.
- Added a `forceSleep` serial command that immediately enters deep sleep on boards with deep-sleep wake support, such as Revision E.
- Switched the temporary Revision E bring-up firmware to an input-verification harness that registers normal inputs without updating pop-up motion.
- Removed the fixed 300 ms serial startup delay from the shared firmware startup path and renamed the remaining startup banner away from temporary integration-test wording.
- Added a `pop-up-controller-v10-rev-e-esp32-s3` PlatformIO target and board-config template for an ESP32-S3 Revision E variant using native USB CDC on GPIO19/GPIO20.
- Enabled the RH pop-up offset potentiometer and fault-expander interrupt GPIO in the Revision E ESP32-S3 board configuration.

#### Tooling

- The GitHub release workflow was updated to use Node 24 compatible action versions.
- Release bundle export now builds Rev C, Rev E, and Rev E ESP32-S3 firmware into one manifest-driven archive with per-board chip metadata and manual flashing commands.

#### Documentation

- Added manufacturing finalization documentation describing the preserved calibration/identity data, cleared runtime data, read-only inspection mode, and full-NVS erase command.
- Added a planning document for future multi-board firmware support using separate board-specific builds packaged into one app-consumable release archive.
- Added a board-aware firmware architecture note describing the shared-main, capability-flag, and low-level-adapter direction for multiple board configurations.
- Updated the multi-board firmware plan to reflect the initial Revision C/Revision E implementation scaffold and the recommended next steps.
- Added a Revision E hardware verification checklist for first-board bring-up.
- Added a Revision E main-porting checklist covering old-main behavior, Revision E power exclusions, and board-specific follow-up work.
- Expanded the Revision E porting checklist into a multi-board checklist covering board targets, PlatformIO environments, app identity, and multi-image release bundles.
- Clarified the Revision E porting checklist to keep fault-expander monitoring polling-based for now and to document side-specific latched motor-disable behavior for timeout, sense-fault, and motor-fault conditions.
- Updated build and flashing docs for multi-board PlatformIO environments, ESP32-S3 upload examples, and manifest-based release bundles.
- Integrated CC1101 Wake-on-Radio preparation with the controller deep-sleep path, including remote-module LED shutdown and retained-high SPI chip select.
- Increased the awake CC1101 relative carrier threshold to 14 dB and made remote-module sleep LED shutdown atomic and read-back verified.
- Reduced CC1101 deep-sleep polling to once per second, added an approximately -54 dBm absolute WOR carrier threshold using the maximum documented LNA and DVGA gain restrictions, and reduced synthesizer calibration to every fourth wake to lower power and suppress false wakes.
- Extended `testRemoteWor` to 15 minutes with compact ten-second activity buckets for investigating intermittent RF wake events.
- Added a persistent deep-sleep wake counter to `getRemoteModule` for unattended wake testing without relying on visual or USB indications.
- Added configurable Revision F ESP32-S3 two-stage remote sleep: an initial approximately -60 dBm range profile with paired-remote/physical-input wake qualification, followed by the approximately -54 dBm long-term profile at an RTC-timed deadline that unqualified wakes do not reset.
- Added explanatory descriptions to the Pop-up behavior controls and a live controller idle-time countdown to the Power page.
