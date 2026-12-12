# Calibration

The controller stores several useful calibration and configuration values in non-volatile storage.

## Battery Voltage Calibration

Battery voltage readings can be calibrated with stored `a` and `b` constants so the reported battery value better matches the real system voltage.

## Pop-up Timing Calibration

The firmware can store pop-up timing data as a function of battery voltage.

That timing data is especially useful for sleepy-eye positioning, because the expected travel time changes with supply voltage.

## Persistent Runtime Configuration

The firmware also stores some behavior-related settings, including:

- idle auto-power-off timeout
- sleepy-eye safety behavior
- remote-input safety behavior
- remote-input pin mapping
- pop-up sensing and state-persistence timing values

## Where Calibration Data Lives

These values are stored in ESP32 non-volatile storage so they survive power cycles.

## Manufacturing Portal Access

The portal always shows the live battery voltage, stored electrical calibration constants, and learned RH/LH pop-up time-to-go-down tables and plot. Guided calibration procedures are hidden unless the browser has the manufacturing-access cookie.

Timing-table row deletions and full-table clearing are staged in the browser. They are written to the controller only after **Save to controller** is selected; refreshing or leaving the page discards unsaved edits.

Open the following path once from the manufacturing browser to enable those procedures for one year:

`/manufacturing/unlock?key=iKnowWhatImDoing`

The same key is compiled into every board. Because controller portals use the same local origin, the manufacturing browser remains enabled when moving between boards. Open `/manufacturing/lock` to remove the cookie.

The procedure routes and calibration write action verify the cookie server-side. This is an accidental-use barrier for manufacturing tooling, not strong authentication.

### Battery voltage procedure

The manufacturing-only battery voltage page captures the controller's uncorrected voltage alongside a DMM reference reading. Two or more measurements at different voltages calculate the scale and offset with least-squares linear regression. The calculated constants can be adjusted manually before they are saved to NVS.

## Related Pages

- [Behavior](behavior.md)
- [Serial Commands](firmware/serial-commands.md)
- [Build and Flash](firmware/build-and-flash.md)
