#!/usr/bin/env python3
"""Generate, preview, save, or print a controller label pair."""

from __future__ import annotations

import argparse
from dataclasses import replace
from pathlib import Path
import sys

from label_printing.label_generator import (
    LabelData, LabelLayout, data_from_export, render_calibration_pair, render_pair,
)
from label_printing.niimbot_usb import NiimbotB1ProUsb


def parser() -> argparse.ArgumentParser:
    result = argparse.ArgumentParser(description=__doc__)
    source = result.add_mutually_exclusive_group()
    source.add_argument("--from-export", type=Path, help="shipment JSON export")
    source.add_argument("--calibration", action="store_true", help="render a geometry calibration pair")
    result.add_argument("--serial-number")
    result.add_argument("--ssid")
    result.add_argument("--password")
    result.add_argument("--output", type=Path, help="save the monochrome PNG")
    result.add_argument("--preview", action="store_true", help="open the generated image")
    result.add_argument("--print", dest="print_label", action="store_true", help="print over USB")
    result.add_argument("--port", help="USB serial port; auto-detected by default")
    result.add_argument("--density", type=int, default=3, choices=range(1, 6))
    result.add_argument("--copies", type=int, default=1)
    result.add_argument("--center-gap-mm", type=float, default=0.0)
    result.add_argument("--offset-x-px", type=int, default=0)
    result.add_argument("--offset-y-px", type=int, default=0)
    result.add_argument("--wifi-rotation", type=int, default=90, choices=(90, 270))
    result.add_argument("--threshold", type=int, default=160)
    result.add_argument("--font", help="optional TrueType font path")
    return result


def main(argv: list[str] | None = None) -> int:
    args = parser().parse_args(argv)
    layout = replace(LabelLayout(), center_gap_mm=args.center_gap_mm,
                     pair_offset_x_px=args.offset_x_px, pair_offset_y_px=args.offset_y_px,
                     wifi_rotation=args.wifi_rotation, threshold=args.threshold)
    if args.calibration:
        image = render_calibration_pair(layout)
    else:
        if args.from_export:
            data = data_from_export(args.from_export)
        else:
            missing = [name for name in ("serial_number", "ssid", "password")
                       if not getattr(args, name)]
            if missing:
                raise ValueError("Missing " + ", ".join("--" + name.replace("_", "-") for name in missing))
            data = LabelData(args.serial_number, args.ssid, args.password)
        image = render_pair(data, layout, args.font)

    print(f"Rendered {image.width} x {image.height} px at {layout.dpi} DPI")
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        image.save(args.output, dpi=(layout.dpi, layout.dpi))
        print(f"Saved {args.output}")
    if args.preview:
        image.show()
    if args.print_label:
        with NiimbotB1ProUsb(args.port) as printer:
            info = printer.get_info()
            print(f"Connected to B1 Pro on {info.port}: model=0x{info.model_id:04x}, "
                  f"firmware={info.firmware_version}, hardware={info.hardware_version}")
            printer.print_image(image, density=args.density, copies=args.copies)
            print("Print completed")
    if not (args.output or args.preview or args.print_label):
        print("Nothing written; use --output, --preview, or --print", file=sys.stderr)
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, RuntimeError, ValueError) as error:
        print(f"Error: {error}", file=sys.stderr)
        raise SystemExit(2)
