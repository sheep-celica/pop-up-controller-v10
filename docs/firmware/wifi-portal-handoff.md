# Wi-Fi Portal Handoff

## Implemented Foundation

The firmware now provides a headless Wi-Fi foundation. Portal HTML, CSS, JavaScript, HTTP routes, captive DNS, and mDNS are intentionally not implemented yet.

Revision F and Revision F ESP32-S3 define `POPUP_CONTROLLER_FEATURE_WIFI=1`. Earlier targets compile the same public APIs as no-ops and exclude the Arduino Wi-Fi library.

## Wi-Fi Lifecycle API

Header: `include/services/wifi/wifi_service.h`

- `setup_wifi_service()` initializes the persistent identity and background radio task.
- `update_wifi_service(...)` applies bench, shipment, and light-switch policy.
- `get_wifi_service_status()` returns support, initialization, requested/running state, client count, ID, SSID, and hostname.

The radio task owns SoftAP start/stop. Portal network processing should run in that task or in a clearly coordinated sibling task; it must not run in the motor-control loop.

The current SSID is open and formatted as `Pop-up Controller <8_HEX_ID>`. The ID is stored in NVS namespace `wifi_identity`, key `unique_id`.

## Product Data APIs

- Statistics: `statistics_manager.counters()` and existing clear/flush methods.
- Manufacturing: `get_manufacturing_data()` and `save_manufacture_data_once(...)`.
- Errors: `get_error_count()`, `get_error_newest_first(...)`, and `clear_error_log_entries()`.
- Diagnostics: `diagnostics_mode()`, existing enter/select/exit/update APIs, and existing safety checks.
- Controller/bench status: `include/services/utilities/controller_status.h`.
- Light switch: `include/services/inputs/light_switch_service.h`.
- Wi-Fi status: `get_wifi_service_status()`.

Portal handlers should adapt these APIs to JSON. They should not parse serial output or open these services' NVS namespaces directly.

## Required Portal Integration Work

- Add captive DNS, mDNS, and HTTP ownership to the Wi-Fi service.
- Add a bounded command queue for mutations executed in the main firmware context.
- Add immutable/copyable status snapshots or short-lived synchronization for cross-core reads.
- Reuse and adapt the dark theme from `C:\Git\celica-display-module`.
- Implement the pages and configuration subpages specified in `wifi-and-refactor-plan.md`.
- Keep destructive actions behind confirmation plus server-side safety validation.

## Non-Portal Work Still Pending

- Streaming OTA updater and OTA-specific partition/release validation.
- Sleep inhibition during an active, bounded update session.
- Host tests for the Wi-Fi activation policy.
- Broader migration of remaining raw HEAD/HOLD reads to the normalized service where safe.
- Shared typed configuration APIs for settings that currently expose only specialized serial-oriented entry points.

These items should be completed before treating the Wi-Fi feature as release-ready.
