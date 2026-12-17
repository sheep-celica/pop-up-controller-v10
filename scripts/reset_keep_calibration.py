"""USB service reset for calibrated Pop-up Controller ESP32-S3 boards."""
import argparse
import hashlib
import math
import os
from pathlib import Path
import struct
import sys
import time
import zlib

PAGE = 4096
NVS = (0x9000, 0x5000)
FACTORY = (0x670000, 0x4000)
TEXT = "serial brd_ser brd_rev car_mod mfg_date init_fw".split()
FLOATS = {"calibrations": ("bat_v_a", "bat_v_b"),
          "motor_cal": ("rh_scale", "rh_off", "lh_scale", "lh_off")}
BLANK = b"\xff" * PAGE


def require(condition, message):
    if not condition:
        raise ValueError(message)


def crc(data):
    return struct.pack("<I", zlib.crc32(data, 0xffffffff))


def check_table(table):
    # Match the entire repository 8 MB layout, including the former SPIFFS boundary.
    expected = []
    layout = Path(__file__).resolve().parents[1] / "partitions/popup_controller_8MB.csv"
    for line in layout.read_text().splitlines():
        if line.strip() and not line.startswith("#"):
            name, kind, subtype, offset, size, flags = map(str.strip, line.split(","))
            expected.append((name, int(offset, 0), int(size, 0)))
    actual = []
    for pos in range(0, len(table), 32):
        row = table[pos:pos+32]
        if row[:2] == b"\xeb\xeb":
            require(hashlib.md5(table[:pos]).digest() == row[16:], "Bad partition checksum")
            require(actual == expected, "Unexpected partition layout. Check USB firmware upload.")
            return
        magic, kind, subtype, start, size, label, flags = struct.unpack("<HBBII16sI", row)
        require(magic == 0x50aa, "Invalid partition table")
        name = label.rstrip(b"\0").decode()
        if name in ("nvs", "factory_nvs"):
            region = NVS if name == "nvs" else FACTORY
            require((kind, subtype, flags) == (1, 2, 0) and (start, size) == region,
                    "Unexpected NVS partition")
        actual.append((name, start, size))
    raise ValueError("Missing partition checksum")


def entries(image):
    # ESP-IDF NVS v2. Only written slots (10) are live. Skip obsolete copies.
    require(len(image) == NVS[1], "Short NVS read")
    for start in range(0, len(image), PAGE):
        page = image[start:start+PAGE]
        if page == BLANK:
            continue
        state, _, version = struct.unpack_from("<IIB", page)
        require(state in (0xfffffffe, 0xfffffffc) and version == 0xfe
                and page[28:32] == crc(page[4:28]), "Invalid or incomplete NVS page")
        bitmap = int.from_bytes(page[32:64], "little")
        slot = 0
        while slot < 126:
            status = (bitmap >> (2 * slot)) & 3
            if status != 2:
                require(status != 1, "Invalid slot state")
                slot += 1
                continue
            offset = 64 + 32 * slot
            header = page[offset:offset+32]
            span = header[2]
            require(header[4:8] == crc(header[:4] + header[8:]) and 0 < span <= 126-slot,
                    "Invalid entry checksum or length")
            require(all((bitmap >> (2*i)) & 3 == 2 for i in range(slot, slot+span)),
                    "Partial NVS entry")
            yield header[0], header[8:24].split(b"\0")[0].decode(), page[offset:offset+32*span]
            slot += span


def payload(entry):
    size = int.from_bytes(entry[24:26], "little")
    data = entry[32:32+size]
    require(len(data) == size and crc(data) == entry[28:32], "Invalid value checksum")
    return data


def preserved(image):
    # Copy complete entries including their original namespace IDs and float bits.
    # Require exactly one live value for every field before preparing a replacement.
    records = list(entries(image))
    keep = []
    values = {}

    def take(ns, key, kind):
        found = [e for n, k, e in records if n == ns and k == key and e[1] == kind]
        require(len(found) == 1, f"Missing or ambiguous {key}")
        keep.append(found[0])
        return found[0]

    namespaces = set()
    for name in ("mfg_data", *FLOATS):
        ns = take(0, name, 1)[24]
        require(0 < ns < 255 and ns not in namespaces, "Invalid namespace ID")
        namespaces.add(ns)
        if name == "mfg_data":
            require(take(ns, "mfg_lock", 1)[24] == 1, "Identity is not locked")
            for key in TEXT:
                data = payload(take(ns, key, 0x21))
                require(len(data) > 1 and data.endswith(b"\0"), f"Invalid {key}")
                values[key] = data[:-1].decode()
        else:
            for key in FLOATS[name]:
                chunk = take(ns, key, 0x42)
                index = take(ns, key, 0x48)
                require(index[24:30] == struct.pack("<IBB", 4, 1, chunk[3]),
                        f"Invalid blob index for {key}")
                values[key], = struct.unpack("<f", payload(chunk))
                require(math.isfinite(values[key]), f"Invalid {key}")

    # New active page with only the selected namespaces. All other pages stay erased.
    raw = b"".join(keep)
    slots = len(raw) // 32
    require(slots < 126, "Too many entries")
    page = bytearray(BLANK)
    struct.pack_into("<IIB", page, 0, 0xfffffffe, 0, 0xfe)
    page[28:32] = crc(page[4:28])
    for i in range(slots):
        page[32+i//4] &= ~(1 << (2*(i%4)))
    page[64:64+len(raw)] = raw
    return bytes(page).ljust(NVS[1], b"\xff"), values


def reset(device, serial, root):
    table = device.read_flash(0x8000, PAGE)
    check_table(table)
    current = device.read_flash(*NVS)
    clean, values = preserved(current)
    require(preserved(clean) == (clean, values), "Replacement verification failed")
    for key, value in values.items():
        print(f"{key}: {value}")
    print("Will remove Wi-Fi ID/password, pairing, timing, settings, logs, statistics and factory record.")
    if serial is None:
        print(f"Preview only. To reset, repeat with --apply {values['serial']}")
        return
    require(serial == values["serial"], "Controller serial does not match --apply")
    factory = device.read_flash(*FACTORY)
    folder = root / (bytes(device.read_mac()).hex() + "-" + time.strftime("%Y%m%d-%H%M%S"))
    folder.mkdir(mode=0o700, parents=True)
    print(f"Private backup (may contain credentials): {folder}", flush=True)
    for name, data in [("partitions", table), ("nvs", current), ("factory_nvs", factory),
                       ("preserved", clean)]:
        path = folder / (name + ".bin")
        with path.open("xb") as out:
            out.write(data)
            out.flush()
            os.fsync(out.fileno())
        require(path.read_bytes() == data, f"Backup failed: {path}")

    # Keep the last transfer inside NVS even on stubs with a 16 KiB block size.
    block = min(device.FLASH_WRITE_SIZE, PAGE)
    device.FLASH_WRITE_SIZE = block
    device.flash_begin(len(clean), NVS[0])
    for seq, start in enumerate(range(0, len(clean), block)):
        device.flash_block(clean[start:start+block], seq)
    device.flash_finish(reboot=False)
    require(device.read_flash(*NVS) == clean, "NVS verification failed. Keep the backup.")
    device.erase_region(*FACTORY)
    require(device.read_flash(*FACTORY) == b"\xff" * FACTORY[1], "Factory erase failed")
    print("Operational NVS and cleared factory partition verified.")


def connect(port, bootloader):
    import serial
    from serial.tools.list_ports import comports
    try:
        import esptool
    except ImportError:
        sys.path.insert(0, str(Path.home() / ".platformio/packages/tool-esptoolpy"))
        import esptool
    require(esptool.__version__ == "4.11.0", "Use esptool 4.11.0")
    original = next((p for p in comports() if p.device == port), None)
    require(original and original.vid == 0x303a and original.serial_number,
            "Select the ESP32-S3 native USB port and close the monitor")
    mac = original.serial_number.replace(":", "").lower()
    if not bootloader:
        try:
            with serial.Serial(port, 1200, timeout=1):
                time.sleep(.1)
        except serial.SerialException:
            pass  # Windows can lose the handle while switching to the ROM port.
        for _ in range(60):
            time.sleep(.2)
            matches = [p for p in comports() if p.vid == original.vid and
                       (p.serial_number or "").replace(":", "").lower() == mac]
            if len(matches) == 1 and (matches[0].device != port or _ >= 15):
                port = matches[0].device
                break
        else:
            raise ValueError("No matching download port. Enter download mode and use --bootloader.")
    rom = esptool.detect_chip(port, connect_mode="no_reset", connect_attempts=3)
    require(rom.CHIP_NAME == "ESP32-S3" and bytes(rom.read_mac()).hex() == mac,
            "Unexpected controller")
    require(not rom.get_flash_encryption_enabled(), "Encrypted flash is unsupported")
    return rom.run_stub()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, help="Native USB serial port, e.g. COM17")
    parser.add_argument("--bootloader", action="store_true", help="Already in download mode")
    parser.add_argument("--apply", metavar="SERIAL", help="Erase both NVS partitions and keep identity and electrical calibration")
    parser.add_argument("--backup-dir", type=Path, default=Path.home() / "PopupControllerBackups")
    args = parser.parse_args()
    device = connect(args.port, args.bootloader)
    try:
        reset(device, args.apply, args.backup_dir)
    finally:
        try:
            device.watchdog_reset()
        except OSError:
            print("USB disconnected during reset. Check the application port.")
        finally:
            device._port.close()


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        sys.exit(f"Service reset stopped: {exc}")

