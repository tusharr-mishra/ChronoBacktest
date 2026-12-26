"""Equivalence tests verifying C++20 nanobind core matches pure-Python baseline."""

from __future__ import annotations

import math

import numpy as np
from chrono_backtest import (
    BacktestConfig,
    StrategyParams,
    run_backtest,
    run_backtest_arrays,
    run_pairs_backtest,
)
from chrono_backtest._chrono_core import make_bars_from_arrays
from chrono_backtest.baseline_python_engine import run_python_baseline_dual_ema
from chrono_backtest.data_loader import SAMPLES_DIR, load_ohlcv_csv


def _synthetic_ohlcv(n: int = 400, seed: int = 123) -> tuple[
    np.ndarray,
    np.ndarray,
    np.ndarray,
    np.ndarray,
    np.ndarray,
    np.ndarray,
]:
    rng = np.random.default_rng(seed)
    rets = rng.normal(0.0004, 0.015, size=n)
    ts = np.arange(1, n + 1, dtype=np.int64) * 86_400_000_000_000
    opens = np.empty(n, dtype=np.float64)
    highs = np.empty(n, dtype=np.float64)
    lows = np.empty(n, dtype=np.float64)
    closes = np.empty(n, dtype=np.float64)
    volumes = rng.uniform(10_000.0, 100_000.0, size=n).astype(np.float64)

    price = 100.0
    for i in range(n):
        op = price
        cl = max(5.0, op * (1.0 + rets[i]))
        opens[i] = op
        closes[i] = cl
        highs[i] = max(op, cl) * 1.005
        lows[i] = min(op, cl) * 0.995
        price = cl
    return ts, opens, highs, lows, closes, volumes


def test_cpp_matches_python_baseline_within_1e8() -> None:
    ts, opens, highs, lows, closes, volumes = _synthetic_ohlcv(500, seed=2026)

    cfg = BacktestConfig()
    cfg.initial_cash = 100_000.0
    cfg.slippage_bps = 1.5
    cfg.impact_eta = 0.12
    cfg.participation_rate = 0.10
    cfg.fee_bps = 2.0
    cfg.min_fee = 0.5
    cfg.max_leverage = 2.0
    cfg.max_drawdown_limit = 0.50
    cfg.risk_per_trade = 0.01
    cfg.allow_shorting = True

    params = StrategyParams()
    params.fast_period = 8
    params.slow_period = 24
    params.atr_period = 14
    params.atr_multiplier = 2.0
    params.risk_per_trade = 0.01

    cpp_res = run_backtest_arrays(
        ts, opens, highs, lows, closes, volumes, cfg, "dual_ema_atr", params, 0
    )
    py_res = run_python_baseline_dual_ema(
        ts.tolist(),
        opens.tolist(),
        highs.tolist(),
        lows.tolist(),
        closes.tolist(),
        volumes.tolist(),
        initial_cash=cfg.initial_cash,
        slippage_bps=cfg.slippage_bps,
        impact_eta=cfg.impact_eta,
        participation_rate=cfg.participation_rate,
        fee_bps=cfg.fee_bps,
        min_fee=cfg.min_fee,
        max_leverage=cfg.max_leverage,
        max_drawdown_limit=cfg.max_drawdown_limit,
        risk_per_trade=cfg.risk_per_trade,
        allow_shorting=cfg.allow_shorting,
        fast_period=params.fast_period,
        slow_period=params.slow_period,
        atr_period=params.atr_period,
        atr_multiplier=params.atr_multiplier,
    )

    assert len(cpp_res.fills) == len(py_res.fills)
    assert len(cpp_res.fills) > 0
    for cf, pf in zip(cpp_res.fills, py_res.fills, strict=True):
        assert cf.timestamp == pf.timestamp
        assert math.isclose(cf.quantity, pf.quantity, rel_tol=1e-8, abs_tol=1e-8)
        assert math.isclose(cf.price, pf.price, rel_tol=1e-8, abs_tol=1e-8)
        assert math.isclose(cf.fee, pf.fee, rel_tol=1e-8, abs_tol=1e-8)

    assert len(cpp_res.equity_curve) == len(py_res.equity_curve)
    for ce, pe in zip(cpp_res.equity_curve, py_res.equity_curve, strict=True):
        assert ce.timestamp == pe.timestamp
        assert math.isclose(ce.equity, pe.equity, rel_tol=1e-8, abs_tol=1e-6)
        assert math.isclose(ce.cash, pe.cash, rel_tol=1e-8, abs_tol=1e-6)

    assert math.isclose(cpp_res.metrics.final_equity, py_res.final_equity, rel_tol=1e-8)
    assert math.isclose(cpp_res.metrics.total_return, py_res.total_return, rel_tol=1e-8)


def test_list_bars_matches_array_entrypoint() -> None:
    arrays = load_ohlcv_csv(SAMPLES_DIR / "SPY_1d.csv")
    bars = make_bars_from_arrays(
        arrays.timestamps,
        arrays.open,
        arrays.high,
        arrays.low,
        arrays.close,
        arrays.volume,
        0,
    )
    cfg = BacktestConfig()
    params = StrategyParams()
    r1 = run_backtest(bars, cfg, "bollinger_zscore", params)
    r2 = run_backtest_arrays(
        arrays.timestamps,
        arrays.open,
        arrays.high,
        arrays.low,
        arrays.close,
        arrays.volume,
        cfg,
        "bollinger_zscore",
        params,
        0,
    )
    assert math.isclose(r1.metrics.final_equity, r2.metrics.final_equity, rel_tol=1e-12)
    assert len(r1.fills) == len(r2.fills)


def test_pairs_backtest_runs_on_sample_data() -> None:
    a = load_ohlcv_csv(SAMPLES_DIR / "SPY_1d.csv")
    b = load_ohlcv_csv(SAMPLES_DIR / "QQQ_1d.csv")
    bars_a = make_bars_from_arrays(a.timestamps, a.open, a.high, a.low, a.close, a.volume, 0)
    bars_b = make_bars_from_arrays(b.timestamps, b.open, b.high, b.low, b.close, b.volume, 1)
    cfg = BacktestConfig()
    params = StrategyParams()
    params.window = 20
    params.entry_z = 1.5
    params.symbol_a = 0
    params.symbol_b = 1
    res = run_pairs_backtest(bars_a, bars_b, cfg, params)
    assert len(res.equity_curve) == len(bars_a) + len(bars_b)
    assert math.isfinite(res.metrics.final_equity)
