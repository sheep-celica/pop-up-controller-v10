# Manufacturing Finalization

The firmware provides two hidden, service-only destructive commands for bench and manufacturing work. They are protected by the shared destructive-command password.

## Portal checks before shipment

After unlocking manufacturing access, open **Configuration** and choose **Manufacturing overview** (`/configuration?production`). The home page has no authoritative role. Configuration waits for `GET /api/configuration` to report `manufacturing_access: true`. The checklist is a snapshot. Reopen it after each procedure. Missing evidence is unavailable. The checklist adds no shipment prerequisites.

| Check | API evidence | How to interpret it | Applicability | Portal destination |
|---|---|---|---|---|
| Identity | `/api/calibration/controller-identity`, `locked` | Complete when locked, pending when unlocked. Verify all fields before irreversible locking. | Standard | `/calibration/controller-identity` |
| Battery voltage | `/api/configuration`, `battery_calibrated` | True indicates recorded calibration, false means pending. Check accuracy independently. | Standard | `/calibration/battery-voltage` |
| Motor current | Configuration RH and LH scales | The pre-shipment test checks for non-default scales. Verify accuracy against bench measurements. | Supported drivers | `/calibration/motor-current` |
| Timing | Configuration `rh_timing` and `lh_timing` | Pending if either table is empty. Review samples on both sides manually. Shipment clears them. | Optional bench check | `/configuration-calibration#timing-calibration-title` |
| Diagnostics | `/api/diagnostics` fault and lockout fields | Review faults and exercise applicable inputs on the bench. No automated pass. | Standard | `/diagnostics` |
| Remote | `/api/diagnostics`, `remote_module_installed` | False means not applicable. Otherwise manually check pairing and button signals via `/api/remote`. | Optional module | `/configuration-inputs` |
| Data export | `/api/export` | Verify the file locally. The browser request cannot establish file retention. | Manual archive | `/manufacturing` |
| Finalization | Configuration `shipment_mode` and `/api/shipment-finalization` status | Active shipment mode marks completion. Otherwise check for failure or pending work. Confirm separately in Calibration. Verify the cleaned export and label before shutdown. | Shipment only | `/configuration-calibration#shipment-finalization-title` |

Firmware checks the manufacturing cookie for identity, electrical calibration pages and actions, the temporary Wi-Fi override, shipment status, finalization and label access. Labels also require shipment mode. Timing edits, diagnostics (including the module installation flag), remote pairing, controller information and export have no manufacturing role check. They remain customer-accessible. The overview does not change those permissions.

## Pre-shipment test

From Manufacturing overview, open **Pre-shipment test** before finalization. Use one browser tab per controller. Opening or restarting the test clears the shared input results. The page checks locked identity fields, recorded battery calibration and each motor current scale. A positive scale other than 1.0 passes. Offsets are ignored. This check cannot establish measurement accuracy.

1. Clear the motor travel area. Normal actions remain enabled. Confirm each action as you test.
2. Start at OFF with both switch inputs inactive. Hold HOLD and HEAD in turn and check both wake indicators. Return to OFF and release the controls. OFF has no wake requirement.
3. Hold RH, LH, BH, Toggle and Sleepy eye toggle individually for at least 100 ms after debounce. Release fully between tests. A red wake result can be retried.
4. Pause at each physical knob position for 200 ms. Software position overrides do not affect this check.
5. Press each paired remote button. Wake passes if the line is LOW at decode or fell within the previous 250 ms while the controls were idle. Each stored pulse counts once. Release the controls and press again if needed. On external-expander systems use the four configured inputs.

The 34 checks are advisory. A system without a remote cannot complete the remote rows. The test observes the shared wake signal while awake and does not exercise deep sleep. The manufacturing-only POST endpoint `/api/manufacturing/test` keeps Wi-Fi on and resets the idle timer until five seconds after polling stops. It leaves the manual override unchanged. Test results are held in RAM. Finalization still requires separate confirmation.

## Configuration feedback

Save compares submitted values with the last acknowledged form. **Accepted** means HTTP 202 from the command queue. The service processes writes later and exposes no per-request persistence result. For Wi-Fi, password and enablement are separate queue entries. After a lost response or partial failure, check the device state before retrying. Wi-Fi disablement takes effect after reboot.

The connection indicator reflects the latest request or browser connection event. Settings stay editable while disconnected. Automatic recovery uses reads only. Browser support and prior interaction determine whether leaving an edited page shows a warning.

## Finalize a board for shipment

Run:

```text
finalizeForShipment <password>
```

This command is intended to run after manufacturing data and electrical calibrations have been saved. It discards any learned pop-up timing samples so the installed controller can learn new timing values in the vehicle.

It preserves:

- locked manufacturing data
- paired remote identity
- the Wi-Fi unique ID and provisioned password
- battery-voltage calibration
- motor-current calibration

It clears:

- the stored error log
- the RAM recording and legacy diagnostic test records
- all statistical counters, including boot, runtime, cycle, movement, input, and RH/LH error counters
- bench configuration for fault reporting, remote inputs, sleepy-eye behavior, pop-up runtime tuning, and idle shutdown
- RH/LH pop-up timing calibration tables (both RAM copies and stored NVS data)
- latched runtime motor faults and the error LED

On Wi-Fi boards, finalization preserves an existing valid Wi-Fi password. If no valid password has been provisioned, the controller generates and verifies a unique 8-character password before cleanup and includes it in the factory baseline. The Calibration page exposes **Finalize for shipment** while manufacturing access is active. After the cleanup succeeds, the browser automatically downloads a timestamped JSON export of the cleaned state.

That shipment-mode export includes the access-point password, including an automatically generated password, so manufacturing can generate a replacement connection label. Ordinary controller exports omit both the live and factory-baseline password and report `password_exported: false`. Shipment exports contain credentials and must be stored as secrets.

After finalization, **Prepare unit label** renders both stickers in the browser using the controller's bundled QR library. The browser submits one 295 x 354 PNG to the [local NIIMBOT service](http://127.0.0.1:17321/) for preview and confirmation. Install the image-capable service on the PC running the browser before updating firmware. The original agent only understands the older form. The image contains the shipment password in text and QR form, so treat it as a secret. The button remains available after reloading the Calibration page while shipment mode is active.

Finalization also writes and verifies a versioned factory baseline in the dedicated `factory_nvs` partition before reporting success. The baseline records manufacturing identity, Wi-Fi identity and password, paired remote identity, remote-module installation, and battery-voltage and motor-current calibration. JSON exports include these factory values. With a valid record, factory reset erases the operational NVS partition, restores this shipment baseline, and restores the lifetime statistics captured immediately before the reset. It does not preserve other values changed later by the customer. Shipment finalization itself still clears statistics, and statistics are not part of the factory baseline.

Older units such as Revision E may have no shipment record. If the record is missing or invalid, factory reset clears customer configuration (including stall protection settings) and both learned timing tables, then enables Wi-Fi. Current credentials, remote pairing, manufacturing identity, electrical calibration, lifetime statistics, stored errors and persistent diagnostic records are retained. The reset does not create a shipment record. Both reset modes restart the controller and discard RAM-only data.

Check the reset description in Configuration before confirming. The portal verifies the mode again before writing. If a write fails, some settings may already have changed. Check the serial log and verify the resulting settings before use.

After completion, the firmware enters a RAM-only read-only maintenance mode. Runtime input handling, pop-up updates, fault polling, LED updates, statistics updates, automatic shutdown, reboot, power-off, and write commands are disabled. Read-only serial commands remain available for final inspection, including `printEverything`, calibration print commands, `printErrors`, and `printStatisticalData`. An already-running Wi-Fi portal remains available for read-only inspection and repeated exports until power is disconnected.

The command does not power the board off. Disconnect the board's power manually after inspection. This prevents the normal shutdown path from writing any cleared runtime state back to NVS.

The maintenance mode is not persisted. A reboot returns the firmware to normal operation with the cleaned NVS state.

## Erase all NVS

The separate hidden `clearAllNvs <password>` command erases both the operational and factory-baseline NVS partitions, including manufacturing data and all calibration data, then reboots. It is intended only for service or development use.
