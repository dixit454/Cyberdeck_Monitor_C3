# CyberdeckPC_Agent (Windows 11 Telemetry Server)

Lightweight read-only Python monitoring service for the **ESP32-C3 Cyberdeck Monitor V1.2**.

## Configuration (`config.json`)
- `host`: `0.0.0.0`
- `port`: `8765`
- `auth_token`: `"cyberdeck-pc-v1"` (must match `PC Token` on the ESP32; overrideable via `CYBERDECK_PC_TOKEN` env var)
- `disk_drive`: `"C:\\"`

## Security
- Rejects non-private/non-LAN source IPs (`403 Forbidden`).
- Enforces constant-time token validation via `X-Cyberdeck-Token` or `Authorization: Bearer` (`401 Unauthorized`).
- Accepts `GET` only; no remote command execution exists.

## Endpoints
- `GET /api/status` — Combined snapshot (CPU, RAM, GPU, VRAM, Temp, SSD, Uptime, IP)
- `GET /api/cpu` — CPU utilization, per-core %, physical/logical count, frequency
- `GET /api/memory` — RAM & swap usage
- `GET /api/gpu` — NVIDIA GPU utilization, VRAM, temperature (via `nvidia-smi`)
- `GET /api/storage` — Primary SSD + partition usage

## Setup & Start

### 1. Allow Port 8765 on Private LAN in Windows Firewall (Run PowerShell as Administrator once)
```powershell
New-NetFirewallRule -DisplayName "Cyberdeck PC Agent 8765" -Direction Inbound -Protocol TCP -LocalPort 8765 -Profile Private -Action Allow
```

### 2. Start the Agent
```powershell
cd c:\Users\dixit\Desktop\CyberdeckPC_Agent
.\start_agent.bat
```
