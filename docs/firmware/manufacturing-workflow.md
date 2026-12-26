# Manufacturing Finalization

The firmware provides two hidden, service-only destructive commands for bench and manufacturing work. They are protected by the shared destructive-command password.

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
