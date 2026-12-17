# Build and Flash

There are two main ways to work with the firmware.

## End-User Path

For most users, the normal path is:

1. download a released firmware bundle from the firmware repo Releases page
2. use the [Pop-up Controller V10 Application](https://github.com/sheep-celica/Pop-up-controller-V10-Application) to flash it

Related pages:

- [Application](../application.md)
- [Firmware Releases](https://github.com/sheep-celica/pop-up-controller-v10/releases)

Release bundles are produced automatically when a GitHub release is published. The release workflow reads the release tag, turns a tag like `v1.1.0` into firmware version `1.1.0`, generates a fresh UTC build timestamp, builds the PlatformIO firmware, exports the flash bundle, and uploads the resulting zip to that GitHub release.

Release bundles contain firmware images for every supported board environment. The application should identify the connected controller by board ID, read the bundle manifest, and flash the matching board image.

## Shipment finalization after OTA

An OTA update leaves the partition table unchanged. Boards originally flashed with the ESP32-S3 `default_8MB.csv` layout need a one-time USB upload to add `factory_nvs`. The current 8 MB table keeps operational NVS at `0x9000` with size `0x5000`, preserving controller identity and electrical calibrations. It uses the first 16 KiB of the old SPIFFS area for the factory record.

For Revision F ESP32-S3, close the serial monitor and run `pio run -e pop-up-controller-v10-rev-f-esp32-s3 -t upload`. Do not erase flash or clear NVS. Check the identity and calibration values after reboot, then retry shipment finalization. A successful run clears test records, settings and learned timing.

## Reset while keeping identity and electrical calibration

Use [reset_keep_calibration.py](../../scripts/reset_keep_calibration.py) on a powered bench with native USB, the current 8 MB ESP32-S3 partition table and unencrypted flash. Close the serial monitor. Both preview and reset reboot the board. Keep power connected throughout.

From the repository root in PowerShell, preview the stored values first. Replace COM17 with the application port. The PlatformIO Python environment needs pyserial and esptool 4.11.0, which the script also looks for in the PlatformIO packages directory.

```powershell
$python = "$HOME\.platformio\penv\Scripts\python.exe"
& $python scripts/reset_keep_calibration.py --port COM17
```

Check the serial number, locked manufacturing details, battery constants and both motor scales and offsets. To apply, use the displayed serial number in place of 1043.

```powershell
& $python scripts/reset_keep_calibration.py --port COM17 --apply 1043
```

The script requires a complete locked identity and all six calibration values. It writes and checks private backups in `~/PopupControllerBackups` before replacing operational NVS. Use `--backup-dir` to choose another private location. Keep these files secure because they can contain credentials. The script verifies the replacement byte for byte before erasing and verifying the factory partition. If interrupted during writing, keep the backup for recovery. Use `--bootloader` with the download port if the board is already in download mode.

This clears pairing, settings, learned timing, statistics, diagnostics, fault history, Wi-Fi ID and password, and any shipment baseline. After reboot, verify with `printEverything`, `printBatteryVoltageCalibration` and `printMotorCurrentCalibration`. Look for a new open Wi-Fi network. Shipment finalization generates a password before saving the baseline, so even a failed attempt can enable a password on the next boot.

## Developer Path

If you want to build from source, this is a PlatformIO project with one environment per supported board target.

Current board environments:

- `pop-up-controller-v10-rev-c`
- `pop-up-controller-v10-rev-e`
- `pop-up-controller-v10-rev-e-esp32-s3`
- `pop-up-controller-v10-rev-f`
- `pop-up-controller-v10-rev-f-esp32-s3`

Typical commands:

```bash
pio run
pio run -e pop-up-controller-v10-rev-c
pio run -e pop-up-controller-v10-rev-e
pio run -e pop-up-controller-v10-rev-e-esp32-s3
pio run -e pop-up-controller-v10-rev-f
pio run -e pop-up-controller-v10-rev-f-esp32-s3
pio run -e pop-up-controller-v10-rev-e-esp32-s3 -t upload
pio device monitor -b 115200
```

`pio run` uses the default environment from [platformio.ini](../../platformio.ini). Use `-e` when you need to build or upload a specific board target.

Local developer builds do not require any manual version-bump step. Release builds take their version from the GitHub release tag, while local builds fall back to `dev` unless you override the build metadata through environment variables.

## Flash Bundle Export Script

This repo includes [scripts/export_flash_bundle.py](../../scripts/export_flash_bundle.py), which builds board-specific firmware images and packages the files needed for ESP32-family flashing:

- `bootloader.bin`
- `partitions.bin`
- `boot_app0.bin`
- `firmware.bin`

It also writes a top-level manifest and per-board `esptool` command files to help with application-driven and manual flashing workflows.

By default, the export script builds all release board environments:

```bash
python scripts/export_flash_bundle.py --build-version dev
```

To export one board target for local work:

```bash
python scripts/export_flash_bundle.py --env pop-up-controller-v10-rev-e-esp32-s3 --build-version dev
```

For a Revision F ESP32-S3 web-update bundle:

```bash
python scripts/export_flash_bundle.py --env pop-up-controller-v10-rev-f-esp32-s3 --build-version dev
```

The ESP32-S3 target uses `--chip esp32s3` in its generated manual flashing command.

## Release Bundle Layout

Release archives use one top-level manifest plus one board folder per firmware image set:

```text
flash_manifest.json
boards/
  pop-up-controller-v10-rev-c/
    bootloader.bin
    partitions.bin
    boot_app0.bin
    firmware.bin
    esptool_command.txt
  pop-up-controller-v10-rev-e/
    bootloader.bin
    partitions.bin
    boot_app0.bin
    firmware.bin
    esptool_command.txt
  pop-up-controller-v10-rev-e-esp32-s3/
    bootloader.bin
    partitions.bin
    boot_app0.bin
    firmware.bin
    esptool_command.txt
  pop-up-controller-v10-rev-f-esp32-s3/
    bootloader.bin
    partitions.bin
    boot_app0.bin
    firmware.bin
    esptool_command.txt
```

Each manifest board entry includes:

- board ID
- display name
- PlatformIO environment name
- esptool chip type, such as `esp32` or `esp32s3`
- build version
- build timestamp
- application firmware path, size, and SHA-256 digest
- flash files and offsets

The board ID is the app-facing selection key and should match the firmware's compile-time `config::board::ID`.

## Web Firmware Update

Web firmware update is enabled on Revision F ESP32-S3 and experimentally on both Revision E variants. Install the first Wi-Fi build over USB with the matching board environment. Keep the existing partition table. For Revision E, verify operation on the bench before vehicle use.

On Revision E, use **Configuration ? Pop-up behavior** and **Configuration ? LED settings** to select each source. Save the page to apply the choice. Both start in Potentiometer mode after a factory reset. Selecting Software restores the stored slider value. RH alignment applies on the next sleepy-eye movement. LED brightness updates while illumination is on and both motors are idle.

For bench checks, read `/api/status` after opening Diagnostics and again after repeated page loads. Record `free_heap_bytes`, `min_free_heap_bytes` and `wifi_stack_min_free_bytes`. Check the local ADS7138, fault expander, optional PCF8574, both temperature readings and battery voltage. Verify input and motion timing with Wi-Fi traffic, sleep and wake, and a matching-board update with stable power.

Updates can be installed in bench mode or while the controller is powered from the vehicle supply.

1. Connect to the controller SoftAP and open `http://controller.local/firmware`.
2. Select the normal multi-board release ZIP without extracting it.
3. The browser reads `flash_manifest.json`, selects the entry matching the compiled board ID, and verifies the selected application image.
4. Confirm installation and keep stable bench power connected until the controller restarts.

The upload is streamed into the inactive OTA application slot. Firmware checks the board ID, declared size, incremental SHA-256 digest, and a flash read-back digest before allowing restart. Abandoned active uploads time out after 30 seconds. Ordinary reboot, shutdown, and sleep paths are rejected while an update session is active.

The currently running application remains intact if an upload is interrupted or rejected. Automatic rollback after a new image starts is not enabled yet. If a fully verified image boots but cannot initialize normally, recover using wired flashing with the matching board folder and `esptool_command.txt` from the release ZIP.

### Windows Wi-Fi Flashing Script

On the development PC, connect the dedicated `Wi-Fi ESP32` adapter to the controller network and run:

```powershell
python scripts/flash_firmware_wifi.py
```

With no arguments, the script builds a fresh multi-board release bundle, finds and validates the controller through that adapter, selects the matching application image, uploads it without prompting, requests a reboot, and verifies the reported firmware version after restart. Use `--adapter`, `--bundle`, or `--address` only when overriding the local defaults.

To build and flash one target, choose the matching command below.

```powershell
python scripts/flash_firmware_wifi.py --env pop-up-controller-v10-rev-e
python scripts/flash_firmware_wifi.py --env pop-up-controller-v10-rev-e-esp32-s3
python scripts/flash_firmware_wifi.py --env pop-up-controller-v10-rev-f-esp32-s3
```

The `--env` option may be repeated when a custom bundle should contain several selected board targets.

## Manual Flashing

Manual flashing is still possible from an extracted release archive:

1. choose the folder whose name matches the controller board ID
2. open that folder
3. run the command in `esptool_command.txt`

For example, Revision E ESP32-S3 bundles generate a command using:

```bash
python -m esptool --chip esp32s3 --baud 460800 write_flash ...
```

## Creating A Release Build

Create or publish the release manually on GitHub with a tag in the format `vMAJOR.MINOR.PATCH`, for example `v1.1.0`.

That workflow will:

1. read the GitHub release tag
2. set the firmware version to that tag without the leading `v`
3. generate a fresh UTC build timestamp
4. build each supported board environment
5. export one multi-board firmware bundle
6. attach the generated zip to the published GitHub release

## Compatibility Notes

Older tooling may expect a single-board bundle with firmware files at the archive root. New release bundles are manifest-driven and store board files under `boards/<board-id>/`.

During the transition, flashing tools should support both shapes where practical:

- legacy single-board bundles with root-level flash files
- current multi-board bundles with a top-level `boards` manifest

Manual flashing should use the generated per-board `esptool_command.txt` file so the correct chip type and offsets are used.
