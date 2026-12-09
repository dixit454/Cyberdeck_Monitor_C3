# Cyberdeck Icon System V1.0

Complete flat colorful rounded-square icon library (**58 original vector icons** across **6 categories**).

## Folder Layout
- `System/`, `PC_Monitor/`, `Network/`, `AI_Assistants/`, `Entertainment/`, `General/` — Per-category SVG + 256×256 & 128×128 PNGs
- `SVG/` — All 58 SVG masters (`viewBox="0 0 256 256"`)
- `PNG_256/` — Transparent 256×256 PNGs
- `PNG_128/` — Transparent 128×128 PNGs
- `manifest.json` — Machine-readable icon manifest

## Icon Manifest

| # | Icon Name | Category | File Path (SVG / PNG 128) | Description |
| --- | --- | --- | --- | --- |
| 1 | Terminal (`terminal`) | System | `System/terminal.svg` / `PNG_128/terminal.png` | Interactive shell console |
| 2 | Cmd Prompt (`command_prompt`) | System | `System/command_prompt.svg` / `PNG_128/command_prompt.png` | Command line prompt runner |
| 3 | File Mgr (`file_manager`) | System | `System/file_manager.svg` / `PNG_128/file_manager.png` | Browse storage and directories |
| 4 | Settings (`settings`) | System | `System/settings.svg` / `PNG_128/settings.png` | System configuration and NVS preferences |
| 5 | System Info (`system_info`) | System | `System/system_info.svg` / `PNG_128/system_info.png` | MCU hardware and memory overview |
| 6 | Device Mgr (`device_manager`) | System | `System/device_manager.svg` / `PNG_128/device_manager.png` | Connected peripherals and buses |
| 7 | Logs (`logs`) | System | `System/logs.svg` / `PNG_128/logs.png` | Event logs and telemetry stream |
| 8 | FW Update (`firmware_update`) | System | `System/firmware_update.svg` / `PNG_128/firmware_update.png` | OTA and flash firmware manager |
| 9 | Diagnostics (`diagnostics`) | System | `System/diagnostics.svg` / `PNG_128/diagnostics.png` | Hardware self-test and probes |
| 10 | Battery (`battery`) | System | `System/battery.svg` / `PNG_128/battery.png` | Power rail and battery gauge |
| 11 | CPU Mon (`cpu_monitor`) | PC_Monitor | `PC_Monitor/cpu_monitor.svg` / `PNG_128/cpu_monitor.png` | Processor utilization gauge |
| 12 | RAM Mon (`ram_monitor`) | PC_Monitor | `PC_Monitor/ram_monitor.svg` / `PNG_128/ram_monitor.png` | System memory usage module |
| 13 | GPU Mon (`gpu_monitor`) | PC_Monitor | `PC_Monitor/gpu_monitor.svg` / `PNG_128/gpu_monitor.png` | NVIDIA GPU and VRAM monitor |
| 14 | SSD Mon (`storage_monitor`) | PC_Monitor | `PC_Monitor/storage_monitor.svg` / `PNG_128/storage_monitor.png` | Drive capacity and SSD usage |
| 15 | Temp (`temperature`) | PC_Monitor | `PC_Monitor/temperature.svg` / `PNG_128/temperature.png` | Thermal sensor monitor |
| 16 | Fan Speed (`fan_speed`) | PC_Monitor | `PC_Monitor/fan_speed.svg` / `PNG_128/fan_speed.png` | Cooling fan RPM telemetry |
| 17 | Net Speed (`network_speed`) | PC_Monitor | `PC_Monitor/network_speed.svg` / `PNG_128/network_speed.png` | Upload and download throughput |
| 18 | PC Uptime (`pc_uptime`) | PC_Monitor | `PC_Monitor/pc_uptime.svg` / `PNG_128/pc_uptime.png` | Host system continuous runtime |
| 19 | Perf (`performance`) | PC_Monitor | `PC_Monitor/performance.svg` / `PNG_128/performance.png` | System performance benchmark |
| 20 | HW Info (`hardware_info`) | PC_Monitor | `PC_Monitor/hardware_info.svg` / `PNG_128/hardware_info.png` | Motherboard and CPU/GPU specs |
| 21 | WiFi Scan (`wifi_scanner`) | Network | `Network/wifi_scanner.svg` / `PNG_128/wifi_scanner.png` | Discover nearby 2.4 GHz access points |
| 22 | WiFi Link (`wifi_connected`) | Network | `Network/wifi_connected.svg` / `PNG_128/wifi_connected.png` | Active wireless connection status |
| 23 | WiFi AP (`wifi_ap`) | Network | `Network/wifi_ap.svg` / `PNG_128/wifi_ap.png` | CYBERDECK-CFG setup hotspot |
| 24 | Bluetooth (`bluetooth`) | Network | `Network/bluetooth.svg` / `PNG_128/bluetooth.png` | Bluetooth LE subsystem |
| 25 | BLE Scan (`bluetooth_scanner`) | Network | `Network/bluetooth_scanner.svg` / `PNG_128/bluetooth_scanner.png` | Scan nearby BLE advertisements |
| 26 | Net Diag (`network_diagnostics`) | Network | `Network/network_diagnostics.svg` / `PNG_128/network_diagnostics.png` | IP, gateway, DNS and WAN probes |
| 27 | Internet (`internet_status`) | Network | `Network/internet_status.svg` / `PNG_128/internet_status.png` | External WAN reachability check |
| 28 | Signal (`signal_strength`) | Network | `Network/signal_strength.svg` / `PNG_128/signal_strength.png` | Wireless RSSI quality bars |
| 29 | Ollama (`ollama`) | AI_Assistants | `AI_Assistants/ollama.svg` / `PNG_128/ollama.png` | Local inference runtime (original symbol) |
| 30 | OpenCode (`opencode`) | AI_Assistants | `AI_Assistants/opencode.svg` / `PNG_128/opencode.png` | AI coding CLI agent (original symbol) |
| 31 | Hermes (`hermes_agent`) | AI_Assistants | `AI_Assistants/hermes_agent.svg` / `PNG_128/hermes_agent.png` | Autonomous agent relay (original symbol) |
| 32 | AI Assist (`ai_assistant`) | AI_Assistants | `AI_Assistants/ai_assistant.svg` / `PNG_128/ai_assistant.png` | Conversational AI assistant |
| 33 | Local LLM (`local_llm`) | AI_Assistants | `AI_Assistants/local_llm.svg` / `PNG_128/local_llm.png` | On-device neural model engine |
| 34 | Code Edit (`code_editor`) | AI_Assistants | `AI_Assistants/code_editor.svg` / `PNG_128/code_editor.png` | Source editor and syntax workspace |
| 35 | Python (`python`) | AI_Assistants | `AI_Assistants/python.svg` / `PNG_128/python.png` | Python scripting environment (original symbol) |
| 36 | ESP32 Dev (`esp32_dev`) | AI_Assistants | `AI_Assistants/esp32_dev.svg` / `PNG_128/esp32_dev.png` | ESP32-C3 embedded SDK and pins |
| 37 | SBC / Pi (`raspberry_pi`) | AI_Assistants | `AI_Assistants/raspberry_pi.svg` / `PNG_128/raspberry_pi.png` | Single-board Linux computer (original symbol) |
| 38 | Model Mgr (`ai_model_manager`) | AI_Assistants | `AI_Assistants/ai_model_manager.svg` / `PNG_128/ai_model_manager.png` | Manage quantized local AI models |
| 39 | Games (`games`) | Entertainment | `Entertainment/games.svg` / `PNG_128/games.png` | Arcade and mini-games hub |
| 40 | Gamepad (`game_controller`) | Entertainment | `Entertainment/game_controller.svg` / `PNG_128/game_controller.png` | Controller and input hub |
| 41 | Game Lib (`steam_library`) | Entertainment | `Entertainment/steam_library.svg` / `PNG_128/steam_library.png` | PC game library (original symbol) |
| 42 | Music (`music`) | Entertainment | `Entertainment/music.svg` / `PNG_128/music.png` | Audio synthesizer and player |
| 43 | Video (`video`) | Entertainment | `Entertainment/video.svg` / `PNG_128/video.png` | Video playback and streaming |
| 44 | Media (`media_player`) | Entertainment | `Entertainment/media_player.svg` / `PNG_128/media_player.png` | Multimedia transport controls |
| 45 | Photos (`photos`) | Entertainment | `Entertainment/photos.svg` / `PNG_128/photos.png` | Image viewer and snapshots |
| 46 | Gallery (`gallery`) | Entertainment | `Entertainment/gallery.svg` / `PNG_128/gallery.png` | Multi-tile media album |
| 47 | Retro (`retro_gaming`) | Entertainment | `Entertainment/retro_gaming.svg` / `PNG_128/retro_gaming.png` | 8-bit pixel arcade launcher |
| 48 | Emulator (`emulator`) | Entertainment | `Entertainment/emulator.svg` / `PNG_128/emulator.png` | ROM cartridge emulator |
| 49 | Browser (`browser`) | General | `General/browser.svg` / `PNG_128/browser.png` | Local web portal and HTTP browser |
| 50 | Calc (`calculator`) | General | `General/calculator.svg` / `PNG_128/calculator.png` | Numeric utility calculator |
| 51 | Calendar (`calendar`) | General | `General/calendar.svg` / `PNG_128/calendar.png` | Date and schedule tracker |
| 52 | Clock (`clock`) | General | `General/clock.svg` / `PNG_128/clock.png` | NTP synchronized wall clock |
| 53 | Notes (`notes`) | General | `General/notes.svg` / `PNG_128/notes.png` | Quick scratchpad and reminders |
| 54 | Weather (`weather`) | General | `General/weather.svg` / `PNG_128/weather.png` | Forecast and atmospheric conditions |
| 55 | Camera (`camera`) | General | `General/camera.svg` / `PNG_128/camera.png` | Optical capture and lens |
| 56 | Downloads (`downloads`) | General | `General/downloads.svg` / `PNG_128/downloads.png` | Package and asset transfers |
| 57 | App Grid (`applications`) | General | `General/applications.svg` / `PNG_128/applications.png` | All applications launcher |
| 58 | About (`information`) | General | `General/information.svg` / `PNG_128/information.png` | Cyberdeck build and license info |
