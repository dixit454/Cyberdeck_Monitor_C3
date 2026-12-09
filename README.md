# CYBERDECK MONITOR (ESP32-C3 SuperMini + 2.8" ILI9341 TFT)

Standalone portable cyberpunk system monitor built for the **ESP32-C3 SuperMini (`HW-466AB`)**, **2.8" 240×320 SPI TFT (`KMRTM28028-SPI` / `ILI9341`)**, and an external **TTP223 capacitive touch sensor** — featuring a custom flat-design RGB565 icon navigation dock, 6-category 58-icon application launcher, Wi-Fi/BLE diagnostics, NTP clock, web configuration portal (`AP` + `STA`), NVS persistence, and Windows PC telemetry integration (`CyberdeckPC_Agent`).

![Cyberdeck Navigation UI Mockup](Cyberdeck_Icons/nav_mockup_preview.png)

---

## Repository Structure

- `platformio.ini`, `include/`, `src/` — ESP32-C3 Arduino/PlatformIO firmware (`CYBERDECK_FW_VERSION="1.0.0-c3"`)
- `CyberdeckPC_Agent/` — Read-only Windows Python telemetry server (`psutil` + `nvidia-smi` JSON API on port `8765`)
- `Cyberdeck_Icons/` — **8 custom navigation dock icons** (`APPS`, `WIFI`, `DIAG`, `BLE`, `SYS`, `MEM`, `PC`, `CFG`) with SVG masters, transparent PNGs, `32×32` & `48×48` RGB565 assets, manifest, and UI mockup generator
- `Cyberdeck_Icon_Pack/` — **58 custom flat-design app icons** across 6 categories (`System`, `PC_Monitor`, `Network`, `AI_Assistants`, `Entertainment`, `General`) compiled into `PROGMEM` (`include/cyberdeck_icons.h`)

---

## Verified Hardware & Pinout (`HW-466AB` ESP32-C3 SuperMini)

| Peripheral Pin | ESP32-C3 GPIO | Notes |
| --- | --- | --- |
| TFT `VCC` | `5V` (or `3V3`) | `U1=662K` LDO on board, `J1` open |
| TFT `GND` | `GND` | Common ground |
| TFT `CS` | `GPIO10` | SPI display chip select |
| TFT `RESET` | `GPIO7` | Display hardware reset |
| TFT `D/C` | `GPIO6` | Data/Command select |
| TFT `SDI (MOSI)` | `GPIO3` | SPI MOSI |
| TFT `SCK` | `GPIO4` | SPI SCK |
| TFT `SDO (MISO)` | `GPIO5` | SPI MISO (`0xD3` ID4 readback) |
| TFT `LED` | `GPIO0` | LEDC PWM backlight (`Q1` base via `R6`) |
| TTP223 `VCC` | `3V3` | Strictly 3.3V |
| TTP223 `I/O` | `GPIO1` | Avoids `GPIO2` strapping pin |
| TTP223 `GND` | `GND` | Common ground |

- `GPIO20` (`U0RXD`) and `GPIO21` (`U0TXD`) are free/unassigned; no microSD card is installed.
- Strapping pins `GPIO2`, `GPIO8` (onboard LED), and `GPIO9` (`BOOT`) are unused by peripherals.

---

## Features & Screens

1. **Boot Screen** — CYBERDECK startup animation, SPI `0x9341` ID probe, NVS/Flash/Wi-Fi/BLE checks
2. **Home Dashboard** — Hero clock (`NTP` synced or local), Wi-Fi/WAN status, CPU/RAM/BLE/NVS telemetry, and **8-icon `32×32` RGB565 navigation dock** (`4×2` Portrait / `8×1` Landscape) with neon-cyan selection border
3. **App Launcher (`APPS`)** — 6-category launcher grid (`58` `48×48` `PROGMEM` RGB565 icons) + app telemetry view
4. **Wi-Fi Scanner (`WIFI`)** — Non-blocking AP scan with SSID, RSSI bars, channel, and security type
5. **Network Diagnostics (`DIAG`)** — SSID, IP, gateway, DNS, RSSI, separate WAN TCP check, standalone `CYBERDECK-CFG` AP & STA web portal (`http://<ip>/` and `/api/status`)
6. **Bluetooth LE Scanner (`BLE`)** — Non-blocking BLE advertisement scan, device names, RSSI, start/stop controls
7. **System Monitor (`SYS`)** — Chip rev, CPU MHz, Flash, Heap/Min Heap sparkline, FW version, uptime, reset reason, temperature
8. **Memory & NVS (`MEM`)** — Flash capacity, sketch size, free/min/max-block heap, Preferences/NVS entry count & management
9. **PC Monitor (`PC`)** — Non-blocking 3-second polling of `CyberdeckPC_Agent` (CPU, RAM, GPU, VRAM, Temp, SSD, PC uptime)
10. **Settings & Touch Test (`CFG`)** — Brightness, screen rotation, Wi-Fi/AP/NTP/PC host options, interactive TTP223 test mode, restart

### TTP223 Touch Gestures
- **Single Tap**: Next icon / menu item
- **Double Tap**: Open / activate selected item
- **Long Press (`>= 850 ms`)**: Save (in Settings) and return to Home Dashboard

---

## Build & Upload Firmware (PlatformIO)

```powershell
pio run
pio run -t upload --upload-port COM10
pio device monitor -p COM10 -b 115200
```

## Windows Telemetry Agent (`CyberdeckPC_Agent`)

See [CyberdeckPC_Agent/README.md](CyberdeckPC_Agent/README.md) for setup, firewall rule, and `nvidia-smi` + `psutil` endpoints (`/api/status`, `/api/cpu`, `/api/memory`, `/api/gpu`, `/api/storage`) on port `8765`.
