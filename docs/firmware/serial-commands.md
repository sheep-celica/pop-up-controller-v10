# Serial Commands

The controller exposes a serial command interface at `115200` baud.

In normal use, this interface is mainly there so the [Pop-up Controller V10 Application](https://github.com/sheep-celica/Pop-up-controller-V10-Application) can communicate with the controller.

## Important Behavior

- commands are line-based
- commands are only processed while the pop-ups are idle
- the interface is useful for diagnostics, configuration, and manufacturing/service tasks
- `help` prints the currently registered command list

## Temporary Revision E ESP32 bench diagnostics

The diagnostic build waits two seconds before starting Wi-Fi in bench mode. After a brownout reset it keeps Wi-Fi suspended until explicitly resumed. These commands require bench mode and the `POPUP_CONTROLLER_WIFI_BENCH_DIAGNOSTICS` build flag.

- `benchWifi status` prints reset reason, application slots, flash information, image size and heap usage.
- `benchWifi resume` releases brownout suspension for this boot. The normal Wi-Fi settings still apply.
- `benchWifi app0` selects the first application slot and reboots only when running from the second slot with matching application hashes and no pending or active OTA update.

## Information And Status

- `help`: prints the full list of available commands
- `printEverything`: prints a broad status dump including manufacturing data, statistics, calibration, errors, temperature, battery voltage, board-supported power features, and fault-reporting configuration
- `printBuildInfo`: prints firmware version, build timestamp, board id, and board display name
- `printStatisticalData`: prints live counters, including movement statistics still waiting for the 30-second idle save
- `printErrors`: prints the stored error log
- `printDiagnosticTests`: prints the latest completed [Diagnostic Recorder](diagnostic-tests.md) session as CSV
- `readBatteryVoltage`: reads and prints the current battery voltage
- `readPotValues`: reads the RH offset and LED-adjust potentiometers. The machine-readable `POT_VALUES` response includes voltage and derived values for application use.
- `readTemperature [hotspot|ambient|all]`: reads temperature by sensor role. With no argument, reads the hotspot sensor for compatibility. Unsupported or missing sensors are reported explicitly.
- `readFaults`: prints the current fault-expander state, including unsupported, disconnected, inactive, active, and reporting-disabled fault states
- `getControllerStatus`: prints `RUNNING` or `BENCH MODE source=low_voltage`
- `getExternalExpander`: prints the detected external expander address or `Not Connected`
- `getRemoteModule`: reports Revision F ESP32-S3 external remote-module, PCA9536, and CC1101 connection status, the CC1101 identification bytes, EV1527 frame-processing timing (last/average/maximum), the persistent count of boots from deep sleep, and two-stage remote-sleep state
- `pairRemote`: starts a 15-second EV1527 pairing window. Pressing any keyfob button pairs its 20-bit transmitter ID, which covers all four buttons.
- `testRemoteModuleTiming [samples]`: measures PCA9536 I2C input-read and CC1101 SPI status-read transaction times. Defaults to 100 samples and accepts 1-1000.
- `testRemoteWakeSignal [duration_seconds]`: temporarily routes active-low CC1101 carrier sense to GDO0 and measures LOW-pulse timing on the shared ESP32 wake input. Defaults to 10 seconds and accepts 1-30.
- `testRemoteCarrierSense [duration_seconds]`: samples CC1101 RSSI, carrier-sense, and clear-channel status every 10 ms and prints 250 ms summaries. Defaults to 10 seconds and accepts 1-30.
- `testRemoteWor [duration_seconds]`: exercises CC1101 Wake-on-Radio at the board-configured interval while the ESP32 remains awake, measures active-low remote wake pulses, and restores continuous EV1527 reception. Defaults to 15 seconds and accepts 1-900; tests longer than 30 seconds report ten-second buckets.
- `getIdleTimeToPowerOff`: prints the current idle shutdown timeout in seconds. Revision C uses it for auto power-off, while Revision E uses it for automatic deep sleep.

## Motion And Interactive Control

- `wink <rh|lh|both>`: winks the selected pop-up or both pop-ups. During a wink, each side accepts up to two additional winks by default. In the Wi-Fi portal, **Pop-up behavior > Wink queue** saves a limit of 0 to 5 per side. Lowering the limit drops excess pending winks. Turning off the queue or setting the limit to zero clears pending winks and lets the active wink finish. The sides run independently. If one side is full, a request for both still adds a wink to the other side when possible.
- `toggle <both>`: toggles both pop-ups between up and down
- `toggleSleepyEyeMode`: toggles sleepy-eye mode on or off
- `forceSleep`: immediately enters deep sleep on boards that support it, such as Revision E. Unsupported boards reject the command.
- `reboot`: reboots the controller

## Calibration

- `printBatteryVoltageCalibration`: prints the stored battery-voltage calibration constants
- `writeBatteryVoltageCalibration <a> <b>`: stores new battery-voltage calibration constants
- `printPopUpTimingCalibration [rh|lh|both]`: prints the stored pop-up timing calibration table for one or both sides
- `savePopUpTimingCalibration [rh|lh|both]`: forces the current timing calibration table to be saved to NVS
- `clearPopUptimingCalibration`: clears both stored pop-up timing calibration tables

## Runtime Configuration

- `printAdjustments`: prints the saved illumination brightness and RH/LH sleepy-eye offsets
- `writeAdjustments <brightness_percent> <rh_offset_ms> <lh_offset_ms>`: saves illumination brightness (`0..100`) and independent sleepy-eye alignment offsets (`-50..50`; negative is less open and positive is more open). On Revision E, this updates the stored software values without switching the source selected in the portal.

- `printPopUpMinStatePersistMs`: prints the current pop-up state-persistence filter value
- `writePopUpMinStatePersistMs <milliseconds>`: sets the pop-up state-persistence filter value
- `printPopUpSensingDelayUs`: prints the current sensing settle delay
- `writePopUpSensingDelayUs <microseconds>`: sets the sensing settle delay used before reading pop-up state
- `printSleepyEyeModeWithHeadlights`: prints whether sleepy-eye mode is allowed while headlights are active
- `writeSleepyEyeModeWithHeadlights <true|false>`: allows or blocks sleepy-eye mode while headlights are active
- `printSleepyEyePositionOverride`: prints whether the fixed sleepy-eye position is enabled and its configured `0..6` position
- `writeSleepyEyePositionOverride <true|false> <0-6>`: enables or disables a fixed sleepy-eye position. When disabled, the physical position potentiometer is used.
- `printRemoteInputsWithHeadlights`: prints whether remote inputs are allowed while headlights are active
- `writeRemoteInputsWithHeadlights <true|false>`: allows or blocks remote inputs while headlights are active
- `printIlluminationFaultReporting`: prints whether illumination fault reporting is enabled
- `writeIlluminationFaultReporting <true|false>`: enables or disables illumination fault reporting for boards with the fault expander
- `printRemoteInputPins`: prints the current remote-input pin mapping
- `setRemoteInputPins <input1> <input2> <input3> <input4>`: remaps the four remote inputs to unique positions `1..4`
- `writeIdleTimeToPowerOffSeconds <seconds>`: sets the idle shutdown timeout. Revision C uses it for auto power-off, while Revision E uses it for automatic deep sleep.

## Errors, Statistics, And Service Data

- `clearErrors`: clears stored error log entries, clears latched timeout/fault movement lockouts, and clears the error LED
- `clearDiagnosticTests`: clears the completed diagnostic recording from RAM when the recorder is idle
- `calibrateMotorCurrent <rh|lh|both> [duration_ms]`: measures the selected Revision E/Revision F motor current channels without saving corrections, prints uncalibrated 100 ms samples, and emits `MOTOR_CAL_RESULT` data for the app. The default measurement duration is 1500 ms; the optional duration applies per motor. The `both` workflow runs RH and LH sequentially and explicitly keeps the inactive output in coast/Hi-Z so one shared bench load can remain connected.
- `saveMotorCurrentCalibration <rh|lh> <scale> <offset_a>`: applies and persists one app-calculated current-sense correction immediately. The command does not activate a motor.
- `printMotorCurrentCalibration`: prints the currently active RH/LH scale and offset values without activating a motor.
- `testMotorCurrent [duration_ms]`: runs RH and LH sequentially, explicitly keeps the inactive output in coast/Hi-Z, and samples calibrated current every 1 ms. After each motor stops, it prints individual samples for `t_ms=0` through `99`, followed by 100 ms window records beginning at `t_ms=100` that contain a representative sample and that window's minimum/maximum values and timestamps. Per-motor summaries include the overall average, minimum/maximum, and their timestamps. The default duration is 2000 ms per motor and the maximum is 10000 ms.
- `printMotorStallProtection`: prints whether firmware stall protection is supported and, on Revision E, its active enabled state, current threshold, sustained-overcurrent duration, and startup blanking time.
- `writeMotorStallProtection <true|false> <current_a> <duration_ms> <startup_blanking_ms>`: validates, applies, and persists the shared RH/LH Revision E stall-protection configuration. Both pop-ups must be idle or locked out. Current must be 0.5-20.0 A, duration 1-2500 ms, and startup blanking 0-2500 ms.
- `clearStatisticalData <password>`: clears stored statistics after the required password is provided
- `writeManufactureData <manufacture_date> <serial_number> <board_serial> <board_revision> <car_model...>`: writes and locks one-time manufacturing data
- `writeManufactureData` preserves underscores in manufacturing-data fields. The final car-model argument may contain spaces.

## Notes

- command names, arguments, and responses are based on the current firmware
- many of these commands are primarily intended for application use rather than frequent manual entry
- this page can be expanded later with example responses and more precise behavior notes for each command

### `readPotValues` response example

```text
POT_VALUES rh_offset_supported=true rh_offset_volts=1.650 rh_offset_ms=0 led_adjust_supported=true led_adjust_volts=2.475 led_adjust_percent=75.0
RH offset pot: 1.650 V -> 0 ms (-50 to +50 ms)
LED adjust pot: 2.475 V -> 75.0%
```

Applications should parse the line beginning with `POT_VALUES` and ignore unrelated log lines.
