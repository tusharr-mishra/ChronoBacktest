"""Reproducible benchmark comparing pure-Python baseline vs C++20 single/multi-threaded."""

from __future__ import annotations

import argparse
import json
import os
import platform
import time
from pathlib import Path

import numpy as np
import psutil
from chrono_backtest import (
    BacktestConfig,
    StrategyParams,
    WalkForwardConfig,
    engine_info,
    run_backtest_arrays,
    run_walk_forward_arrays,
)
from chrono_backtest.baseline_python_engine import run_python_baseline_dual_ema

REPO_ROOT = Path(__file__).resolve().parents[1]
OUT_PATH = REPO_ROOT / "docs" / "benchmark_results.json"


def generate_bars(n_bars: int, seed: int = 1337) -> tuple[
    np.ndarray,
    np.ndarray,
    np.ndarray,
    np.ndarray,
    np.ndarray,
    np.ndarray,
]:
    rng = np.random.default_rng(seed)
    rets = rng.normal(0.0001, 0.01, size=n_bars)
    ts = np.arange(1, n_bars + 1, dtype=np.int64) * 60_000_000_000
    opens = np.empty(n_bars, dtype=np.float64)
    highs = np.empty(n_bars, dtype=np.float64)
    lows = np.empty(n_bars, dtype=np.float64)
    closes = np.empty(n_bars, dtype=np.float64)
    volumes = np.full(n_bars, 50_000.0, dtype=np.float64)

    price = 100.0
    for i in range(n_bars):
        op = price
        cl = max(5.0, op * (1.0 + rets[i]))
        opens[i] = op
        closes[i] = cl
        highs[i] = max(op, cl) * 1.003
        lows[i] = min(op, cl) * 0.997
        price = cl
    return ts, opens, highs, lows, closes, volumes


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--bars", type=int, default=250_000)
    args = parser.parse_args()

    n_bars = args.bars
    ts, opens, highs, lows, closes, volumes = generate_bars(n_bars)
    proc = psutil.Process(os.getpid())

    cfg = BacktestConfig()
    cfg.lookback_capacity = 64
    params = StrategyParams()
    params.fast_period = 10
    params.slow_period = 30
    params.atr_period = 14

    # 1) Pure-Python baseline (single run)
    t0 = time.perf_counter()
    py_res = run_python_baseline_dual_ema(
        ts.tolist(),
        opens.tolist(),
        highs.tolist(),
        lows.tolist(),
        closes.tolist(),
        volumes.tolist(),
        fast_period=10,
        slow_period=30,
        atr_period=14,
    )
    py_sec = time.perf_counter() - t0
    py_bars_per_sec = n_bars / py_sec
    py_events_per_sec = (n_bars + len(py_res.fills)) / py_sec

    # 2) C++20 single-threaded (best of 3)
    cpp_times: list[float] = []
    cpp_fills = 0
    for _ in range(3):
        t0 = time.perf_counter()
        cpp_res = run_backtest_arrays(
            ts, opens, highs, lows, closes, volumes, cfg, "dual_ema_atr", params, 0
        )
        cpp_times.append(time.perf_counter() - t0)
        cpp_fills = len(cpp_res.fills)
    cpp_sec = min(cpp_times)
    cpp_bars_per_sec = n_bars / cpp_sec
    cpp_events_per_sec = (n_bars + cpp_fills) / cpp_sec

    # 3) C++20 multi-threaded Walk-Forward sweep (48 combos x 6 folds = 288 IS backtests)
    grid: list[StrategyParams] = []
    for fast in (5, 8, 10, 12, 15, 20):
        for slow in (25, 30, 40, 50, 60, 75, 90, 120):
            p = StrategyParams()
            p.fast_period = fast
            p.slow_period = slow
            p.atr_period = 14
            grid.append(p)

    wf_is = max(10_000, n_bars // 2)
    wf_oos = max(2_000, (n_bars - wf_is) // 6)
    wf_cfg = WalkForwardConfig()
    wf_cfg.is_bars = wf_is
    wf_cfg.oos_bars = wf_oos
    wf_cfg.step_bars = wf_oos
    wf_cfg.num_threads = 0
    wf_cfg.backtest_config = cfg

    t0 = time.perf_counter()
    wf_res = run_walk_forward_arrays(
        ts, opens, highs, lows, closes, volumes, wf_cfg, "dual_ema_atr", grid, 0
    )
    wf_sec = time.perf_counter() - t0
    wf_total_bars = len(wf_res.folds) * len(grid) * wf_is
    wf_bars_per_sec = wf_total_bars / wf_sec if wf_sec > 0 else 0.0

    rss_mb = proc.memory_info().rss / (1024 * 1024)
    info = engine_info()

    report = {
        "system": {
            "platform": platform.platform(),
            "processor": platform.processor(),
            "python_version": platform.python_version(),
            "cpu_threads": info["hardware_threads"],
            "compiler": info["compiler"],
            "cpp_standard": info["cpp_standard"],
            "compiler_flags": "Release NOMINSIZE (/O2) C++20",
        },
        "bars": n_bars,
        "python_baseline": {
            "wall_time_s": round(py_sec, 6),
            "bars_per_sec": round(py_bars_per_sec, 2),
            "events_per_sec": round(py_events_per_sec, 2),
            "fills": len(py_res.fills),
        },
        "cpp_single_thread": {
            "wall_time_s": round(cpp_sec, 6),
            "bars_per_sec": round(cpp_bars_per_sec, 2),
            "events_per_sec": round(cpp_events_per_sec, 2),
            "ns_per_bar": round((cpp_sec * 1e9) / n_bars, 2),
            "fills": cpp_fills,
            "speedup_vs_python": round(py_sec / cpp_sec, 2),
        },
        "cpp_walk_forward_parallel": {
            "folds": len(wf_res.folds),
            "grid_size": len(grid),
            "total_is_backtests": len(wf_res.folds) * len(grid),
            "total_is_bars_processed": wf_total_bars,
            "wall_time_s": round(wf_sec, 6),
            "bars_per_sec": round(wf_bars_per_sec, 2),
        },
        "peak_rss_mb": round(rss_mb, 2),
    }

    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    OUT_PATH.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
