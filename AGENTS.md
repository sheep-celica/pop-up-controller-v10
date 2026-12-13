# AGENTS.md

ESP32 firmware for the Pop-up Controller V10, primarily a Toyota Celica T18 factory retractor-relay replacement.

## Start Here

Read `README.md`, `docs/firmware/architecture.md`, `src/main.cpp`, `include/config.h`, then the relevant service under `src/services/`. Hardware and firmware details live under `docs/`.

## Working Rules

- Keep changes small and within existing service boundaries. Put hardware constants, timing defaults, pins, thresholds, and NVS names in `include/config.h`.
- For motion changes, inspect inputs, safety behavior, and timing calibration. For persistence changes, inspect every owner of related `Preferences` state.
- Portal code is in `src/services/wifi/portal_*.cpp`. Prefer existing shared styles and components so toggles, fields, sliders, disclosures, tables, and dialogs remain consistent. Add page-specific styles only when a genuine exception is needed and the user approves it.
- Keep `docs/changes-since-last-release.md` current for user-visible behavior, tooling, commands, hardware integration, and documentation changes.

## Serial Commands

Handlers live in `src/services/commands/definitions/`; declare them in `include/services/commands/command_definitions.h` and register them in `src/services/commands/commands_registry.cpp`. Use camelCase names, validate arguments, print `Usage: ...` on invalid calls, and keep reusable business logic in its owning service. Document only public commands in `docs/firmware/serial-commands.md`.

For follow-up input use `request_next_command_line(...)` from `include/services/commands/commands.h`. Reuse the shared password in `include/services/commands/command_passwords.h` for protected destructive commands.

## NVS Safety

`reboot_controller()` and `power_off()` save state before stopping. After a true NVS erase, flush serial and call `ESP.restart()` directly or erased values may be written back immediately.

## Verification

- Build: `C:\Users\Sheep\.platformio\penv\Scripts\platformio.exe run`
- Native tests: `C:\Users\Sheep\.platformio\penv\Scripts\platformio.exe test -e native`
- For hardware behavior, also perform the relevant upload, serial, or bench smoke test.
