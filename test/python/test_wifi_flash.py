import hashlib
import io
import json
from pathlib import Path
import sys
import unittest
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))

from export_flash_bundle import BOARD_TARGETS
from flash_firmware_wifi import read_firmware


def bundle_for(target, chip):
    image = target.board_id.encode()
    app = {"path": "firmware.bin", "size": len(image), "sha256": hashlib.sha256(image).hexdigest()}
    board = {"board_id": target.board_id, "chip": chip, "application": app}
    manifest = {"manifest_format": 2, "project": "pop-up-controller-v10", "boards": [board]}
    data = io.BytesIO()
    with zipfile.ZipFile(data, "w") as archive:
        archive.writestr("flash_manifest.json", json.dumps(manifest))
        archive.writestr(app["path"], image)
    return data


class WifiFlashTests(unittest.TestCase):
    def test_wifi_targets_and_chip_mismatches(self):
        for suffix in ("e", "e-esp32-s3", "f-esp32-s3"):
            target = BOARD_TARGETS["pop-up-controller-v10-rev-" + suffix]
            with self.subTest(board=target.board_id):
                result = read_firmware(bundle_for(target, target.chip), target.board_id)
                self.assertEqual(result[2], target.board_id.encode())
                wrong = "esp32s3" if target.chip == "esp32" else "esp32"
                with self.assertRaisesRegex(RuntimeError, "Incorrect firmware chip"):
                    read_firmware(bundle_for(target, wrong), target.board_id)

    def test_wrong_revision_same_chip(self):
        target = BOARD_TARGETS["pop-up-controller-v10-rev-f-esp32-s3"]
        with self.assertRaisesRegex(RuntimeError, "no image"):
            read_firmware(bundle_for(target, target.chip), "pop-up-controller-v10-rev-e-esp32-s3")
