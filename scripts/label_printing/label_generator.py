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
CONTROLLER_PORTAL_URL = "http://controller.local/"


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
    pair_width_mm: float = 25.0
    pair_height_mm: float = 30.0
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


def _draw_fitted_text(draw: ImageDraw.ImageDraw, xy: tuple[int, int], text: str,
                      max_width: int, start_size: int, minimum_size: int = 8,
                      bold: bool = False, font_path: str | None = None, fill=0):
    font = _fit_font(draw, text, max_width, start_size, minimum_size, bold, font_path)
    draw.text(xy, text, font=font, fill=fill)
    return font


def _wifi_ssid_lines(ssid: str) -> list[str]:
    prefix = "Pop-up Controller "
    if ssid.startswith(prefix) and len(ssid) > len(prefix):
        return [prefix.rstrip(), ssid[len(prefix):]]
    words = ssid.split()
    if len(words) > 1:
        split = max(1, len(words) // 2)
        return [" ".join(words[:split]), " ".join(words[split:])]
    return [ssid]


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
    text_area = mm_to_px(10.0, layout.dpi)
    qr_limit = min(usable_width, canvas.height - text_area - margin)
    modules = qr.modules_count + 4
    module_px = max(2, qr_limit // modules)
    qr_size = modules * module_px
    qr_image = qr_image.resize((qr_size, qr_size), Image.Resampling.NEAREST)
    canvas.paste(qr_image, ((canvas.width - qr_size) // 2, margin))

    y = margin + qr_size + 4
    draw.line((margin, y, canvas.width - margin, y), fill=0, width=2)
    y += 5

    label_font = _font(10, True, font_path)
    draw.text((margin, y), "SSID:", font=label_font, fill=0)
    y += 12
    for line in _wifi_ssid_lines(data.ssid):
        font = _fit_font(draw, line, usable_width, 15, 8, True, font_path)
        draw.text((margin, y), line, font=font, fill=0)
        y += draw.textbbox((0, 0), line, font=font)[3] + 1

    y += 2
    draw.line((margin, y, canvas.width - margin, y), fill=0, width=2)
    y += 5
    draw.text((margin, y), "PASSWORD:", font=label_font, fill=0)
    y += 12
    _draw_fitted_text(draw, (margin, y), data.password, usable_width, 17, 7,
                      True, font_path)

    portal_font = _fit_font(draw, CONTROLLER_PORTAL_URL, usable_width, 12, 8,
                            True, font_path)
    portal_box = draw.textbbox((0, 0), CONTROLLER_PORTAL_URL, font=portal_font)
    portal_height = portal_box[3] - portal_box[1]
    portal_y = canvas.height - margin - 8 - portal_height - portal_box[1]
    separator_y = portal_y - 7
    draw.line((margin, separator_y, canvas.width - margin, separator_y), fill=0, width=2)
    _centered_text(draw, portal_y, CONTROLLER_PORTAL_URL, canvas.width, portal_font)

    return canvas.rotate(layout.wifi_rotation, expand=True, fillcolor=255)


def render_identity_label(data: LabelData, layout: LabelLayout, font_path: str | None = None) -> Image.Image:
    width, height = layout.sticker_size
    canvas = Image.new("L", (width, height), 255)
    draw = ImageDraw.Draw(canvas)
    margin = mm_to_px(layout.margin_mm, layout.dpi)
    usable = width - 2 * margin

    banner_height = 38
    draw.rounded_rectangle((margin, margin, width - margin - 1, margin + banner_height),
                           radius=8, fill=0)
    title_text = "POP-UP CONTROLLER V10"
    title = _fit_font(draw, title_text, usable - 12, 21, 11, True, font_path)
    title_box = draw.textbbox((0, 0), title_text, font=title)
    title_width = title_box[2] - title_box[0]
    title_height = title_box[3] - title_box[1]
    draw.text(((width - title_width) // 2,
               margin + (banner_height - title_height) // 2 - title_box[1]),
              title_text, font=title, fill=255)

    subtitle_text = "T18 TOYOTA CELICA"
    subtitle = _fit_font(draw, subtitle_text, usable, 18, 10, True, font_path)
    _centered_text(draw, margin + banner_height + 8, subtitle_text, width, subtitle)

    serial_text = f"SN {data.serial_number}"
    serial = _fit_font(draw, serial_text, usable - 42, 30, 13, True, font_path)
    serial_box = draw.textbbox((0, 0), serial_text, font=serial)
    serial_width = serial_box[2] - serial_box[0]
    serial_y = 91
    line_y = serial_y + (serial_box[3] - serial_box[1]) // 2 + 2
    side_space = 8
    side_width = max(8, (width - serial_width) // 2 - side_space - margin)
    draw.line((margin + side_space, line_y, margin + side_space + side_width, line_y),
              fill=0, width=3)
    draw.line((width - margin - side_space - side_width, line_y,
               width - margin - side_space, line_y), fill=0, width=3)
    _centered_text(draw, serial_y, serial_text, width, serial)

    footer_text = "MADE IN CZECHIA"
    footer = _fit_font(draw, footer_text, usable, 17, 9, True, font_path)
    _centered_text(draw, height - margin - 23, footer_text, width, footer)
    return canvas


def render_pair(data: LabelData, layout: LabelLayout = LabelLayout(),
                font_path: str | None = None) -> Image.Image:
    pair_w, pair_h = layout.pair_size
    sticker_w, sticker_h = layout.sticker_size
    if sticker_w > pair_w:
        raise ValueError("Sticker width exceeds pair width")
    gap = mm_to_px(layout.center_gap_mm, layout.dpi)
    if sticker_h * 2 + gap > pair_h:
        raise ValueError("Two stickers plus center gap exceed the pair height")

    pair = Image.new("L", (pair_w, pair_h), 255)
    wifi = render_wifi_label(data, layout, font_path)
    identity = render_identity_label(data, layout, font_path)
    x0 = layout.pair_offset_x_px + (pair_w - sticker_w) // 2
    y0 = layout.pair_offset_y_px
    pair.paste(wifi, (x0, y0))
    pair.paste(identity, (x0, y0 + sticker_h + gap))
    return pair.point(lambda pixel: 0 if pixel < layout.threshold else 255, mode="1")


def render_calibration_pair(layout: LabelLayout = LabelLayout()) -> Image.Image:
    width, height = layout.pair_size
    image = Image.new("1", (width, height), 1)
    draw = ImageDraw.Draw(image)
    margin = mm_to_px(0.5, layout.dpi)
    mid = height // 2
    draw.rectangle((margin, margin, width - margin - 1, height - margin - 1), outline=0, width=2)
    draw.line((0, mid, width - 1, mid), fill=0, width=1)
    for x in range(mm_to_px(5, layout.dpi), width, mm_to_px(5, layout.dpi)):
        draw.line((x, margin, x, margin + 10), fill=0)
        draw.line((x, height - margin - 11, x, height - margin - 1), fill=0)
    for y in range(mm_to_px(5, layout.dpi), height, mm_to_px(5, layout.dpi)):
        draw.line((margin, y, margin + 10, y), fill=0)
        draw.line((width - margin - 11, y, width - margin - 1, y), fill=0)
    font = _font(24, True)
    _centered_text(draw, mid // 2 - 15, "WIFI", width, font)
    _centered_text(draw, mid + (height - mid) // 2 - 15, "ID", width, font)
    draw.line((0, mid, width - 1, mid), fill=0, width=1)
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
