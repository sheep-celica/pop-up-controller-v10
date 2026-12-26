# Controller Labels

The [manufacturing portal](../firmware/manufacturing-workflow.md) renders both
stickers offline using Canvas and the bundled MIT-licensed qrcode-generator
1.4.4. The browser submits only the PNG data URL in the image field of a
form to http://127.0.0.1:17321/jobs. The separate NIIMBOT B1 Pro service
previews and prints the image. Its /custom page accepts a full pair and
/template.png downloads a blank 295 x 354 pixel canvas at 300 dpi.

## Existing Python command-line utility

The standalone label utility generates the two-up 25 x 30 mm bitmap used by
NIIMBOT T 25 x 15 mm / 2R stock. The first sticker along the feed direction
carries a portrait Wi-Fi QR design rotated into its physical 25 x 15 mm area.
The second sticker carries the controller identity in landscape orientation.

Install the Python dependencies:

```powershell
python -m pip install -r scripts/label_printing/requirements.txt
```

Generate a preview from explicit values:

```powershell
python scripts/print_controller_label.py --serial-number PCV10-001 --ssid "Pop-up Controller 1234ABCD" --password "example-password" --output label_output/preview.label.png --preview
```

Generate or print from the JSON automatically downloaded after shipment
finalization:

```powershell
python scripts/print_controller_label.py --from-export C:\path\to\popup-controller-1234ABCD-shipment-....json --output label_output/unit.label.png
python scripts/print_controller_label.py --from-export C:\path\to\popup-controller-1234ABCD-shipment-....json --print
```

The utility rejects regular exports and requires shipment mode plus the
shipment-only Wi-Fi password field. Generated label images and label-job JSON
files are ignored by Git because they contain credentials.

## Calibration

Print one non-sensitive calibration pair before production labels:

```powershell
python scripts/print_controller_label.py --calibration --output label_output/calibration.label.png --print
```

Use `--center-gap-mm`, `--offset-x-px`, `--offset-y-px`, `--wifi-rotation`,
`--threshold`, and `--density` to tune the loaded stock. The script verifies
that the USB device reports B1 Pro model ID `0x1001` before sending a print job.

Shipment exports contain the access-point password and must be handled as
secrets. Regular exports explicitly omit it.

## Protocol references

The USB backend uses the documented NIIMBOT packet framing and B1 print
sequence from [niim-tex](https://github.com/camdenbalberg/niim-tex),
[NiimBlueLib](https://github.com/MultiMote/niimbluelib), and the
[NIIMBOT community protocol notes](https://printers.niim.blue/). Wi-Fi QR
payload escaping follows the
[ZXing Wi-Fi format](https://github.com/zxing/zxing/wiki/Barcode-Contents).
