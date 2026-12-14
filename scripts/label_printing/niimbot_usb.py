"""Minimal NIIMBOT B1 Pro USB-serial transport.

Packet framing and the B1 print sequence follow the independently documented
NIIMBOT protocol used by niim-tex and NiimBlueLib (both MIT licensed).
"""

from __future__ import annotations

from dataclasses import dataclass
import math
import struct
import time

from PIL import Image, ImageOps
import serial
from serial.tools import list_ports


NIIMBOT_USB_VID = 0x3513
NIIMBOT_USB_PID = 0x0002
B1_PRO_MODEL_ID = 0x1001


def packet(command: int, data: bytes = b"") -> bytes:
    checksum = command ^ len(data)
    for value in data:
        checksum ^= value
    return bytes((0x55, 0x55, command, len(data), *data, checksum, 0xAA, 0xAA))


def parse_packet(raw: bytes) -> tuple[int, bytes]:
    start = raw.find(b"\x55\x55")
    if start < 0 or len(raw) < start + 7:
        raise RuntimeError(f"Invalid NIIMBOT response: {raw.hex() or 'empty'}")
    length = raw[start + 3]
    end = start + length + 7
    frame = raw[start:end]
    if len(frame) != length + 7 or frame[-2:] != b"\xaa\xaa":
        raise RuntimeError(f"Incomplete NIIMBOT response: {raw.hex()}")
    expected = frame[2] ^ frame[3]
    for value in frame[4:4 + length]:
        expected ^= value
    if expected != frame[-3]:
        raise RuntimeError("NIIMBOT response checksum mismatch")
    return frame[2], frame[4:4 + length]


def find_usb_port() -> str | None:
    for port in list_ports.comports():
        if port.vid == NIIMBOT_USB_VID and port.pid == NIIMBOT_USB_PID:
            return port.device
    return None


@dataclass(frozen=True)
class PrinterInfo:
    port: str
    model_id: int
    firmware_version: str
    hardware_version: str
    serial_number: str


class NiimbotB1ProUsb:
    def __init__(self, port: str | None = None, timeout: float = 3.0):
        self.port = port or find_usb_port()
        self.timeout = timeout
        self.serial: serial.Serial | None = None

    def __enter__(self):
        if not self.port:
            raise RuntimeError("No NIIMBOT B1 Pro USB serial port found")
        self.serial = serial.Serial(self.port, baudrate=115200, timeout=self.timeout)
        self.serial.reset_input_buffer()
        info = self.get_info()
        if info.model_id != B1_PRO_MODEL_ID:
            self.serial.close()
            self.serial = None
            raise RuntimeError(f"Expected B1 Pro model 0x1001, got 0x{info.model_id:04x}")
        return self

    def __exit__(self, *_):
        if self.serial and self.serial.is_open:
            self.serial.close()

    def command(self, command: int, data: bytes = b"", timeout: float | None = None):
        if not self.serial:
            raise RuntimeError("Printer is not connected")
        previous_timeout = self.serial.timeout
        self.serial.timeout = timeout or self.timeout
        try:
            self.serial.write(packet(command, data))
            self.serial.flush()
            raw = self.serial.read_until(b"\xaa\xaa")
            return parse_packet(raw)
        finally:
            self.serial.timeout = previous_timeout

    def _info_value(self, key: int) -> bytes:
        _, data = self.command(0x40, bytes((key,)))
        return data

    @staticmethod
    def _version(raw: bytes) -> str:
        if len(raw) == 2:
            return f"{raw[0]}.{raw[1]:02d}"
        value = int.from_bytes(raw, "big")
        return str(value)

    def get_info(self) -> PrinterInfo:
        model = int.from_bytes(self._info_value(0x08), "big")
        firmware = self._version(self._info_value(0x09))
        hardware = self._version(self._info_value(0x0C))
        printer_serial = self._info_value(0x0B).decode("ascii", errors="replace")
        return PrinterInfo(self.port or "", model, firmware, hardware, printer_serial)

    def print_image(self, image: Image.Image, density: int = 3, copies: int = 1,
                    label_type: int = 1, finish_delay_s: float = 4.0):
        if not 1 <= density <= 5:
            raise ValueError("Density must be between 1 and 5")
        if not 1 <= copies <= 99:
            raise ValueError("Copies must be between 1 and 99")
        raster = ImageOps.invert(image.convert("L")).convert("1")
        if raster.width > 591:
            raise ValueError(f"Image is {raster.width}px wide; B1 Pro maximum is 591px")

        self.command(0x21, bytes((density,)))
        self.command(0x23, bytes((label_type,)))
        self.command(0x01, b"\x01")
        self.command(0x03, b"\x01")
        self.command(0x13, struct.pack(">HH", raster.height, raster.width))
        self.command(0x15, struct.pack(">H", copies))

        if not self.serial:
            raise RuntimeError("Printer is not connected")
        row_bytes = math.ceil(raster.width / 8)
        pixels = raster.tobytes("raw", "1")
        for y in range(raster.height):
            row = pixels[y * row_bytes:(y + 1) * row_bytes]
            header = struct.pack(">H3BB", y, 0, 0, 0, 1)
            self.serial.write(packet(0x85, header + row))
        self.serial.flush()
        time.sleep(finish_delay_s)
        try:
            self.command(0xE3, b"\x01")
        except RuntimeError:
            pass
        self.command(0xF3, b"\x01")
