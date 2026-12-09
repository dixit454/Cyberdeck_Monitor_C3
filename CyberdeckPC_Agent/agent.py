"""
CyberdeckPC_Agent — Local LAN Windows Telemetry Service (Port 8765)

Read-only system telemetry server for ESP32-C3 Cyberdeck Monitor V1.2.
- Collects CPU, RAM, Disk, Uptime, Local IP via psutil
- Collects NVIDIA GPU utilization, VRAM, and temperature via nvidia-smi
- Restricts access strictly to private LAN / loopback IP addresses
- Requires configurable auth token (X-Cyberdeck-Token or Bearer)
- Never exposes any remote command execution endpoints
"""

import csv
import hmac
import io
import ipaddress
import json
import os
import platform
import socket
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

import psutil

BASE_DIR = Path(__file__).resolve().parent
CONFIG_PATH = BASE_DIR / "config.json"


def load_config() -> dict:
    defaults = {
        "host": "0.0.0.0",
        "port": 8765,
        "auth_token": "cyberdeck-pc-v1",
        "disk_drive": "C:\\",
        "poll_interval_sec": 1.5,
        "nvidia_smi_path": "nvidia-smi",
    }
    if CONFIG_PATH.exists():
        with CONFIG_PATH.open("r", encoding="utf-8") as f:
            user_cfg = json.load(f)
        defaults.update(user_cfg)

    env_token = os.environ.get("CYBERDECK_PC_TOKEN")
    if env_token:
        defaults["auth_token"] = env_token
    return defaults


def get_local_lan_ip() -> str:
    """Discover the primary local LAN IPv4 address without sending traffic."""
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            s.connect(("192.168.1.1", 80))
            return s.getsockname()[0]
    except OSError:
        try:
            return socket.gethostbyname(socket.gethostname())
        except OSError:
            return "127.0.0.1"


def is_private_lan_ip(ip_str: str) -> bool:
    """Allow only loopback or RFC1918/RFC4193 private LAN addresses."""
    try:
        ip_obj = ipaddress.ip_address(ip_str)
        if isinstance(ip_obj, ipaddress.IPv6Address) and ip_obj.ipv4_mapped:
            ip_obj = ip_obj.ipv4_mapped
        return ip_obj.is_private or ip_obj.is_loopback
    except ValueError:
        return False


def format_uptime(seconds: int) -> str:
    days, rem = divmod(max(0, int(seconds)), 86400)
    hours, rem = divmod(rem, 3600)
    mins, secs = divmod(rem, 60)
    if days > 0:
        return f"{days}d {hours:02d}:{mins:02d}:{secs:02d}"
    return f"{hours:02d}:{mins:02d}:{secs:02d}"


def query_nvidia_gpu(smi_path: str) -> dict:
    """Query NVIDIA GPU stats via fixed-argument nvidia-smi CSV output (no shell)."""
    fallback = {
        "available": False,
        "name": "N/A",
        "util_pct": 0.0,
        "vram_used_mb": 0,
        "vram_total_mb": 0,
        "vram_pct": 0.0,
        "temp_c": None,
        "power_w": None,
        "fan_pct": None,
    }
    try:
        proc = subprocess.run(
            [
                smi_path,
                "--query-gpu=name,utilization.gpu,memory.used,memory.total,temperature.gpu,power.draw,fan.speed",
                "--format=csv,noheader,nounits",
            ],
            capture_output=True,
            text=True,
            timeout=2.5,
            check=False,
        )
        if proc.returncode != 0 or not proc.stdout.strip():
            return fallback

        row = next(csv.reader(io.StringIO(proc.stdout.strip().splitlines()[0])))
        if len(row) < 7:
            return fallback

        def parse_opt_num(val: str):
            val = val.strip()
            if not val or val.lower() in ("[not supported]", "not supported", "n/a", "[n/a]"):
                return None
            try:
                return float(val)
            except ValueError:
                return None

        name = row[0].strip() or "NVIDIA GPU"
        util_val = parse_opt_num(row[1])
        vram_used_val = parse_opt_num(row[2])
        vram_total_val = parse_opt_num(row[3])
        temp_val = parse_opt_num(row[4])
        power_val = parse_opt_num(row[5])
        fan_val = parse_opt_num(row[6])

        util = round(util_val, 1) if util_val is not None else 0.0
        vram_used = int(round(vram_used_val)) if vram_used_val is not None else 0
        vram_total = int(round(vram_total_val)) if vram_total_val is not None else 0
        vram_pct = round((vram_used * 100.0) / vram_total, 1) if vram_total > 0 else 0.0

        return {
            "available": True,
            "name": name,
            "util_pct": util,
            "vram_used_mb": vram_used,
            "vram_total_mb": vram_total,
            "vram_pct": vram_pct,
            "temp_c": int(round(temp_val)) if temp_val is not None else None,
            "power_w": round(power_val, 2) if power_val is not None else None,
            "fan_pct": int(round(fan_val)) if fan_val is not None else None,
        }
    except (OSError, subprocess.SubprocessError, ValueError):
        return fallback


class TelemetryStore:
    def __init__(self, cfg: dict):
        self.cfg = cfg
        self._lock = threading.Lock()
        self._stop = threading.Event()
        self._data = {}
        # Prime psutil CPU percent baseline
        psutil.cpu_percent(interval=None)
        psutil.cpu_percent(interval=None, percpu=True)
        time.sleep(0.2)
        self.collect_once()

    def collect_once(self) -> None:
        now = time.time()
        cpu_total = round(psutil.cpu_percent(interval=None), 1)
        cpu_cores = [round(c, 1) for c in psutil.cpu_percent(interval=None, percpu=True)]
        freq = psutil.cpu_freq()
        freq_mhz = int(round(freq.current)) if freq else 0

        vm = psutil.virtual_memory()
        sw = psutil.swap_memory()
        ram_used_mb = int(vm.used // (1024 * 1024))
        ram_total_mb = int(vm.total // (1024 * 1024))
        ram_avail_mb = int(vm.available // (1024 * 1024))

        drive = self.cfg.get("disk_drive", "C:\\")
        try:
            du = psutil.disk_usage(drive)
        except OSError:
            drive = "C:\\"
            du = psutil.disk_usage(drive)

        partitions = []
        for part in psutil.disk_partitions(all=False):
            try:
                u = psutil.disk_usage(part.mountpoint)
                partitions.append({
                    "mount": part.mountpoint,
                    "fstype": part.fstype,
                    "pct": round(u.percent, 1),
                    "used_gb": round(u.used / (1024 ** 3), 1),
                    "free_gb": round(u.free / (1024 ** 3), 1),
                    "total_gb": round(u.total / (1024 ** 3), 1),
                })
            except OSError:
                continue

        uptime_s = max(0, int(now - psutil.boot_time()))
        gpu = query_nvidia_gpu(self.cfg.get("nvidia_smi_path", "nvidia-smi"))
        local_ip = get_local_lan_ip()

        snapshot = {
            "status": {
                "online": True,
                "hostname": socket.gethostname(),
                "os": f"{platform.system()} {platform.release()}",
                "ip": local_ip,
                "uptime_s": uptime_s,
                "uptime_str": format_uptime(uptime_s),
                "cpu_pct": cpu_total,
                "cpu_cores": psutil.cpu_count(logical=True) or len(cpu_cores),
                "cpu_freq_mhz": freq_mhz,
                "ram_pct": round(vm.percent, 1),
                "ram_used_gb": round(vm.used / (1024 ** 3), 2),
                "ram_total_gb": round(vm.total / (1024 ** 3), 2),
                "gpu_ok": gpu["available"],
                "gpu_name": gpu["name"],
                "gpu_pct": gpu["util_pct"],
                "vram_used_mb": gpu["vram_used_mb"],
                "vram_total_mb": gpu["vram_total_mb"],
                "vram_pct": gpu["vram_pct"],
                "gpu_temp_c": gpu["temp_c"],
                "gpu_power_w": gpu["power_w"],
                "gpu_fan_pct": gpu["fan_pct"],
                "disk_drive": drive,
                "disk_pct": round(du.percent, 1),
                "disk_used_gb": round(du.used / (1024 ** 3), 1),
                "disk_free_gb": round(du.free / (1024 ** 3), 1),
                "disk_total_gb": round(du.total / (1024 ** 3), 1),
                "ts": int(now),
            },
            "cpu": {
                "cpu_pct": cpu_total,
                "per_core_pct": cpu_cores,
                "cores_physical": psutil.cpu_count(logical=False) or 0,
                "cores_logical": psutil.cpu_count(logical=True) or len(cpu_cores),
                "freq_mhz": freq_mhz,
            },
            "memory": {
                "ram_pct": round(vm.percent, 1),
                "used_mb": ram_used_mb,
                "total_mb": ram_total_mb,
                "available_mb": ram_avail_mb,
                "used_gb": round(vm.used / (1024 ** 3), 2),
                "total_gb": round(vm.total / (1024 ** 3), 2),
                "swap_pct": round(sw.percent, 1),
            },
            "gpu": gpu,
            "storage": {
                "drive": drive,
                "pct": round(du.percent, 1),
                "used_gb": round(du.used / (1024 ** 3), 1),
                "free_gb": round(du.free / (1024 ** 3), 1),
                "total_gb": round(du.total / (1024 ** 3), 1),
                "partitions": partitions,
            },
        }

        with self._lock:
            self._data = snapshot

    def get_section(self, key: str) -> dict:
        with self._lock:
            return dict(self._data.get(key, {}))

    def start_background_loop(self) -> threading.Thread:
        interval = max(0.5, float(self.cfg.get("poll_interval_sec", 1.5)))

        def _worker() -> None:
            while not self._stop.wait(interval):
                self.collect_once()

        t = threading.Thread(target=_worker, name="TelemetryPoller", daemon=True)
        t.start()
        return t

    def stop(self) -> None:
        self._stop.set()


def make_handler(store: TelemetryStore, auth_token: str):
    class TelemetryHandler(BaseHTTPRequestHandler):
        server_version = "CyberdeckPCAgent/1.2"

        def log_message(self, format: str, *args) -> None:
            # Keep console clean; only errors/startup need noise
            return

        def _send_json(self, code: int, payload: dict) -> None:
            body = json.dumps(payload, separators=(",", ":")).encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def _check_access(self) -> bool:
            client_ip = self.client_address[0]
            if not is_private_lan_ip(client_ip):
                self._send_json(403, {"error": "forbidden_non_lan"})
                return False

            if auth_token:
                hdr_tok = self.headers.get("X-Cyberdeck-Token", "")
                if not hdr_tok:
                    auth_hdr = self.headers.get("Authorization", "")
                    if auth_hdr.startswith("Bearer "):
                        hdr_tok = auth_hdr[7:].strip()
                if not hdr_tok or not hmac.compare_digest(hdr_tok, auth_token):
                    self._send_json(401, {"error": "unauthorized"})
                    return False
            return True

        def do_GET(self) -> None:
            if not self._check_access():
                return

            path = self.path.split("?", 1)[0].rstrip("/") or "/"
            routes = {
                "/api/status": "status",
                "/api/cpu": "cpu",
                "/api/memory": "memory",
                "/api/gpu": "gpu",
                "/api/storage": "storage",
            }
            section = routes.get(path)
            if not section:
                self._send_json(404, {"error": "not_found"})
                return
            self._send_json(200, store.get_section(section))

        def do_POST(self) -> None:
            self._send_json(405, {"error": "method_not_allowed"})

        def do_PUT(self) -> None:
            self._send_json(405, {"error": "method_not_allowed"})

        def do_DELETE(self) -> None:
            self._send_json(405, {"error": "method_not_allowed"})

    return TelemetryHandler


def main() -> None:
    cfg = load_config()
    host = cfg.get("host", "0.0.0.0")
    port = int(cfg.get("port", 8765))
    token = str(cfg.get("auth_token", ""))

    store = TelemetryStore(cfg)
    store.start_background_loop()

    server = ThreadingHTTPServer((host, port), make_handler(store, token))
    lan_ip = get_local_lan_ip()
    print(f"[CyberdeckPC_Agent] Listening on http://{lan_ip}:{port} (LAN-only, auth={'ON' if token else 'OFF'})")
    print("[CyberdeckPC_Agent] Endpoints: /api/status, /api/cpu, /api/memory, /api/gpu, /api/storage")
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\n[CyberdeckPC_Agent] Shutting down...")
    finally:
        store.stop()
        server.server_close()


if __name__ == "__main__":
    main()
