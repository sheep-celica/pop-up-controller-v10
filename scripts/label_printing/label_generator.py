"""Render the two-up Pop-up Controller manufacturing label."""

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import json
import re

from PIL import Image, ImageDraw, ImageFont
import qrcode
from qrcode.constants import ERROR_CORRECT_M


MM_PER_INCH = 25.4


def mm_to_px(mm: float, dpi: int = 300) -> int:
    return round(mm * dpi / MM_PER_INCH)


def escape_wifi_qr(value: str) -> str:
    """Escape ZXing Wi-Fi payload metacharacters."""
    return re.sub(r"([\\;,\":])", r"\\\1", value)


def wifi_qr_payload(ssid: str, password: str) -> str:
    if not ssid:
        raise ValueError("Wi-Fi SSID must not be empty")
    if not 8 <= len(password) <= 63:
        raise ValueError("Wi-Fi password must contain 8 to 63 characters")
    return f"WIFI:T:WPA;S:{escape_wifi_qr(ssid)};P:{escape_wifi_qr(password)};;"


@dataclass(frozen=True)
class LabelData:
    serial_number: str
    ssid: str
    password: str


@dataclass(frozen=True)
class LabelLayout:
    dpi: int = 300
    pair_width_mm: float = 50.0
    pair_height_mm: float = 15.0
    sticker_width_mm: float = 25.0
    sticker_height_mm: float = 15.0
    center_gap_mm: float = 0.0
    margin_mm: float = 0.7
    wifi_rotation: int = 90
    pair_offset_x_px: int = 0
    pair_offset_y_px: int = 0
    threshold: int = 160

    @property
    def pair_size(self) -> tuple[int, int]:
        return mm_to_px(self.pair_width_mm, self.dpi), mm_to_px(self.pair_height_mm, self.dpi)

    @property
    def sticker_size(self) -> tuple[int, int]:
        return mm_to_px(self.sticker_width_mm, self.dpi), mm_to_px(self.sticker_height_mm, self.dpi)


def _font(size: int, bold: bool = False, font_path: str | None = None):
    candidates = [font_path] if font_path else []
    candidates += [
        "C:/Windows/Fonts/arialbd.ttf" if bold else "C:/Windows/Fonts/arial.ttf",
        "C:/Windows/Fonts/segoeuib.ttf" if bold else "C:/Windows/Fonts/segoeui.ttf",
        "DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf",
    ]
    for candidate in candidates:
        if not candidate:
            continue
        try:
            return ImageFont.truetype(candidate, size)
        except OSError:
            pass
    return ImageFont.load_default()


def _fit_font(draw: ImageDraw.ImageDraw, text: str, max_width: int, start_size: int,
              minimum_size: int = 9, bold: bool = False, font_path: str | None = None):
    for size in range(start_size, minimum_size - 1, -1):
        font = _font(size, bold, font_path)
        if draw.textbbox((0, 0), text, font=font)[2] <= max_width:
            return font
    return _font(minimum_size, bold, font_path)


def _centered_text(draw, y: int, text: str, width: int, font, fill=0):
    box = draw.textbbox((0, 0), text, font=font)
    draw.text(((width - (box[2] - box[0])) // 2, y), text, font=font, fill=fill)


def render_wifi_label(data: LabelData, layout: LabelLayout, font_path: str | None = None) -> Image.Image:
    # Compose in the requested 15 x 25 mm portrait orientation, then rotate it
    # into the physical 25 x 15 mm left-hand sticker.
    physical_w, physical_h = layout.sticker_size
    canvas = Image.new("L", (physical_h, physical_w), 255)
    draw = ImageDraw.Draw(canvas)
    margin = mm_to_px(layout.margin_mm, layout.dpi)
    usable_width = canvas.width - 2 * margin

    qr = qrcode.QRCode(error_correction=ERROR_CORRECT_M, border=2, box_size=3)
    qr.add_data(wifi_qr_payload(data.ssid, data.password))
    qr.make(fit=True)
    qr_image = qr.make_image(fill_color="black", back_color="white").convert("L")
    text_area = mm_to_px(8.7, layout.dpi)
    qr_limit = min(usable_width, canvas.height - text_area - margin)
    modules = qr.modules_count + 4
    module_px = max(2, qr_limit // modules)
    qr_size = modules * module_px
    qr_image = qr_image.resize((qr_size, qr_size), Image.Resampling.NEAREST)
    canvas.paste(qr_image, ((canvas.width - qr_size) // 2, margin))

    y = margin + qr_size + 3
    ssid_font = _fit_font(draw, data.ssid, usable_width, 16, 9, True, font_path)
    password_font = _fit_font(draw, data.password, usable_width, 15, 9, False, font_path)
    _centered_text(draw, y, data.ssid, canvas.width, ssid_font)
    y += draw.textbbox((0, 0), data.ssid, font=ssid_font)[3] + 1
    _centered_text(draw, y, data.password, canvas.width, password_font)

    return canvas.rotate(layout.wifi_rotation, expand=True, fillcolor=255)


def render_identity_label(data: LabelData, layout: LabelLayout, font_path: str | None = None) -> Image.Image:
    width, height = layout.sticker_size
    canvas = Image.new("L", (width, height), 255)
    draw = ImageDraw.Draw(canvas)
    margin = mm_to_px(layout.margin_mm, layout.dpi)
    usable = width - 2 * margin

    title = _fit_font(draw, "POP-UP CONTROLLER V10", usable, 22, 12, True, font_path)
    subtitle = _fit_font(draw, "T18 TOYOTA CELICA", usable, 17, 10, True, font_path)
    serial = _fit_font(draw, f"SN  {data.serial_number}", usable, 25, 12, True, font_path)
    footer = _fit_font(draw, "MADE IN CZECHIA", usable, 15, 9, False, font_path)

    lines = [("POP-UP CONTROLLER V10", title), ("T18 TOYOTA CELICA", subtitle),
             (f"SN  {data.serial_number}", serial), ("MADE IN CZECHIA", footer)]
    heights = [draw.textbbox((0, 0), text, font=font)[3] for text, font in lines]
    gap = max(1, (height - 2 * margin - sum(heights)) // 3)
    y = margin
    for index, (text, font) in enumerate(lines):
        _centered_text(draw, y, text, width, font)
        y += heights[index] + (gap if index < len(lines) - 1 else 0)
    return canvas


def render_pair(data: LabelData, layout: LabelLayout = LabelLayout(),
                font_path: str | None = None) -> Image.Image:
    pair_w, pair_h = layout.pair_size
    sticker_w, sticker_h = layout.sticker_size
    if sticker_h > pair_h:
        raise ValueError("Sticker height exceeds pair height")
    gap = mm_to_px(layout.center_gap_mm, layout.dpi)
    if sticker_w * 2 + gap > pair_w:
        raise ValueError("Two stickers plus center gap exceed the pair width")

    pair = Image.new("L", (pair_w, pair_h), 255)
    wifi = render_wifi_label(data, layout, font_path)
    identity = render_identity_label(data, layout, font_path)
    x0 = layout.pair_offset_x_px
    y0 = layout.pair_offset_y_px + (pair_h - sticker_h) // 2
    pair.paste(wifi, (x0, y0))
    pair.paste(identity, (x0 + sticker_w + gap, y0))
    return pair.point(lambda pixel: 0 if pixel < layout.threshold else 255, mode="1")


def render_calibration_pair(layout: LabelLayout = LabelLayout()) -> Image.Image:
    width, height = layout.pair_size
    image = Image.new("1", (width, height), 1)
    draw = ImageDraw.Draw(image)
    margin = mm_to_px(0.5, layout.dpi)
    mid = width // 2
    draw.rectangle((margin, margin, width - margin - 1, height - margin - 1), outline=0, width=2)
    draw.line((mid, 0, mid, height - 1), fill=0, width=1)
    for x in range(mm_to_px(5, layout.dpi), width, mm_to_px(5, layout.dpi)):
        draw.line((x, margin, x, margin + 10), fill=0)
        draw.line((x, height - margin - 11, x, height - margin - 1), fill=0)
    for y in range(mm_to_px(5, layout.dpi), height, mm_to_px(5, layout.dpi)):
        draw.line((margin, y, margin + 10, y), fill=0)
        draw.line((width - margin - 11, y, width - margin - 1, y), fill=0)
    font = _font(24, True)
    _centered_text(draw, height // 2 - 15, "WIFI  >", mid, font)
    right_text = "<  ID"
    right_box = draw.textbbox((0, 0), right_text, font=font)
    right_width = right_box[2] - right_box[0]
    draw.text((mid + (width - mid - right_width) // 2, height // 2 - 15),
              right_text, font=font, fill=0)
    draw.line((mid, 0, mid, height - 1), fill=0, width=1)
    return image


def data_from_export(path: str | Path) -> LabelData:
    document = json.loads(Path(path).read_text(encoding="utf-8"))
    if document.get("export", {}).get("schema") != "popup-controller-export":
        raise ValueError("Not a Pop-up Controller export")
    if not document.get("current_state", {}).get("shipment_finalization_mode"):
        raise ValueError("Refusing label generation from a non-shipment export")
    manufacturing = document.get("manufacturing", {})
    wifi = document.get("configuration", {}).get("wifi", {})
    password = wifi.get("password")
    if not password:
        raise ValueError("Shipment export does not contain configuration.wifi.password")
    return LabelData(
        serial_number=str(manufacturing.get("serial_number", "")),
        ssid=str(wifi.get("ssid", "")),
        password=str(password),
    )
