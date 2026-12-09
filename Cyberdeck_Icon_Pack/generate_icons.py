"""
Cyberdeck Icon System V1.0 — Asset Generator
Generates 58 original flat colorful rounded-square icons across 6 categories:
- SVG master files (256x256 viewBox)
- Transparent PNGs (256x256 and 128x128)
- Category folders + SVG/, PNG_256/, PNG_128/
- manifest.json + README.md
- ESP32-C3 PROGMEM RGB565 header (48x48 thumbnails)
"""

import io
import json
from pathlib import Path
from PIL import Image
import resvg_py

ROOT = Path(__file__).resolve().parent
ESP_INCLUDE = ROOT.parent / "Cyberdeck_Monitor_C3" / "include"

CATEGORIES = [
    ("System", "System Tools"),
    ("PC_Monitor", "PC Monitoring"),
    ("Network", "Wi-Fi & Bluetooth"),
    ("AI_Assistants", "AI Coding Assistants"),
    ("Entertainment", "Games & Entertainment"),
    ("General", "General Applications"),
]


def wrap_svg(grad_id: str, c1: str, c2: str, body: str, border_col: str = "rgba(255,255,255,0.24)") -> str:
    return (
        '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" width="256" height="256">\n'
        '  <defs>\n'
        f'    <linearGradient id="{grad_id}" x1="0%" y1="0%" x2="100%" y2="100%">\n'
        f'      <stop offset="0%" stop-color="{c1}"/>\n'
        f'      <stop offset="100%" stop-color="{c2}"/>\n'
        '    </linearGradient>\n'
        '  </defs>\n'
        f'  <rect x="16" y="16" width="224" height="224" rx="50" fill="url(#{grad_id})" '
        f'stroke="{border_col}" stroke-width="5"/>\n'
        f'  {body}\n'
        '</svg>\n'
    )


def icon_defs():
    """Return list of (id, name, category, description, svg_str)."""
    items = []

    def add(icon_id, name, cat, desc, c1, c2, body):
        items.append((icon_id, name, cat, desc, wrap_svg(f"g_{icon_id}", c1, c2, body)))

    # =========================================================================
    # A. SYSTEM TOOLS (10)
    # =========================================================================
    add("terminal", "Terminal", "System", "Interactive shell console",
        "#0F2027", "#203A43",
        '<rect x="48" y="56" width="160" height="144" rx="20" fill="#091318" stroke="#00F5FF" stroke-width="8"/>'
        '<path d="M74 102 L106 128 L74 154" fill="none" stroke="#00FF88" stroke-width="14" stroke-linecap="round" stroke-linejoin="round"/>'
        '<rect x="120" y="144" width="52" height="14" rx="7" fill="#00F5FF"/>')

    add("command_prompt", "Cmd Prompt", "System", "Command line prompt runner",
        "#1E3C72", "#2A5298",
        '<rect x="46" y="56" width="164" height="144" rx="18" fill="#0E1B36" stroke="#FFFFFF" stroke-width="7"/>'
        '<rect x="46" y="56" width="164" height="32" rx="14" fill="#3B82F6"/>'
        '<circle cx="72" cy="72" r="7" fill="#FFFFFF"/>'
        '<circle cx="96" cy="72" r="7" fill="#93C5FD"/>'
        '<path d="M76 120 L102 140 L76 160" fill="none" stroke="#FFFFFF" stroke-width="13" stroke-linecap="round" stroke-linejoin="round"/>'
        '<rect x="116" y="152" width="44" height="12" rx="6" fill="#38BDF8"/>')

    add("file_manager", "File Mgr", "System", "Browse storage and directories",
        "#F59E0B", "#D97706",
        '<path d="M48 82 C48 68 58 60 72 60 H108 L124 80 H186 C198 80 208 90 208 102 V178 C208 190 198 200 186 200 H70 C58 200 48 190 48 178 Z" fill="#FEF3C7"/>'
        '<rect x="48" y="96" width="160" height="104" rx="18" fill="#FFFFFF"/>'
        '<rect x="76" y="128" width="104" height="14" rx="7" fill="#F59E0B"/>'
        '<rect x="76" y="156" width="72" height="14" rx="7" fill="#FBBF24"/>')

    add("settings", "Settings", "System", "System configuration and NVS preferences",
        "#475569", "#1E293B",
        '<circle cx="128" cy="128" r="52" fill="none" stroke="#E2E8F0" stroke-width="22" stroke-dasharray="22 19"/>'
        '<circle cx="128" cy="128" r="38" fill="#38BDF8"/>'
        '<circle cx="128" cy="128" r="18" fill="#0F172A"/>')

    add("system_info", "System Info", "System", "MCU hardware and memory overview",
        "#0284C7", "#0369A1",
        '<circle cx="128" cy="128" r="68" fill="#FFFFFF"/>'
        '<circle cx="128" cy="86" r="13" fill="#0284C7"/>'
        '<rect x="116" y="112" width="24" height="66" rx="12" fill="#0284C7"/>')

    add("device_manager", "Device Mgr", "System", "Connected peripherals and buses",
        "#0D9488", "#115E59",
        '<rect x="76" y="76" width="104" height="104" rx="18" fill="#FFFFFF"/>'
        '<rect x="98" y="98" width="60" height="60" rx="10" fill="#0D9488"/>'
        '<path d="M96 48 V76 M128 48 V76 M160 48 V76 M96 180 V208 M128 180 V208 M160 180 V208 '
        'M48 96 H76 M48 128 H76 M48 160 H76 M180 96 H208 M180 128 H208 M180 160 H208" '
        'stroke="#99F6E4" stroke-width="12" stroke-linecap="round"/>')

    add("logs", "Logs", "System", "Event logs and telemetry stream",
        "#6366F1", "#4338CA",
        '<rect x="58" y="48" width="140" height="160" rx="20" fill="#FFFFFF"/>'
        '<rect x="80" y="78" width="96" height="14" rx="7" fill="#6366F1"/>'
        '<rect x="80" y="110" width="96" height="14" rx="7" fill="#818CF8"/>'
        '<rect x="80" y="142" width="70" height="14" rx="7" fill="#818CF8"/>'
        '<circle cx="168" cy="174" r="14" fill="#10B981"/>')

    add("firmware_update", "FW Update", "System", "OTA and flash firmware manager",
        "#10B981", "#059669",
        '<circle cx="128" cy="128" r="68" fill="none" stroke="#FFFFFF" stroke-width="16" stroke-dasharray="170 44" stroke-linecap="round"/>'
        '<path d="M128 164 V92 M100 118 L128 88 L156 118" fill="none" stroke="#FFFFFF" stroke-width="16" stroke-linecap="round" stroke-linejoin="round"/>')

    add("diagnostics", "Diagnostics", "System", "Hardware self-test and probes",
        "#EF4444", "#B91C1C",
        '<rect x="48" y="64" width="160" height="128" rx="22" fill="#FFFFFF"/>'
        '<path d="M64 134 H96 L114 94 L138 164 L158 118 L174 134 H192" fill="none" stroke="#EF4444" stroke-width="13" stroke-linecap="round" stroke-linejoin="round"/>')

    add("battery", "Battery", "System", "Power rail and battery gauge",
        "#22C55E", "#15803D",
        '<rect x="52" y="84" width="138" height="88" rx="18" fill="none" stroke="#FFFFFF" stroke-width="14"/>'
        '<rect x="192" y="108" width="16" height="40" rx="6" fill="#FFFFFF"/>'
        '<rect x="70" y="102" width="44" height="52" rx="8" fill="#FFFFFF"/>'
        '<rect x="124" y="102" width="46" height="52" rx="8" fill="#BBF7D0"/>')

    # =========================================================================
    # B. PC MONITORING (10)
    # =========================================================================
    add("cpu_monitor", "CPU Mon", "PC_Monitor", "Processor utilization gauge",
        "#06B6D4", "#0284C7",
        '<rect x="72" y="72" width="112" height="112" rx="18" fill="#FFFFFF"/>'
        '<rect x="96" y="96" width="64" height="64" rx="10" fill="#0284C7"/>'
        '<path d="M96 46 V72 M128 46 V72 M160 46 V72 M96 184 V210 M128 184 V210 M160 184 V210 '
        'M46 96 H72 M46 128 H72 M46 160 H72 M184 96 H210 M184 128 H210 M184 160 H210" '
        'stroke="#E0F2FE" stroke-width="12" stroke-linecap="round"/>')

    add("ram_monitor", "RAM Mon", "PC_Monitor", "System memory usage module",
        "#8B5CF6", "#6D28D9",
        '<rect x="44" y="86" width="168" height="72" rx="14" fill="#FFFFFF"/>'
        '<rect x="62" y="104" width="32" height="36" rx="6" fill="#7C3AED"/>'
        '<rect x="112" y="104" width="32" height="36" rx="6" fill="#7C3AED"/>'
        '<rect x="162" y="104" width="32" height="36" rx="6" fill="#7C3AED"/>'
        '<path d="M68 158 V182 M96 158 V182 M128 158 V182 M160 158 V182 M188 158 V182" '
        'stroke="#DDD6FE" stroke-width="12" stroke-linecap="round"/>')

    add("gpu_monitor", "GPU Mon", "PC_Monitor", "NVIDIA GPU and VRAM monitor",
        "#16A34A", "#065F46",
        '<rect x="44" y="76" width="168" height="104" rx="20" fill="#FFFFFF"/>'
        '<circle cx="96" cy="128" r="30" fill="#16A34A"/>'
        '<circle cx="96" cy="128" r="11" fill="#FFFFFF"/>'
        '<circle cx="164" cy="128" r="30" fill="#16A34A"/>'
        '<circle cx="164" cy="128" r="11" fill="#FFFFFF"/>')

    add("storage_monitor", "SSD Mon", "PC_Monitor", "Drive capacity and SSD usage",
        "#3B82F6", "#1D4ED8",
        '<rect x="56" y="54" width="144" height="148" rx="22" fill="#FFFFFF"/>'
        '<circle cx="128" cy="112" r="36" fill="#3B82F6"/>'
        '<circle cx="128" cy="112" r="13" fill="#FFFFFF"/>'
        '<rect x="82" y="164" width="92" height="16" rx="8" fill="#1D4ED8"/>')

    add("temperature", "Temp", "PC_Monitor", "Thermal sensor monitor",
        "#F97316", "#DC2626",
        '<rect x="108" y="48" width="40" height="114" rx="20" fill="#FFFFFF"/>'
        '<circle cx="128" cy="172" r="38" fill="#FFFFFF"/>'
        '<rect x="120" y="78" width="16" height="86" rx="8" fill="#EF4444"/>'
        '<circle cx="128" cy="172" r="22" fill="#EF4444"/>')

    add("fan_speed", "Fan Speed", "PC_Monitor", "Cooling fan RPM telemetry",
        "#0EA5E9", "#0369A1",
        '<circle cx="128" cy="128" r="70" fill="none" stroke="#BAE6FD" stroke-width="10"/>'
        '<path d="M128 128 C128 84 166 72 174 102 C180 124 150 128 128 128 Z" fill="#FFFFFF"/>'
        '<path d="M128 128 C172 128 184 166 154 174 C132 180 128 150 128 128 Z" fill="#FFFFFF"/>'
        '<path d="M128 128 C128 172 90 184 82 154 C76 132 106 128 128 128 Z" fill="#FFFFFF"/>'
        '<path d="M128 128 C84 128 72 90 102 82 C124 76 128 106 128 128 Z" fill="#FFFFFF"/>'
        '<circle cx="128" cy="128" r="16" fill="#0284C7" stroke="#FFFFFF" stroke-width="6"/>')

    add("network_speed", "Net Speed", "PC_Monitor", "Upload and download throughput",
        "#14B8A6", "#0F766E",
        '<path d="M92 174 V82 M62 110 L92 78 L122 110" fill="none" stroke="#FFFFFF" stroke-width="16" stroke-linecap="round" stroke-linejoin="round"/>'
        '<path d="M164 82 V174 M134 146 L164 178 L194 146" fill="none" stroke="#99F6E4" stroke-width="16" stroke-linecap="round" stroke-linejoin="round"/>')

    add("pc_uptime", "PC Uptime", "PC_Monitor", "Host system continuous runtime",
        "#EC4899", "#BE185D",
        '<circle cx="128" cy="134" r="64" fill="none" stroke="#FFFFFF" stroke-width="16"/>'
        '<rect x="108" y="48" width="40" height="14" rx="7" fill="#FFFFFF"/>'
        '<path d="M128 134 V96 M128 134 L158 152" fill="none" stroke="#FDE047" stroke-width="14" stroke-linecap="round"/>')

    add("performance", "Perf", "PC_Monitor", "System performance benchmark",
        "#F59E0B", "#EA580C",
        '<path d="M56 168 A72 72 0 0 1 200 168" fill="none" stroke="#FFFFFF" stroke-width="20" stroke-linecap="round"/>'
        '<path d="M128 168 L174 114" fill="none" stroke="#FEF08A" stroke-width="16" stroke-linecap="round"/>'
        '<circle cx="128" cy="168" r="18" fill="#FFFFFF"/>')

    add("hardware_info", "HW Info", "PC_Monitor", "Motherboard and CPU/GPU specs",
        "#64748B", "#334155",
        '<rect x="52" y="52" width="152" height="152" rx="18" fill="#FFFFFF"/>'
        '<rect x="74" y="74" width="52" height="52" rx="8" fill="#0EA5E9"/>'
        '<rect x="142" y="74" width="40" height="22" rx="6" fill="#475569"/>'
        '<rect x="142" y="108" width="40" height="22" rx="6" fill="#475569"/>'
        '<rect x="74" y="146" width="108" height="16" rx="8" fill="#10B981"/>'
        '<rect x="74" y="172" width="76" height="12" rx="6" fill="#94A3B8"/>')

    # =========================================================================
    # C. WI-FI & BLUETOOTH (8)
    # =========================================================================
    add("wifi_scanner", "WiFi Scan", "Network", "Discover nearby 2.4 GHz access points",
        "#0284C7", "#1D4ED8",
        '<path d="M56 106 A102 102 0 0 1 200 106" fill="none" stroke="#FFFFFF" stroke-width="16" stroke-linecap="round"/>'
        '<path d="M82 134 A65 65 0 0 1 174 134" fill="none" stroke="#BAE6FD" stroke-width="16" stroke-linecap="round"/>'
        '<circle cx="128" cy="170" r="16" fill="#FFFFFF"/>'
        '<circle cx="178" cy="174" r="22" fill="none" stroke="#38BDF8" stroke-width="10"/>'
        '<path d="M194 190 L208 204" stroke="#38BDF8" stroke-width="12" stroke-linecap="round"/>')

    add("wifi_connected", "WiFi Link", "Network", "Active wireless connection status",
        "#10B981", "#047857",
        '<path d="M54 102 A104 104 0 0 1 202 102" fill="none" stroke="#FFFFFF" stroke-width="16" stroke-linecap="round"/>'
        '<path d="M82 130 A65 65 0 0 1 174 130" fill="none" stroke="#FFFFFF" stroke-width="16" stroke-linecap="round"/>'
        '<circle cx="128" cy="166" r="16" fill="#FFFFFF"/>'
        '<circle cx="178" cy="176" r="26" fill="#064E3B" stroke="#FFFFFF" stroke-width="6"/>'
        '<path d="M166 176 L175 186 L192 167" fill="none" stroke="#34D399" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>')

    add("wifi_ap", "WiFi AP", "Network", "CYBERDECK-CFG setup hotspot",
        "#06B6D4", "#0E7490",
        '<circle cx="128" cy="112" r="20" fill="#FFFFFF"/>'
        '<path d="M128 132 V196 M102 196 H154" fill="none" stroke="#FFFFFF" stroke-width="16" stroke-linecap="round"/>'
        '<path d="M82 76 A64 64 0 0 0 82 148 M174 76 A64 64 0 0 1 174 148" fill="none" stroke="#CFFAFE" stroke-width="14" stroke-linecap="round"/>')

    add("bluetooth", "Bluetooth", "Network", "Bluetooth LE subsystem",
        "#2563EB", "#1E40AF",
        '<path d="M122 52 V204 L172 162 L84 94 M84 162 L172 94 L122 52" fill="none" stroke="#FFFFFF" stroke-width="16" stroke-linecap="round" stroke-linejoin="round"/>')

    add("bluetooth_scanner", "BLE Scan", "Network", "Scan nearby BLE advertisements",
        "#4F46E5", "#312E81",
        '<circle cx="128" cy="128" r="70" fill="none" stroke="#818CF8" stroke-width="10" stroke-dasharray="18 14"/>'
        '<path d="M122 68 V188 L162 154 L92 102 M92 154 L162 102 L122 68" fill="none" stroke="#FFFFFF" stroke-width="13" stroke-linecap="round" stroke-linejoin="round"/>')

    add("network_diagnostics", "Net Diag", "Network", "IP, gateway, DNS and WAN probes",
        "#0EA5E9", "#0369A1",
        '<circle cx="128" cy="76" r="22" fill="#FFFFFF"/>'
        '<circle cx="74" cy="174" r="22" fill="#FFFFFF"/>'
        '<circle cx="182" cy="174" r="22" fill="#38BDF8"/>'
        '<path d="M128 98 V130 H74 V152 M128 130 H182 V152" fill="none" stroke="#BAE6FD" stroke-width="12" stroke-linecap="round" stroke-linejoin="round"/>')

    add("internet_status", "Internet", "Network", "External WAN reachability check",
        "#14B8A6", "#0D9488",
        '<circle cx="128" cy="128" r="66" fill="none" stroke="#FFFFFF" stroke-width="14"/>'
        '<ellipse cx="128" cy="128" rx="30" ry="66" fill="none" stroke="#FFFFFF" stroke-width="11"/>'
        '<path d="M62 128 H194" stroke="#FFFFFF" stroke-width="11"/>'
        '<circle cx="176" cy="176" r="22" fill="#10B981" stroke="#FFFFFF" stroke-width="6"/>')

    add("signal_strength", "Signal", "Network", "Wireless RSSI quality bars",
        "#22C55E", "#16A34A",
        '<rect x="58" y="156" width="24" height="36" rx="8" fill="#FFFFFF"/>'
        '<rect x="96" y="128" width="24" height="64" rx="8" fill="#FFFFFF"/>'
        '<rect x="134" y="96" width="24" height="96" rx="8" fill="#FFFFFF"/>'
        '<rect x="172" y="64" width="24" height="128" rx="8" fill="#BBF7D0"/>')

    # =========================================================================
    # D. AI CODING ASSISTANTS (10 — Original Symbolic Icons, No Brand Logos)
    # =========================================================================
    add("ollama", "Ollama", "AI_Assistants", "Local inference runtime (original symbol)",
        "#18181B", "#3F3F46",
        '<rect x="76" y="88" width="104" height="104" rx="44" fill="#FFFFFF"/>'
        '<rect x="86" y="54" width="24" height="48" rx="12" fill="#FFFFFF"/>'
        '<rect x="146" y="54" width="24" height="48" rx="12" fill="#FFFFFF"/>'
        '<circle cx="106" cy="128" r="10" fill="#18181B"/>'
        '<circle cx="150" cy="128" r="10" fill="#18181B"/>'
        '<path d="M116 154 H140" stroke="#06B6D4" stroke-width="12" stroke-linecap="round"/>')

    add("opencode", "OpenCode", "AI_Assistants", "AI coding CLI agent (original symbol)",
        "#7C3AED", "#4C1D95",
        '<path d="M88 84 L52 128 L88 172" fill="none" stroke="#FFFFFF" stroke-width="16" stroke-linecap="round" stroke-linejoin="round"/>'
        '<path d="M168 84 L204 128 L168 172" fill="none" stroke="#FFFFFF" stroke-width="16" stroke-linecap="round" stroke-linejoin="round"/>'
        '<path d="M128 84 L140 116 L172 128 L140 140 L128 172 L116 140 L84 128 L116 116 Z" fill="#FDE047"/>')

    add("hermes_agent", "Hermes", "AI_Assistants", "Autonomous agent relay (original symbol)",
        "#F59E0B", "#B45309",
        '<path d="M62 124 C92 78 148 72 198 78 C176 108 156 120 124 126 C158 130 176 142 192 162 C142 174 88 164 62 124 Z" fill="#FFFFFF"/>'
        '<circle cx="114" cy="126" r="16" fill="#0F172A"/>'
        '<circle cx="114" cy="126" r="7" fill="#38BDF8"/>')

    add("ai_assistant", "AI Assist", "AI_Assistants", "Conversational AI assistant",
        "#06B6D4", "#3B82F6",
        '<path d="M128 54 L146 106 L198 124 L146 142 L128 194 L110 142 L58 124 L110 106 Z" fill="#FFFFFF"/>'
        '<circle cx="184" cy="74" r="14" fill="#FDE047"/>'
        '<circle cx="74" cy="180" r="10" fill="#A5F3FC"/>')

    add("local_llm", "Local LLM", "AI_Assistants", "On-device neural model engine",
        "#10B981", "#047857",
        '<polygon points="128,54 192,90 192,166 128,202 64,166 64,90" fill="none" stroke="#FFFFFF" stroke-width="14" stroke-linejoin="round"/>'
        '<circle cx="128" cy="128" r="22" fill="#FDE047"/>'
        '<path d="M128 60 V106 M128 150 V196 M68 94 L108 117 M148 139 L188 162 M188 94 L148 117 M108 139 L68 162" stroke="#A7F3D0" stroke-width="9"/>')

    add("code_editor", "Code Edit", "AI_Assistants", "Source editor and syntax workspace",
        "#2563EB", "#1E3A8A",
        '<rect x="48" y="54" width="160" height="148" rx="18" fill="#0F172A" stroke="#FFFFFF" stroke-width="8"/>'
        '<rect x="70" y="84" width="54" height="14" rx="7" fill="#38BDF8"/>'
        '<rect x="92" y="114" width="90" height="14" rx="7" fill="#34D399"/>'
        '<rect x="92" y="144" width="66" height="14" rx="7" fill="#F472B6"/>'
        '<rect x="70" y="172" width="44" height="14" rx="7" fill="#FFFFFF"/>')

    add("python", "Python", "AI_Assistants", "Python scripting environment (original symbol)",
        "#0284C7", "#CA8A04",
        '<path d="M72 114 C72 82 94 64 128 64 C156 64 166 80 166 98 V116 H104 C84 116 72 126 72 142 Z" fill="#FFFFFF"/>'
        '<path d="M184 142 C184 174 162 192 128 192 C100 192 90 176 90 158 V140 H152 C172 140 184 130 184 114 Z" fill="#FDE047"/>'
        '<circle cx="104" cy="88" r="8" fill="#0284C7"/>'
        '<circle cx="152" cy="168" r="8" fill="#B45309"/>')

    add("esp32_dev", "ESP32 Dev", "AI_Assistants", "ESP32-C3 embedded SDK and pins",
        "#DC2626", "#991B1B",
        '<rect x="76" y="76" width="104" height="104" rx="14" fill="#1E293B" stroke="#FFFFFF" stroke-width="8"/>'
        '<path d="M98 112 L128 96 L158 112 L128 128 Z" fill="#00F5FF"/>'
        '<rect x="102" y="138" width="52" height="16" rx="6" fill="#FFFFFF"/>'
        '<path d="M52 100 H76 M52 128 H76 M52 156 H76 M180 100 H204 M180 128 H204 M180 156 H204" stroke="#FCA5A5" stroke-width="11" stroke-linecap="round"/>')

    add("raspberry_pi", "SBC / Pi", "AI_Assistants", "Single-board Linux computer (original symbol)",
        "#E11D48", "#9F1239",
        '<circle cx="128" cy="140" r="46" fill="#FFFFFF"/>'
        '<circle cx="106" cy="134" r="14" fill="#E11D48"/>'
        '<circle cx="150" cy="134" r="14" fill="#E11D48"/>'
        '<circle cx="128" cy="164" r="14" fill="#E11D48"/>'
        '<path d="M128 94 C108 66 82 64 78 82 C98 92 114 94 128 94 Z" fill="#4ADE80"/>'
        '<path d="M128 94 C148 66 174 64 178 82 C158 92 142 94 128 94 Z" fill="#4ADE80"/>')

    add("ai_model_manager", "Model Mgr", "AI_Assistants", "Manage quantized local AI models",
        "#9333EA", "#6B21A8",
        '<polygon points="128,54 192,86 128,118 64,86" fill="#FFFFFF"/>'
        '<path d="M64 128 L128 160 L192 128" fill="none" stroke="#E9D5FF" stroke-width="16" stroke-linecap="round" stroke-linejoin="round"/>'
        '<path d="M64 168 L128 200 L192 168" fill="none" stroke="#C084FC" stroke-width="16" stroke-linecap="round" stroke-linejoin="round"/>')

    # =========================================================================
    # E. GAMES & ENTERTAINMENT (10)
    # =========================================================================
    add("games", "Games", "Entertainment", "Arcade and mini-games hub",
        "#F43F5E", "#BE123C",
        '<path d="M188 128 A64 64 0 1 1 174 84 L128 128 Z" fill="#FDE047"/>'
        '<circle cx="136" cy="92" r="10" fill="#BE123C"/>'
        '<circle cx="192" cy="128" r="12" fill="#FFFFFF"/>')

    add("game_controller", "Gamepad", "Entertainment", "Controller and input hub",
        "#6366F1", "#4338CA",
        '<rect x="46" y="88" width="164" height="80" rx="38" fill="#FFFFFF"/>'
        '<path d="M84 112 V144 M68 128 H100" stroke="#4F46E5" stroke-width="14" stroke-linecap="round"/>'
        '<circle cx="160" cy="116" r="10" fill="#EF4444"/>'
        '<circle cx="182" cy="136" r="10" fill="#10B981"/>')

    add("steam_library", "Game Lib", "Entertainment", "PC game library (original symbol)",
        "#1E293B", "#0F172A",
        '<circle cx="152" cy="98" r="36" fill="none" stroke="#38BDF8" stroke-width="16"/>'
        '<circle cx="152" cy="98" r="14" fill="#FFFFFF"/>'
        '<circle cx="88" cy="164" r="26" fill="none" stroke="#FFFFFF" stroke-width="14"/>'
        '<path d="M108 146 L132 122" stroke="#38BDF8" stroke-width="18" stroke-linecap="round"/>')

    add("music", "Music", "Entertainment", "Audio synthesizer and player",
        "#EC4899", "#DB2777",
        '<path d="M104 168 V74 L180 58 V152" fill="none" stroke="#FFFFFF" stroke-width="16" stroke-linecap="round" stroke-linejoin="round"/>'
        '<circle cx="86" cy="172" r="24" fill="#FFFFFF"/>'
        '<circle cx="162" cy="156" r="24" fill="#FCE7F3"/>')

    add("video", "Video", "Entertainment", "Video playback and streaming",
        "#EF4444", "#B91C1C",
        '<rect x="48" y="68" width="160" height="120" rx="24" fill="#FFFFFF"/>'
        '<polygon points="110,100 162,128 110,156" fill="#EF4444"/>')

    add("media_player", "Media", "Entertainment", "Multimedia transport controls",
        "#8B5CF6", "#7C3AED",
        '<circle cx="128" cy="128" r="68" fill="none" stroke="#FFFFFF" stroke-width="16"/>'
        '<polygon points="110,94 166,128 110,162" fill="#FFFFFF"/>')

    add("photos", "Photos", "Entertainment", "Image viewer and snapshots",
        "#0EA5E9", "#0284C7",
        '<rect x="52" y="60" width="152" height="136" rx="22" fill="#FFFFFF"/>'
        '<circle cx="96" cy="98" r="16" fill="#FBBF24"/>'
        '<polygon points="68,176 114,120 148,154 170,132 188,176" fill="#10B981"/>')

    add("gallery", "Gallery", "Entertainment", "Multi-tile media album",
        "#F97316", "#EA580C",
        '<rect x="56" y="56" width="64" height="64" rx="14" fill="#FFFFFF"/>'
        '<rect x="136" y="56" width="64" height="64" rx="14" fill="#FED7AA"/>'
        '<rect x="56" y="136" width="64" height="64" rx="14" fill="#FED7AA"/>'
        '<rect x="136" y="136" width="64" height="64" rx="14" fill="#FFFFFF"/>')

    add("retro_gaming", "Retro", "Entertainment", "8-bit pixel arcade launcher",
        "#A855F7", "#7E22CE",
        '<rect x="68" y="64" width="120" height="128" rx="18" fill="#FFFFFF"/>'
        '<rect x="86" y="82" width="84" height="58" rx="8" fill="#1E1B4B"/>'
        '<path d="M104 160 V180 M94 170 H114" stroke="#7E22CE" stroke-width="10" stroke-linecap="round"/>'
        '<circle cx="156" cy="166" r="8" fill="#EC4899"/>')

    add("emulator", "Emulator", "Entertainment", "ROM cartridge emulator",
        "#14B8A6", "#0F766E",
        '<path d="M68 56 H166 L188 78 V196 H68 Z" fill="#FFFFFF"/>'
        '<rect x="86" y="82" width="84" height="54" rx="8" fill="#0F766E"/>'
        '<rect x="86" y="156" width="84" height="14" rx="7" fill="#5EEAD4"/>')

    # =========================================================================
    # F. GENERAL APPLICATIONS (10)
    # =========================================================================
    add("browser", "Browser", "General", "Local web portal and HTTP browser",
        "#3B82F6", "#2563EB",
        '<circle cx="128" cy="128" r="66" fill="none" stroke="#FFFFFF" stroke-width="16"/>'
        '<polygon points="128,82 148,128 128,174 108,128" fill="#38BDF8" transform="rotate(35 128 128)"/>')

    add("calculator", "Calc", "General", "Numeric utility calculator",
        "#334155", "#0F172A",
        '<rect x="64" y="48" width="128" height="160" rx="22" fill="#FFFFFF"/>'
        '<rect x="82" y="66" width="92" height="32" rx="8" fill="#0EA5E9"/>'
        '<circle cx="94" cy="126" r="12" fill="#334155"/>'
        '<circle cx="128" cy="126" r="12" fill="#334155"/>'
        '<circle cx="162" cy="126" r="12" fill="#F97316"/>'
        '<circle cx="94" cy="164" r="12" fill="#334155"/>'
        '<circle cx="128" cy="164" r="12" fill="#334155"/>'
        '<rect x="150" y="152" width="24" height="24" rx="8" fill="#F97316"/>')

    add("calendar", "Calendar", "General", "Date and schedule tracker",
        "#EF4444", "#DC2626",
        '<rect x="52" y="60" width="152" height="140" rx="22" fill="#FFFFFF"/>'
        '<rect x="52" y="60" width="152" height="44" rx="18" fill="#991B1B"/>'
        '<rect x="88" y="46" width="16" height="28" rx="8" fill="#FFFFFF"/>'
        '<rect x="152" y="46" width="16" height="28" rx="8" fill="#FFFFFF"/>'
        '<rect x="84" y="126" width="28" height="28" rx="6" fill="#EF4444"/>'
        '<rect x="128" y="126" width="44" height="14" rx="7" fill="#CBD5E1"/>'
        '<rect x="128" y="152" width="44" height="14" rx="7" fill="#CBD5E1"/>')

    add("clock", "Clock", "General", "NTP synchronized wall clock",
        "#0F172A", "#1E293B",
        '<circle cx="128" cy="128" r="68" fill="#FFFFFF"/>'
        '<path d="M128 84 V128 L162 148" fill="none" stroke="#0F172A" stroke-width="15" stroke-linecap="round" stroke-linejoin="round"/>'
        '<circle cx="128" cy="128" r="9" fill="#06B6D4"/>')

    add("notes", "Notes", "General", "Quick scratchpad and reminders",
        "#FBBF24", "#D97706",
        '<rect x="58" y="50" width="140" height="156" rx="20" fill="#FFFFFF"/>'
        '<rect x="58" y="50" width="140" height="34" rx="14" fill="#F59E0B"/>'
        '<rect x="82" y="108" width="92" height="14" rx="7" fill="#78350F"/>'
        '<rect x="82" y="138" width="92" height="14" rx="7" fill="#92400E"/>'
        '<rect x="82" y="168" width="60" height="14" rx="7" fill="#92400E"/>')

    add("weather", "Weather", "General", "Forecast and atmospheric conditions",
        "#0EA5E9", "#2563EB",
        '<circle cx="152" cy="98" r="34" fill="#FDE047"/>'
        '<path d="M74 176 H174 A28 28 0 0 0 176 122 A40 40 0 0 0 98 114 A30 30 0 0 0 74 176 Z" fill="#FFFFFF"/>')

    add("camera", "Camera", "General", "Optical capture and lens",
        "#475569", "#1E293B",
        '<rect x="46" y="76" width="164" height="114" rx="24" fill="#FFFFFF"/>'
        '<rect x="92" y="58" width="72" height="24" rx="10" fill="#E2E8F0"/>'
        '<circle cx="128" cy="133" r="34" fill="#0EA5E9" stroke="#1E293B" stroke-width="10"/>'
        '<circle cx="128" cy="133" r="13" fill="#0F172A"/>')

    add("downloads", "Downloads", "General", "Package and asset transfers",
        "#10B981", "#059669",
        '<path d="M128 60 V148 M94 118 L128 154 L162 118" fill="none" stroke="#FFFFFF" stroke-width="18" stroke-linecap="round" stroke-linejoin="round"/>'
        '<rect x="68" y="174" width="120" height="18" rx="9" fill="#FFFFFF"/>')

    add("applications", "App Grid", "General", "All applications launcher",
        "#06B6D4", "#0284C7",
        '<rect x="60" y="60" width="58" height="58" rx="14" fill="#FFFFFF"/>'
        '<rect x="138" y="60" width="58" height="58" rx="14" fill="#BAE6FD"/>'
        '<rect x="60" y="138" width="58" height="58" rx="14" fill="#BAE6FD"/>'
        '<rect x="138" y="138" width="58" height="58" rx="14" fill="#FFFFFF"/>')

    add("information", "About", "General", "Cyberdeck build and license info",
        "#6366F1", "#4F46E5",
        '<circle cx="128" cy="128" r="66" fill="none" stroke="#FFFFFF" stroke-width="15"/>'
        '<circle cx="128" cy="92" r="12" fill="#FFFFFF"/>'
        '<rect x="117" y="116" width="22" height="54" rx="11" fill="#FFFFFF"/>')

    return items


def rgb888_to_rgb565(r: int, g: int, b: int) -> int:
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def main():
    items = icon_defs()

    # Ensure folder structure
    for folder in ["SVG", "PNG_256", "PNG_128"] + [c[0] for c in CATEGORIES]:
        (ROOT / folder).mkdir(parents=True, exist_ok=True)

    manifest = []
    header_arrays = []
    icon_table_rows = []

    THUMB_SIZE = 48  # 48x48 RGB565 = 4,608 bytes/icon -> ~261 KB total in Flash

    for idx, (icon_id, name, cat, desc, svg_str) in enumerate(items):
        # 1. Write SVG master to Category/ and SVG/
        cat_svg = ROOT / cat / f"{icon_id}.svg"
        flat_svg = ROOT / "SVG" / f"{icon_id}.svg"
        cat_svg.write_text(svg_str, encoding="utf-8")
        flat_svg.write_text(svg_str, encoding="utf-8")

        # 2. Render transparent PNGs (256x256 and 128x128) via resvg_py
        png256_bytes = resvg_py.svg_to_bytes(svg_string=svg_str, width=256, height=256)
        png128_bytes = resvg_py.svg_to_bytes(svg_string=svg_str, width=128, height=128)

        (ROOT / cat / f"{icon_id}_256.png").write_bytes(png256_bytes)
        (ROOT / "PNG_256" / f"{icon_id}.png").write_bytes(png256_bytes)

        (ROOT / cat / f"{icon_id}_128.png").write_bytes(png128_bytes)
        (ROOT / "PNG_128" / f"{icon_id}.png").write_bytes(png128_bytes)

        # 3. Convert 128x128 RGBA PNG -> 48x48 RGB565 C PROGMEM array (composited on #000000)
        img = Image.open(io.BytesIO(png128_bytes)).convert("RGBA")
        bg = Image.new("RGBA", img.size, (0, 0, 0, 255))
        comp = Image.alpha_composite(bg, img).convert("RGB")
        thumb = comp.resize((THUMB_SIZE, THUMB_SIZE), Image.Resampling.LANCZOS)

        pixels = list(thumb.getdata())
        words = [f"0x{rgb888_to_rgb565(r, g, b):04X}" for (r, g, b) in pixels]
        lines = []
        for i in range(0, len(words), 16):
            lines.append("  " + ", ".join(words[i:i + 16]))
        arr_body = ",\n".join(lines)
        header_arrays.append(
            f"const uint16_t icon_{icon_id}[{THUMB_SIZE * THUMB_SIZE}] PROGMEM = {{\n{arr_body}\n}};"
        )

        cat_idx = [c[0] for c in CATEGORIES].index(cat)
        icon_table_rows.append(
            f'  {{ "{icon_id}", "{name}", {cat_idx}, icon_{icon_id} }}'
        )

        manifest.append({
            "index": idx,
            "id": icon_id,
            "name": name,
            "category": cat,
            "description": desc,
            "svg": f"{cat}/{icon_id}.svg",
            "png_256": f"PNG_256/{icon_id}.png",
            "png_128": f"PNG_128/{icon_id}.png",
        })

    # Write manifest.json
    (ROOT / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")

    # Write README.md with full manifest table
    readme_lines = [
        "# Cyberdeck Icon System V1.0",
        "",
        f"Complete flat colorful rounded-square icon library (**{len(manifest)} original vector icons** across **6 categories**).",
        "",
        "## Folder Layout",
        "- `System/`, `PC_Monitor/`, `Network/`, `AI_Assistants/`, `Entertainment/`, `General/` — Per-category SVG + 256×256 & 128×128 PNGs",
        "- `SVG/` — All 58 SVG masters (`viewBox=\"0 0 256 256\"`)",
        "- `PNG_256/` — Transparent 256×256 PNGs",
        "- `PNG_128/` — Transparent 128×128 PNGs",
        "- `manifest.json` — Machine-readable icon manifest",
        "",
        "## Icon Manifest",
        "",
        "| # | Icon Name | Category | File Path (SVG / PNG 128) | Description |",
        "| --- | --- | --- | --- | --- |",
    ]
    for m in manifest:
        readme_lines.append(
            f"| {m['index'] + 1} | {m['name']} (`{m['id']}`) | {m['category']} | `{m['svg']}` / `{m['png_128']}` | {m['description']} |"
        )
    (ROOT / "README.md").write_text("\n".join(readme_lines) + "\n", encoding="utf-8")

    # Write ESP32-C3 PROGMEM RGB565 header
    ESP_INCLUDE.mkdir(parents=True, exist_ok=True)
    header_path = ESP_INCLUDE / "cyberdeck_icons.h"
    cat_names_c = ", ".join(f'"{c[1]}"' for c in CATEGORIES)
    cat_short_c = ", ".join(f'"{s}"' for s in ["SYS", "PC", "NET", "AI", "FUN", "APP"])

    header_content = (
        "#pragma once\n"
        "#include <Arduino.h>\n\n"
        f"constexpr uint8_t ICON_THUMB_W = {THUMB_SIZE};\n"
        f"constexpr uint8_t ICON_THUMB_H = {THUMB_SIZE};\n"
        f"constexpr uint8_t ICON_CAT_COUNT = {len(CATEGORIES)};\n"
        f"constexpr uint8_t ICON_TOTAL_COUNT = {len(manifest)};\n\n"
        f"static const char* const ICON_CAT_NAMES[ICON_CAT_COUNT] = {{ {cat_names_c} }};\n"
        f"static const char* const ICON_CAT_SHORT[ICON_CAT_COUNT] = {{ {cat_short_c} }};\n\n"
        "struct CyberIconMeta {\n"
        "  const char* id;\n"
        "  const char* label;\n"
        "  uint8_t category;\n"
        "  const uint16_t* bitmap; // 48x48 RGB565 in PROGMEM (Flash)\n"
        "};\n\n"
        + "\n\n".join(header_arrays)
        + "\n\nstatic const CyberIconMeta CYBER_ICONS[ICON_TOTAL_COUNT] = {\n"
        + ",\n".join(icon_table_rows)
        + "\n};\n"
    )
    header_path.write_text(header_content, encoding="utf-8")
    print(f"Generated {len(manifest)} icons -> SVG, PNG_256, PNG_128, manifest.json, README.md, and {header_path}")


if __name__ == "__main__":
    main()
