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
- saved diagnostic test records
- all statistical counters, including boot, runtime, cycle, movement, input, and RH/LH error counters
- bench configuration for fault reporting, remote inputs, sleepy-eye behavior, pop-up runtime tuning, and idle shutdown
- RH/LH pop-up timing calibration tables (both RAM copies and stored NVS data)
- latched runtime motor faults and the error LED

On Wi-Fi boards, a valid password must be provisioned before finalization. The Calibration page exposes **Finalize for shipment** while manufacturing access is active. After the cleanup succeeds, the browser automatically downloads a timestamped JSON export of the cleaned state.

After completion, the firmware enters a RAM-only read-only maintenance mode. Runtime input handling, pop-up updates, fault polling, LED updates, statistics updates, automatic shutdown, reboot, power-off, and write commands are disabled. Read-only serial commands remain available for final inspection, including `printEverything`, calibration print commands, `printErrors`, and `printStatisticalData`. An already-running Wi-Fi portal remains available for read-only inspection and repeated exports until power is disconnected.

The command does not power the board off. Disconnect the board's power manually after inspection. This prevents the normal shutdown path from writing any cleared runtime state back to NVS.

The maintenance mode is not persisted. A reboot returns the firmware to normal operation with the cleaned NVS state.

## Erase all NVS

The separate hidden `clearAllNvs <password>` command erases the complete NVS partition, including manufacturing data and all calibration data, then reboots. It is intended only for service or development use.
