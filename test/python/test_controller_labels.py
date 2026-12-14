import json
from pathlib import Path
import sys
import tempfile
import unittest


sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))

from label_printing.label_generator import (  # noqa: E402
    CONTROLLER_PORTAL_URL, LabelData, LabelLayout, data_from_export, render_pair,
    wifi_qr_payload,
)
from label_printing.niimbot_usb import packet, parse_packet  # noqa: E402


class ControllerLabelTests(unittest.TestCase):
    def test_pair_has_expected_300_dpi_geometry(self):
        image = render_pair(LabelData("PCV10-001", "Pop-up Controller 1234ABCD", "password123"))
        self.assertEqual((295, 354), image.size)
        self.assertEqual("1", image.mode)

    def test_long_valid_credentials_still_render(self):
        image = render_pair(LabelData("SERIAL-123456789", "S" * 32, "P" * 63))
        self.assertEqual(LabelLayout().pair_size, image.size)

    def test_wifi_payload_escapes_metacharacters(self):
        payload = wifi_qr_payload('car;wifi:one', r'pass,word\ok')
        self.assertEqual(r'WIFI:T:WPA;S:car\;wifi\:one;P:pass\,word\\ok;;', payload)

    def test_wifi_label_names_local_portal(self):
        self.assertEqual("http://controller.local/", CONTROLLER_PORTAL_URL)

    def test_export_requires_shipment_mode_and_password(self):
        document = {
            "export": {"schema": "popup-controller-export"},
            "manufacturing": {"serial_number": "PCV10-001"},
            "configuration": {"wifi": {"ssid": "controller", "password": "password123"}},
            "current_state": {"shipment_finalization_mode": False},
        }
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "export.json"
            path.write_text(json.dumps(document), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "non-shipment"):
                data_from_export(path)
            document["current_state"]["shipment_finalization_mode"] = True
            path.write_text(json.dumps(document), encoding="utf-8")
            self.assertEqual("password123", data_from_export(path).password)

    def test_protocol_packet_round_trip(self):
        encoded = packet(0x40, b"\x08")
        self.assertEqual((0x40, b"\x08"), parse_packet(encoded))


if __name__ == "__main__":
    unittest.main()
