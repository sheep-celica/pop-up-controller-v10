# Firmware Architecture

This page describes the current production firmware structure. The project builds one shared codebase for several board profiles; board differences are selected at compile time rather than maintained as separate firmware forks.

## Entry Point And Runtime

[src/main.cpp](../../src/main.cpp) is an orchestration layer. `setup()` initializes power and motor-driver safety state first, then serial logging, I2C, remote hardware, I/O expanders, pop-up control, LEDs, inputs, controller mode, temperature sensing, and Wi-Fi.

Each `loop()` iteration:

1. refreshes expander state and samples inputs
2. handles the debug button where supported
3. restricts shipment-finalization mode to Wi-Fi shutdown and serial commands
4. updates remote and Wi-Fi services
5. runs input actions, motion, diagnostics, remote registration, and idle-power handling outside bench mode
6. updates indicators, statistics, and serial commands

Bench mode still samples inputs and updates status, but it does not execute movement actions.

## Board Selection

[include/board_config.h](../../include/board_config.h) includes exactly one profile from [include/boards](../../include/boards), selected by the PlatformIO environment. A profile owns board identity, pins, electrical polarity, I2C addresses, analog scaling, driver selection, and capability flags.

Shared services should branch on capabilities such as `HAS_POWER_LATCH`, `HAS_DEEP_SLEEP_WAKE`, `HAS_FAULT_EXPANDER`, or `HAS_WIFI`. Revision checks belong only in low-level code that must select an incompatible concrete implementation.

Supported build targets are documented in [Build and Flash](build-and-flash.md). Revision F ESP32-S3 is the only production target with Wi-Fi and web OTA enabled; the same public APIs compile as no-ops on targets without those capabilities.

## Service Boundaries

- [src/services/pop_up_control](../../src/services/pop_up_control) owns high-level movement, sleepy-eye behavior, and timing calibration.
- [src/services/inputs](../../src/services/inputs) samples local and remote inputs and translates them into product actions.
- [src/services/io](../../src/services/io) owns board-facing I2C, expanders, motors, LEDs, power, and the Revision F remote module.
- [src/services/diagnostics](../../src/services/diagnostics) owns customer diagnostic modes and persisted diagnostic results.
- [src/services/logging](../../src/services/logging) owns logs, errors, manufacturing data, and lifetime statistics.
- [src/services/maintenance](../../src/services/maintenance) owns factory reset and shipment finalization.
- [src/services/commands](../../src/services/commands) parses serial input and adapts it to service APIs.
- [src/services/wifi](../../src/services/wifi) owns Wi-Fi policy, identity, captive networking, the web portal, its bounded main-context command queue, and OTA updates.
- [src/helpers](../../src/helpers) contains lower-level motor, braking, ADC, and pop-up primitives.

Command handlers and portal routes should validate their transport-specific input and format responses, while reusable behavior and persistence remain in the owning service.

## Concurrency

The motor and input loop remains on the Arduino main task. On supported boards, the Wi-Fi service owns radio, DNS, mDNS, and HTTP processing in a background task. Portal reads use service snapshots; mutations that affect controller state are submitted through a bounded command queue and executed from the main firmware context.

OTA is streamed into the inactive application partition. While an update session is active, ordinary restart, shutdown, and sleep paths are inhibited. Target identity, size, upload digest, and flash read-back digest must pass before activation.

## Persistence

Persistent state is intentionally owned by the relevant service rather than by command or portal code. NVS includes settings, calibration, timing tables, statistics, error history, diagnostic results, manufacturing data, remote pairing, power configuration, and Wi-Fi identity/configuration.

Reset behavior is not uniform: shipment finalization clears statistics, errors, diagnostics, customer configuration, and learned timing, then records manufacturing identity, electrical calibration, paired remote identity, and provisioned Wi-Fi credentials in a dedicated factory NVS partition. Factory reset preserves the current lifetime statistics, erases operational NVS, restores the shipment baseline, and then restores those statistics. The service-only full NVS erase clears both operational data and the factory partition. Destructive erase flows must restart directly with `ESP.restart()` because normal reboot and power helpers save state before exiting.

## Release Packaging

[scripts/build_info.py](../../scripts/build_info.py) resolves version metadata, [scripts/pio_build_info.py](../../scripts/pio_build_info.py) injects it into PlatformIO builds, and [scripts/export_flash_bundle.py](../../scripts/export_flash_bundle.py) creates the manifest-driven multi-board release archive. Bundle structure, target selection, OTA validation, and manual recovery are documented in [Build and Flash](build-and-flash.md).

## Verification

All board environments must compile after shared firmware changes. Hardware-independent behavior belongs in the native Unity suite under [test](../../test). Motion, sleep, radio, electrical calibration, and fault behavior still require targeted bench or in-car smoke testing.
