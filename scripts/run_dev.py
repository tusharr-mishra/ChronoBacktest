"""Zero-Docker cross-platform dev launcher for ChronoBacktest (FastAPI + Vite)."""

from __future__ import annotations

import shutil
import subprocess
import sys
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
FRONTEND_DIR = REPO_ROOT / "frontend"


def _npm_executable() -> str:
    npm = shutil.which("npm.cmd") if sys.platform == "win32" else shutil.which("npm")
    if npm is None:
        npm = shutil.which("npm")
    if npm is None:
        raise FileNotFoundError("npm not found on PATH. Install Node.js 20+ to run the workbench.")
    return npm


def main() -> None:
    npm_exe = _npm_executable()
    api_cmd = [
        sys.executable,
        "-m",
        "uvicorn",
        "chrono_backtest.api.main:app",
        "--host",
        "127.0.0.1",
        "--port",
        "8000",
        "--reload",
    ]
    ui_cmd = [npm_exe, "run", "dev"]

    print("Starting ChronoBacktest...")
    print("  API Backend : http://127.0.0.1:8000  (docs: http://127.0.0.1:8000/docs)")
    print("  Web UI      : http://localhost:5173")
    print("Press Ctrl+C to stop both services.\n")

    api_proc = subprocess.Popen(api_cmd, cwd=REPO_ROOT)
    ui_proc = subprocess.Popen(ui_cmd, cwd=FRONTEND_DIR)

    try:
        while True:
            time.sleep(0.5)
            if api_proc.poll() is not None or ui_proc.poll() is not None:
                break
    except KeyboardInterrupt:
        print("\nShutting down ChronoBacktest...")
    finally:
        for proc in (ui_proc, api_proc):
            if proc.poll() is None:
                proc.terminate()
        for proc in (ui_proc, api_proc):
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()


if __name__ == "__main__":
    main()
