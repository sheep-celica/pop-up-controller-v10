import struct
import unittest

from scripts import reset_keep_calibration as service


def entry(ns, key, kind, value=b"", data=b""):
    span = 1 + (len(data) + 31) // 32
    header = bytearray(b"\xff" * 32)
    header[:4] = bytes([ns, kind, span, 0 if kind == 0x42 else 255])
    header[8:24] = key.encode().ljust(16, b"\0")
    if data:
        value = struct.pack("<H", len(data)) + b"\xff\xff" + service.crc(data)
    header[24:24+len(value)] = value
    header[4:8] = service.crc(header[:4] + header[8:])
    return bytes(header) + data.ljust(32 * (span-1), b"\xff")


def fixture(locked=True):
    raw = entry(0, "wifi_identity", 1, b"\x01") + entry(1, "password", 0x21, data=b"discard-me\0")
    raw += entry(0, "mfg_data", 1, b"\x02") + entry(2, "mfg_lock", 1, bytes([locked]))
    for key in service.TEXT:
        raw += entry(2, key, 0x21, data=b"Test\0")
    for ns, (name, keys) in enumerate(service.FLOATS.items(), 9):
        raw += entry(0, name, 1, bytes([ns]))
        for key in keys:
            raw += entry(ns, key, 0x42, data=struct.pack("<f", -0.125 if "off" in key else 1.25))
            raw += entry(ns, key, 0x48, struct.pack("<IBB", 4, 1, 0))
    header = struct.pack("<IIB", 0xfffffffe, 7, 0xfe).ljust(28, b"\xff")
    bits = ("10" * (len(raw)//32)).rjust(256, "1")
    return (header + service.crc(header[4:]) + int(bits, 2).to_bytes(32, "little") + raw).ljust(
        service.NVS[1], b"\xff")


class ResetTest(unittest.TestCase):
    def test_only_selected_records_survive(self):
        clean, values = service.preserved(fixture())
        self.assertNotIn(b"discard-me", clean)
        self.assertNotIn(b"wifi_identity", clean)
        self.assertEqual(values["serial"], "Test")
        self.assertEqual(values["lh_off"], -0.125)
        self.assertEqual(values["bat_v_a"], 1.25)
        self.assertEqual(service.preserved(clean), (clean, values))

    def test_reject_incomplete_or_corrupt_data(self):
        image = fixture()
        for bad in (fixture(False), image[:-1], image.replace(b"Test", b"Fail", 1),
                    image.replace(b"rh_scale", b"rh_other", 1)):
            with self.assertRaises(ValueError):
                service.preserved(bad)

    def test_reject_unknown_partition_table(self):
        with self.assertRaises(ValueError):
            service.check_table(service.BLANK)
