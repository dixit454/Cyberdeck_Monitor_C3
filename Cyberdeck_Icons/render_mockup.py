#!/usr/bin/env python3
"""
Renders an exact pixel-accurate mockup of the CYBER // HOME dashboard
(Portrait 240x320 + Landscape 320x240) using the actual 32x32 RGB565 dock icons
generated for ESP32-C3.
"""
import struct
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ICON_ROOT = Path(r"c:\Users\dixit\Desktop\Cyberdeck_Icons")
NAMES = ["APPS", "WIFI", "DIAG", "BLE", "SYS", "MEM", "PC", "CFG"]

# RGB565 UI colors converted back to RGB888
BG        = (0, 0, 0)
PANEL     = (8, 8, 16)
PANEL_ALT = (16, 20, 24)
BORDER    = (0, 138, 136)
CYAN      = (0, 255, 255)
GREEN     = (0, 255, 0)
AMBER     = (255, 165, 0)
WHITE     = (255, 255, 255)
MUTED     = (140, 142, 136)
DARK_GRAY = (49, 48, 49)


def load_rgb565_image(raw_path: Path, w: int = 32, h: int = 32) -> Image.Image:
    data = raw_path.read_bytes()
    vals = struct.unpack(f"<{w * h}H", data)
    img = Image.new("RGB", (w, h))
    px = []
    for v in vals:
        r = ((v >> 11) & 0x1F) * 255 // 31
        g = ((v >> 5) & 0x3F) * 255 // 63
        b = (v & 0x1F) * 255 // 31
        px.append((r, g, b))
    img.putdata(px)
    return img


def get_font(size: int, bold: bool = False):
    candidates = [
        r"C:\Windows\Fonts\consolab.ttf" if bold else r"C:\Windows\Fonts\consola.ttf",
        r"C:\Windows\Fonts\lucon.ttf",
    ]
    for p in candidates:
        if Path(p).exists():
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()


FONT_SM   = get_font(9, bold=True)
FONT_HERO = get_font(20, bold=True)


def draw_pill(d: ImageDraw.ImageDraw, x: int, y: int, txt: str, bg, fg):
    w = len(txt) * 6 + 8
    d.rounded_rectangle([x, y, x + w - 1, y + 11], radius=2, fill=bg)
    d.text((x + 4, y + 1), txt, fill=fg, font=FONT_SM)


def draw_panel(d: ImageDraw.ImageDraw, x: int, y: int, w: int, h: int, title: str):
    d.rectangle([x, y, x + w - 1, y + h - 1], fill=PANEL, outline=BORDER)
    d.line([(x, y), (x + 10, y)], fill=CYAN, width=1)
    d.line([(x, y), (x, y + 10)], fill=CYAN, width=1)
    d.line([(x + w - 10, y + h - 1), (x + w - 1, y + h - 1)], fill=CYAN, width=1)
    tw = len(title) * 6 + 8
    d.rectangle([x + 8, y - 4, x + 8 + tw, y + 4], fill=BG)
    d.text((x + 12, y - 4), title, fill=CYAN, font=FONT_SM)


def draw_tile(img: Image.Image, d: ImageDraw.ImageDraw, bx: int, by: int, tw: int, th: int, icon_img: Image.Image, selected: bool):
    d.rectangle([bx, by, bx + tw - 1, by + th - 1], fill=BG)
    ix = bx + (tw - 32) // 2
    iy = by + (th - 32) // 2
    img.paste(icon_img, (ix, iy))
    if selected:
        d.rectangle([bx, by, bx + tw - 1, by + th - 1], outline=CYAN)
        d.rectangle([bx + 1, by + 1, bx + tw - 2, by + th - 2], outline=CYAN)
        d.rectangle([bx, by, bx + 4, by + 1], fill=WHITE)
        d.rectangle([bx + tw - 5, by + th - 2, bx + tw - 1, by + th - 1], fill=WHITE)
        if tw >= 50:
            d.rectangle([bx + 4, by + 10, bx + 6, by + th - 11], fill=CYAN)
            d.rectangle([bx + tw - 7, by + 10, bx + tw - 5, by + th - 11], fill=CYAN)
    else:
        d.rectangle([bx, by, bx + tw - 1, by + th - 1], outline=DARK_GRAY)


def render_portrait(icons: dict[str, Image.Image], sel_idx: int = 1) -> Image.Image:
    W, H = 240, 320
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)

    # Top bar
    d.rectangle([0, 0, W - 1, 21], fill=PANEL)
    d.line([(0, 22), (W - 1, 22)], fill=CYAN)
    d.rectangle([0, 0, 3, 21], fill=CYAN)
    d.text((8, 6), "CYBER // HOME", fill=CYAN, font=FONT_SM)
    draw_pill(d, W - 114, 5, "WF", GREEN, BG)
    draw_pill(d, W - 90, 5, "BL", PANEL_ALT, GREEN)
    d.ellipse([W - 67, 7, W - 61, 13], fill=GREEN)
    d.text((W - 54, 6), "21:20N", fill=GREEN, font=FONT_SM)

    pw = W - 12
    draw_panel(d, 6, 28, pw, 56, "CHRONO // NTP")
    d.text((14, 34), "21:20:45", fill=WHITE, font=FONT_HERO)
    draw_pill(d, W - 76, 37, "NTP SYNC", GREEN, BG)
    d.text((14, 60), "2026-12-09", fill=CYAN, font=FONT_SM)
    d.text((W - 76, 60), "IST+5:30", fill=MUTED, font=FONT_SM)
    d.text((14, 72), "UPTIME:", fill=MUTED, font=FONT_SM)
    d.text((60, 72), "00d 01:42:18", fill=CYAN, font=FONT_SM)

    draw_panel(d, 6, 89, pw, 58, "NET // WIRELESS")
    draw_pill(d, 14, 97, "CONNECTED", GREEN, BG)
    d.text((82, 98), "Airtel_Shady", fill=WHITE, font=FONT_SM)
    for b in range(4):
        bh = 3 + b * 3
        d.rectangle([W - 36 + b * 4, 110 - bh, W - 34 + b * 4, 110], fill=GREEN)
    d.text((14, 115), "IP: 192.168.1.14   -52dBm", fill=CYAN, font=FONT_SM)
    d.text((14, 131), "INTERNET:", fill=MUTED, font=FONT_SM)
    draw_pill(d, 74, 129, "ONLINE 18ms", GREEN, BG)

    draw_panel(d, 6, 152, pw, 68, "CORE // TELEMETRY")
    d.text((14, 161), "CPU: 160 MHz   TEMP: 41.2C", fill=WHITE, font=FONT_SM)
    d.text((14, 173), "HEAP:  83/275 KB (70% used)", fill=WHITE, font=FONT_SM)
    d.rectangle([14, 183, W - 15, 189], outline=BORDER)
    d.rectangle([15, 184, 15 + int((W - 30) * 0.70), 188], fill=CYAN)
    d.text((14, 195), "BLE: RDY  ( 4)", fill=GREEN, font=FONT_SM)
    d.text((124, 195), "NVS: OK", fill=GREEN, font=FONT_SM)
    d.text((14, 207), "DRV:ILI9341   MIN_HEAP: 79KB", fill=MUTED, font=FONT_SM)

    # 4x2 Dock
    for i, name in enumerate(NAMES):
        col = i % 4
        row = i // 4
        bx = 6 + col * (54 + 4)
        by = 225 + row * (36 + 3)
        draw_tile(im, d, bx, by, 54, 36, icons[name], i == sel_idx)

    # Footer
    d.rectangle([0, H - 16, W - 1, H - 1], fill=PANEL)
    d.line([(0, H - 17), (W - 1, H - 17)], fill=BORDER)
    d.text((6, H - 13), "1x:NEXT 2x:OPEN HOLD:HOME", fill=MUTED, font=FONT_SM)
    tag = f"[{NAMES[sel_idx]}]"
    tw = len(tag) * 6
    draw_pill(d, W - tw - 12, H - 14, tag, CYAN, BG)
    return im


def render_landscape(icons: dict[str, Image.Image], sel_idx: int = 6) -> Image.Image:
    W, H = 320, 240
    im = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(im)

    d.rectangle([0, 0, W - 1, 21], fill=PANEL)
    d.line([(0, 22), (W - 1, 22)], fill=CYAN)
    d.rectangle([0, 0, 3, 21], fill=CYAN)
    d.text((8, 6), "CYBER // HOME", fill=CYAN, font=FONT_SM)
    draw_pill(d, W - 114, 5, "WF", GREEN, BG)
    draw_pill(d, W - 90, 5, "BL", PANEL_ALT, GREEN)
    d.ellipse([W - 67, 7, W - 61, 13], fill=GREEN)
    d.text((W - 54, 6), "21:20N", fill=GREEN, font=FONT_SM)

    half = (W - 18) // 2
    draw_panel(d, 6, 30, half, 74, "CHRONO // NTP")
    d.text((10, 39), "21:20:45", fill=WHITE, font=FONT_HERO)
    d.text((12, 68), "2026-12-09   NTP", fill=GREEN, font=FONT_SM)
    d.text((12, 84), "UP 00d 01:42:18", fill=CYAN, font=FONT_SM)

    rx = 18 + half
    draw_panel(d, 12 + half, 30, half, 74, "NET // WIFI")
    draw_pill(d, rx, 42, "CONNECTED", GREEN, BG)
    for b in range(4):
        bh = 3 + b * 2
        d.rectangle([W - 34 + b * 4, 53 - bh, W - 32 + b * 4, 53], fill=GREEN)
    d.text((rx, 60), "IP: 192.168.1.14", fill=WHITE, font=FONT_SM)
    d.text((rx, 76), "-52dBm | WAN: ONLINE", fill=CYAN, font=FONT_SM)

    draw_panel(d, 6, 111, W - 12, 68, "CORE // TELEMETRY")
    d.text((14, 124), "CPU:160MHz HEAP: 83/275K MIN: 79K T:41.2C", fill=WHITE, font=FONT_SM)
    d.rectangle([14, 138, W - 15, 145], outline=BORDER)
    d.rectangle([15, 139, 15 + int((W - 30) * 0.70), 144], fill=CYAN)
    d.text((14, 155), "BLE:RDY ( 4)  NVS:OK   DRV:ILI9341", fill=GREEN, font=FONT_SM)

    # 8x1 Dock
    for i, name in enumerate(NAMES):
        bx = 9 + i * (36 + 2)
        by = 184
        draw_tile(im, d, bx, by, 36, 36, icons[name], i == sel_idx)

    d.rectangle([0, H - 16, W - 1, H - 1], fill=PANEL)
    d.line([(0, H - 17), (W - 1, H - 17)], fill=BORDER)
    d.text((6, H - 13), "1x:NEXT 2x:OPEN HOLD:HOME", fill=MUTED, font=FONT_SM)
    tag = f"[{NAMES[sel_idx]}]"
    tw = len(tag) * 6
    draw_pill(d, W - tw - 12, H - 14, tag, CYAN, BG)
    return im


def main() -> None:
    icons32 = {n: load_rgb565_image(ICON_ROOT / n / f"{n}_32x32.rgb565", 32, 32) for n in NAMES}
    icons128 = {n: Image.open(ICON_ROOT / n / f"{n}_128.png").convert("RGBA") for n in NAMES}

    port = render_portrait(icons32, sel_idx=1)
    land = render_landscape(icons32, sel_idx=6)

    # Build combined presentation sheet (Portrait + Landscape + 8 labeled 128px master icons)
    sheet_w = 240 + 24 + 320 + 32  # 616
    sheet_h = 320 + 24 + 132 + 48  # 524
    sheet = Image.new("RGB", (sheet_w, sheet_h), (12, 16, 22))
    sd = ImageDraw.Draw(sheet)

    sd.text((16, 10), "PORTRAIT 240x320 (4x2 RGB565 DOCK, [WIFI] SELECTED)", fill=CYAN, font=FONT_SM)
    sd.text((280, 10), "LANDSCAPE 320x240 (8x1 RGB565 DOCK, [PC] SELECTED)", fill=CYAN, font=FONT_SM)
    sheet.paste(port, (16, 26))
    sd.rectangle([15, 25, 16 + 240, 26 + 320], outline=BORDER)
    sheet.paste(land, (280, 26 + 40))
    sd.rectangle([279, 26 + 39, 280 + 320, 26 + 40 + 240], outline=BORDER)

    # Bottom strip: all 8 crisp 64x64 preview icons
    strip_y = 368
    sd.text((16, strip_y), "8 CUSTOM NAVIGATION ICONS (SVG -> TRANSPARENT PNG -> RGB565 32x32 & 48x48)", fill=CYAN, font=FONT_SM)
    for i, name in enumerate(NAMES):
        x = 18 + i * 73
        y = strip_y + 20
        ic = icons128[name].resize((60, 60), Image.Resampling.LANCZOS)
        sheet.paste(ic, (x, y), ic)
        sd.text((x + (60 - len(name) * 6) // 2, y + 66), name, fill=WHITE, font=FONT_SM)

    out_path = ICON_ROOT / "nav_mockup_preview.png"
    sheet.save(out_path, format="PNG")
    print(f"Saved mockup to {out_path}")


if __name__ == "__main__":
    main()
