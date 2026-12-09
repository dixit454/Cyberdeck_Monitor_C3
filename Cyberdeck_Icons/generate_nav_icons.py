#!/usr/bin/env python3
"""
CYBERDECK V1.0 — Custom Navigation Icon Generator (8 Icons)
Generates:
  Cyberdeck_Icons/<NAME>/
    <NAME>.svg
    <NAME>.png            (256x256 transparent RGBA)
    <NAME>_128.png        (128x128 transparent RGBA)
    <NAME>_48.png         (48x48 transparent RGBA)
    <NAME>_32.png         (32x32 transparent RGBA)
    <NAME>_32x32.rgb565   (raw uint16_t LE binary)
    <NAME>_48x48.rgb565   (raw uint16_t LE binary)
    <NAME>_rgb565.h       (per-icon C header)
Plus ESP32-C3 PROGMEM header:
  Cyberdeck_Monitor_C3/include/cyberdeck_nav_icons.h
"""

from __future__ import annotations

import json
import struct
from pathlib import Path

import resvg_py
from PIL import Image

OUT_ROOT = Path(r"c:\Users\dixit\Desktop\Cyberdeck_Icons")
FW_HEADER = Path(r"c:\Users\dixit\Desktop\Cyberdeck_Monitor_C3\include\cyberdeck_nav_icons.h")

BG_COL = "#000000"  # Dashboard canvas background for crisp anti-aliased blending to RGB565


def svg_wrap(uid: str, c1: str, c2: str, c3: str, inner: str) -> str:
    return f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" width="256" height="256">
  <defs>
    <linearGradient id="bg_{uid}" x1="0%" y1="0%" x2="100%" y2="100%">
      <stop offset="0%" stop-color="{c1}"/>
      <stop offset="55%" stop-color="{c2}"/>
      <stop offset="100%" stop-color="{c3}"/>
    </linearGradient>
    <linearGradient id="shine_{uid}" x1="0%" y1="0%" x2="0%" y2="100%">
      <stop offset="0%" stop-color="#FFFFFF" stop-opacity="0.26"/>
      <stop offset="45%" stop-color="#FFFFFF" stop-opacity="0.04"/>
      <stop offset="100%" stop-color="#000000" stop-opacity="0.14"/>
    </linearGradient>
  </defs>
  <rect x="10" y="10" width="236" height="236" rx="52" fill="url(#bg_{uid})"/>
  <rect x="10" y="10" width="236" height="236" rx="52" fill="url(#shine_{uid})"/>
  <rect x="13" y="13" width="230" height="230" rx="49" fill="none" stroke="#FFFFFF" stroke-opacity="0.22" stroke-width="4"/>
  {inner}
</svg>
'''


ICONS = [
    {
        "name": "APPS",
        "title": "Application Launcher",
        "screen": "SCREEN_LAUNCHER",
        "color_name": "Purple",
        "c1": "#A855F7", "c2": "#7C3AED", "c3": "#4C1D95",
        "desc": "Four colorful application tiles launcher icon",
        "inner": """
          <rect x="50" y="50" width="68" height="68" rx="18" fill="#22D3EE"/>
          <rect x="138" y="50" width="68" height="68" rx="18" fill="#FACC15"/>
          <rect x="50" y="138" width="68" height="68" rx="18" fill="#34D399"/>
          <rect x="138" y="138" width="68" height="68" rx="18" fill="#FB7185"/>
          <circle cx="84" cy="84" r="13" fill="#FFFFFF" fill-opacity="0.90"/>
          <rect x="157" y="69" width="30" height="30" rx="8" fill="#FFFFFF" fill-opacity="0.90"/>
          <polygon points="84,155 101,187 67,187" fill="#FFFFFF" fill-opacity="0.90"/>
          <rect x="155" y="164" width="34" height="16" rx="8" fill="#FFFFFF" fill-opacity="0.92"/>
        """,
    },
    {
        "name": "WIFI",
        "title": "Wi-Fi Scanner",
        "screen": "SCREEN_WIFI_SCAN",
        "color_name": "Cyan",
        "c1": "#22D3EE", "c2": "#06B6D4", "c3": "#0E7490",
        "desc": "Bold wireless signal waves icon",
        "inner": """
          <path d="M44 104 A118 118 0 0 1 212 104" fill="none" stroke="#FFFFFF" stroke-width="22" stroke-linecap="round"/>
          <path d="M72 138 A78 78 0 0 1 184 138" fill="none" stroke="#FFFFFF" stroke-width="22" stroke-linecap="round"/>
          <path d="M100 172 A40 40 0 0 1 156 172" fill="none" stroke="#FFFFFF" stroke-width="22" stroke-linecap="round"/>
          <circle cx="128" cy="202" r="16" fill="#FFFFFF"/>
        """,
    },
    {
        "name": "DIAG",
        "title": "Network Diagnostics",
        "screen": "SCREEN_NET_DIAG",
        "color_name": "Orange",
        "c1": "#FB923C", "c2": "#F97316", "c3": "#C2410C",
        "desc": "Oscilloscope / diagnostic pulse waveform icon",
        "inner": """
          <rect x="40" y="54" width="176" height="148" rx="22" fill="#7C2D12" fill-opacity="0.38" stroke="#FFFFFF" stroke-width="10"/>
          <line x1="50" y1="128" x2="206" y2="128" stroke="#FFFFFF" stroke-opacity="0.28" stroke-width="4" stroke-dasharray="10 8"/>
          <polyline points="48,136 80,136 96,94 116,174 140,76 160,152 176,128 208,128"
                    fill="none" stroke="#FFFFFF" stroke-width="16" stroke-linecap="round" stroke-linejoin="round"/>
          <circle cx="140" cy="76" r="10" fill="#A7F3D0"/>
        """,
    },
    {
        "name": "BLE",
        "title": "Bluetooth Scanner",
        "screen": "SCREEN_BLE_SCAN",
        "color_name": "Blue",
        "c1": "#60A5FA", "c2": "#2563EB", "c3": "#1E40AF",
        "desc": "Bluetooth rune on vibrant blue rounded square",
        "inner": """
          <circle cx="128" cy="128" r="78" fill="#1D4ED8" fill-opacity="0.42"/>
          <polyline points="90,88 168,164 128,202 128,54 168,92 90,168"
                    fill="none" stroke="#FFFFFF" stroke-width="20" stroke-linecap="round" stroke-linejoin="round"/>
        """,
    },
    {
        "name": "SYS",
        "title": "System Monitor",
        "screen": "SCREEN_SYS_MON",
        "color_name": "Green",
        "c1": "#34D399", "c2": "#10B981", "c3": "#047857",
        "desc": "Microprocessor IC chip with pins",
        "inner": """
          <g fill="#FEF08A">
            <rect x="82" y="34" width="16" height="28" rx="5"/>
            <rect x="120" y="34" width="16" height="28" rx="5"/>
            <rect x="158" y="34" width="16" height="28" rx="5"/>
            <rect x="82" y="194" width="16" height="28" rx="5"/>
            <rect x="120" y="194" width="16" height="28" rx="5"/>
            <rect x="158" y="194" width="16" height="28" rx="5"/>
            <rect x="34" y="82" width="28" height="16" rx="5"/>
            <rect x="34" y="120" width="28" height="16" rx="5"/>
            <rect x="34" y="158" width="28" height="16" rx="5"/>
            <rect x="194" y="82" width="28" height="16" rx="5"/>
            <rect x="194" y="120" width="28" height="16" rx="5"/>
            <rect x="194" y="158" width="28" height="16" rx="5"/>
          </g>
          <rect x="64" y="64" width="128" height="128" rx="22" fill="#FFFFFF"/>
          <rect x="92" y="92" width="72" height="72" rx="12" fill="#065F46"/>
          <rect x="110" y="110" width="36" height="36" rx="6" fill="#34D399"/>
        """,
    },
    {
        "name": "MEM",
        "title": "Memory & Storage",
        "screen": "SCREEN_STORAGE",
        "color_name": "Violet",
        "c1": "#C084FC", "c2": "#8B5CF6", "c3": "#5B21B6",
        "desc": "RAM memory module with IC dies and gold edge pins",
        "inner": """
          <rect x="36" y="72" width="184" height="92" rx="16" fill="#FFFFFF"/>
          <rect x="52" y="90" width="30" height="52" rx="6" fill="#4C1D95"/>
          <rect x="92" y="90" width="30" height="52" rx="6" fill="#4C1D95"/>
          <rect x="134" y="90" width="30" height="52" rx="6" fill="#4C1D95"/>
          <rect x="174" y="90" width="30" height="52" rx="6" fill="#4C1D95"/>
          <rect x="118" y="150" width="20" height="18" rx="4" fill="#7C3AED"/>
          <g fill="#FACC15">
            <rect x="48" y="168" width="14" height="22" rx="4"/>
            <rect x="70" y="168" width="14" height="22" rx="4"/>
            <rect x="92" y="168" width="14" height="22" rx="4"/>
            <rect x="148" y="168" width="14" height="22" rx="4"/>
            <rect x="170" y="168" width="14" height="22" rx="4"/>
            <rect x="192" y="168" width="14" height="22" rx="4"/>
          </g>
        """,
    },
    {
        "name": "PC",
        "title": "PC Telemetry",
        "screen": "SCREEN_PC_MON",
        "color_name": "Dark Blue",
        "c1": "#2563EB", "c2": "#1E3A8A", "c3": "#0F172A",
        "desc": "Desktop computer monitor and tower icon",
        "inner": """
          <rect x="36" y="54" width="136" height="104" rx="14" fill="#FFFFFF"/>
          <rect x="50" y="68" width="108" height="72" rx="6" fill="#0F172A"/>
          <rect x="62" y="102" width="18" height="28" rx="3" fill="#22D3EE"/>
          <rect x="88" y="88" width="18" height="42" rx="3" fill="#34D399"/>
          <rect x="114" y="78" width="18" height="52" rx="3" fill="#FBBF24"/>
          <rect x="92" y="158" width="24" height="22" fill="#E2E8F0"/>
          <rect x="68" y="180" width="72" height="14" rx="7" fill="#FFFFFF"/>
          <rect x="180" y="64" width="42" height="130" rx="10" fill="#E2E8F0"/>
          <rect x="190" y="78" width="22" height="10" rx="4" fill="#1E3A8A"/>
          <rect x="190" y="96" width="22" height="10" rx="4" fill="#1E3A8A"/>
          <circle cx="201" cy="172" r="8" fill="#22D3EE"/>
        """,
    },
    {
        "name": "CFG",
        "title": "Configuration",
        "screen": "SCREEN_SETTINGS",
        "color_name": "Amber",
        "c1": "#FBBF24", "c2": "#F59E0B", "c3": "#B45309",
        "desc": "Settings mechanical gear icon",
        "inner": """
          <g fill="#FFFFFF">
            <rect x="112" y="38" width="32" height="180" rx="10"/>
            <rect x="38" y="112" width="180" height="32" rx="10"/>
            <rect x="112" y="38" width="32" height="180" rx="10" transform="rotate(45 128 128)"/>
            <rect x="112" y="38" width="32" height="180" rx="10" transform="rotate(-45 128 128)"/>
            <circle cx="128" cy="128" r="62"/>
          </g>
          <circle cx="128" cy="128" r="30" fill="#B45309"/>
          <circle cx="128" cy="128" r="14" fill="#FEF3C7"/>
        """,
    },
]


def rgba_to_rgb565_list(img: Image.Image, bg_hex: str = BG_COL) -> list[int]:
    """Composite transparent RGBA onto dashboard black and convert to RGB565."""
    bg = Image.new("RGBA", img.size, bg_hex + "FF")
    comp = Image.alpha_composite(bg, img.convert("RGBA")).convert("RGB")
    out: list[int] = []
    for r, g, b in comp.getdata():
        val = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
        out.append(val)
    return out


def write_rgb565_header(path: Path, sym: str, w: int, h: int, pixels: list[int]) -> None:
    lines = [
        "#pragma once",
        "#include <stdint.h>",
        "#include <pgmspace.h>",
        "",
        f"static const uint16_t {sym}[{len(pixels)}] PROGMEM = {{",
    ]
    for i in range(0, len(pixels), 16):
        chunk = ", ".join(f"0x{v:04X}" for v in pixels[i : i + 16])
        lines.append(f"  {chunk},")
    lines.append("};")
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def main() -> None:
    OUT_ROOT.mkdir(parents=True, exist_ok=True)
    manifest: list[dict[str, str]] = []

    fw_lines = [
        "#pragma once",
        "// AUTO-GENERATED BY Cyberdeck_Icons/generate_nav_icons.py",
        "// Exactly 8 custom navigation icons (32x32 + 48x48 RGB565 PROGMEM)",
        "#include <stdint.h>",
        "#include <pgmspace.h>",
        "",
        "constexpr uint8_t NAV_ICON_COUNT = 8;",
        "constexpr uint8_t NAV_ICON_W32   = 32;",
        "constexpr uint8_t NAV_ICON_H32   = 32;",
        "constexpr uint8_t NAV_ICON_W48   = 48;",
        "constexpr uint8_t NAV_ICON_H48   = 48;",
        "",
        "struct CyberNavIcon {",
        "  const char* name;",
        "  const char* title;",
        "  const uint16_t* bmp32;",
        "  uint16_t accentColor;",
        "};",
        "",
    ]

    accent_565 = {
        "APPS": "0xC4DF",
        "WIFI": "0x07FF",
        "DIAG": "0xFD20",
        "BLE":  "0x3B9F",
        "SYS":  "0x07E0",
        "MEM":  "0xA33F",
        "PC":   "0x4D9F",
        "CFG":  "0xFDE0",
    }

    for item in ICONS:
        name = item["name"]
        idir = OUT_ROOT / name
        idir.mkdir(parents=True, exist_ok=True)

        svg_src = svg_wrap(name.lower(), item["c1"], item["c2"], item["c3"], item["inner"])
        svg_path = idir / f"{name}.svg"
        svg_path.write_text(svg_src, encoding="utf-8")

        # Rasterize 256x256 transparent PNG cleanly via resvg
        png256_bytes = resvg_py.svg_to_bytes(svg_src, width=256, height=256)
        png256_path = idir / f"{name}.png"
        png256_path.write_bytes(png256_bytes)

        base_img = Image.open(png256_path).convert("RGBA")

        for sz, suffix in [(128, "_128.png"), (48, "_48.png"), (32, "_32.png")]:
            resized = base_img.resize((sz, sz), Image.Resampling.LANCZOS)
            resized.save(idir / f"{name}{suffix}", format="PNG")

        # Generate raw RGB565 binaries (32x32 & 48x48) + per-icon C header
        img32 = base_img.resize((32, 32), Image.Resampling.LANCZOS)
        img48 = base_img.resize((48, 48), Image.Resampling.LANCZOS)
        px32 = rgba_to_rgb565_list(img32)
        px48 = rgba_to_rgb565_list(img48)

        (idir / f"{name}_32x32.rgb565").write_bytes(struct.pack(f"<{len(px32)}H", *px32))
        (idir / f"{name}_48x48.rgb565").write_bytes(struct.pack(f"<{len(px48)}H", *px48))

        h_lines = [
            "#pragma once",
            "#include <stdint.h>",
            "#include <pgmspace.h>",
            "",
            f"static const uint16_t nav_{name.lower()}_32[{len(px32)}] PROGMEM = {{",
        ]
        for i in range(0, len(px32), 16):
            h_lines.append("  " + ", ".join(f"0x{v:04X}" for v in px32[i : i + 16]) + ",")
        h_lines.append("};")
        h_lines.append("")
        h_lines.append(f"static const uint16_t nav_{name.lower()}_48[{len(px48)}] PROGMEM = {{")
        for i in range(0, len(px48), 16):
            h_lines.append("  " + ", ".join(f"0x{v:04X}" for v in px48[i : i + 16]) + ",")
        h_lines.append("};")
        (idir / f"{name}_rgb565.h").write_text("\n".join(h_lines) + "\n", encoding="utf-8")

        # Add 32x32 bitmap array directly to consolidated firmware header (16 KB total in Flash)
        fw_lines.append(f"static const uint16_t nav_icon_{name.lower()}_32[{len(px32)}] PROGMEM = {{")
        for i in range(0, len(px32), 16):
            fw_lines.append("  " + ", ".join(f"0x{v:04X}" for v in px32[i : i + 16]) + ",")
        fw_lines.append("};")
        fw_lines.append("")

        manifest.append({
            "name": name,
            "title": item["title"],
            "screen": item["screen"],
            "color": item["color_name"],
            "description": item["desc"],
            "svg": f"{name}/{name}.svg",
            "png_256": f"{name}/{name}.png",
            "png_128": f"{name}/{name}_128.png",
            "png_48": f"{name}/{name}_48.png",
            "png_32": f"{name}/{name}_32.png",
            "rgb565_32": f"{name}/{name}_32x32.rgb565",
            "rgb565_48": f"{name}/{name}_48x48.rgb565",
        })

    fw_lines.append("static const CyberNavIcon NAV_ICONS[NAV_ICON_COUNT] = {")
    for item in ICONS:
        name = item["name"]
        fw_lines.append(
            f'  {{"{name}", "{item["title"]}", nav_icon_{name.lower()}_32, {accent_565[name]}}},'
        )
    fw_lines.append("};")

    FW_HEADER.write_text("\n".join(fw_lines) + "\n", encoding="utf-8")
    (OUT_ROOT / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Generated {len(ICONS)} icons in {OUT_ROOT} and firmware header {FW_HEADER}")


if __name__ == "__main__":
    main()
