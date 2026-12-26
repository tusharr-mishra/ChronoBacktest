"""Engine equivalence, walk-forward determinism, and quantitative stats tests.

Consolidates C++20/Python parity checks, multi-threaded walk-forward isolation,
Deflated Sharpe Ratio analytical checks, Monte Carlo bootstrap, and LTTB tests.
"""

from __future__ import annotations

import math

import numpy as np
from chrono_backtest import (
    BacktestConfig,
    StrategyParams,
    WalkForwardConfig,
    run_backtest,
    run_backtest_arrays,
    run_pairs_backtest,
    run_walk_forward_arrays,
)
from chrono_backtest._chrono_core import make_bars_from_arrays
from chrono_backtest.baseline_python_engine import run_python_baseline_dual_ema
from chrono_backtest.data_loader import SAMPLES_DIR, load_ohlcv_csv
from chrono_backtest.stats import (
    compute_deflated_sharpe_ratio,
    lttb_downsample_indices,
    run_monte_carlo_bootstrap,
)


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


def test_walk_forward_no_overlap_and_multithreaded_determinism() -> None:
    arrays = load_ohlcv_csv(SAMPLES_DIR / "SPY_1d.csv")
    grid: list[StrategyParams] = []
    for fast in (5, 10, 15):
        for slow in (25, 40, 60):
            p = StrategyParams()
            p.fast_period = fast
            p.slow_period = slow
            p.atr_period = 14
            grid.append(p)

    cfg1 = WalkForwardConfig()
    cfg1.is_bars = 250
    cfg1.oos_bars = 100
    cfg1.step_bars = 100
    cfg1.num_threads = 1

    cfg4 = WalkForwardConfig()
    cfg4.is_bars = 250
    cfg4.oos_bars = 100
    cfg4.step_bars = 100
    cfg4.num_threads = 4

    r1 = run_walk_forward_arrays(
        arrays.timestamps,
        arrays.open,
        arrays.high,
        arrays.low,
        arrays.close,
        arrays.volume,
        cfg1,
        "dual_ema_atr",
        grid,
        0,
    )
    r4 = run_walk_forward_arrays(
        arrays.timestamps,
        arrays.open,
        arrays.high,
        arrays.low,
        arrays.close,
        arrays.volume,
        cfg4,
        "dual_ema_atr",
        grid,
        0,
    )

    assert len(r1.folds) >= 5
    assert len(r1.folds) == len(r4.folds)
    for idx, (f1, f4) in enumerate(zip(r1.folds, r4.folds, strict=True)):
        assert f1.is_end == f1.oos_start
        assert f1.is_start < f1.is_end < f1.oos_end
        if idx > 0:
            assert r1.folds[idx - 1].oos_end <= f1.oos_start
        assert f1.best_params.fast_period == f4.best_params.fast_period
        assert f1.best_params.slow_period == f4.best_params.slow_period
        assert math.isclose(f1.oos_metrics.final_equity, f4.oos_metrics.final_equity, rel_tol=1e-9)

    assert math.isclose(r1.walk_forward_efficiency, r4.walk_forward_efficiency, rel_tol=1e-12)
    assert math.isclose(r1.mean_sharpe_decay, r4.mean_sharpe_decay, rel_tol=1e-12)


def test_dsr_decreases_as_trial_count_increases() -> None:
    rng = np.random.default_rng(7)
    rets = rng.normal(0.001, 0.01, size=500)
    d_low_m = compute_deflated_sharpe_ratio(rets, num_trials=2, trial_sr_variance=0.01)
    d_high_m = compute_deflated_sharpe_ratio(rets, num_trials=200, trial_sr_variance=0.01)
    assert d_high_m.expected_max_sr > d_low_m.expected_max_sr
    assert d_high_m.dsr < d_low_m.dsr


def test_dsr_single_strong_trial_near_one() -> None:
    rng = np.random.default_rng(99)
    rets = rng.normal(0.005, 0.01, size=1000)
    res = compute_deflated_sharpe_ratio(rets, num_trials=1, trial_sr_variance=0.0)
    assert res.dsr > 0.99
    assert res.overfit_risk == "LOW"


def test_dsr_penalizes_negative_skew_and_fat_tails() -> None:
    rng = np.random.default_rng(12)
    gaussian = rng.normal(0.002, 0.01, size=600)
    fat_neg = gaussian.copy()
    fat_neg[::50] = -0.10
    r_gauss = compute_deflated_sharpe_ratio(gaussian, num_trials=1, observed_sr=0.15)
    r_fat = compute_deflated_sharpe_ratio(fat_neg, num_trials=1, observed_sr=0.15)
    assert r_fat.skewness < r_gauss.skewness
    assert r_fat.excess_kurtosis > r_gauss.excess_kurtosis
    assert r_fat.dsr < r_gauss.dsr


def test_monte_carlo_deterministic_seed_and_ordering() -> None:
    pnls = [100.0, -50.0, 200.0, -80.0, 150.0, -30.0, 90.0]
    mc1 = run_monte_carlo_bootstrap(pnls, initial_capital=10_000.0, n_simulations=1000, seed=42)
    mc2 = run_monte_carlo_bootstrap(pnls, initial_capital=10_000.0, n_simulations=1000, seed=42)
    assert mc1.p50 == mc2.p50
    assert mc1.p05[-1] <= mc1.p25[-1] <= mc1.p50[-1] <= mc1.p75[-1] <= mc1.p95[-1]
    assert 0.0 <= mc1.prob_dd_gt_20 <= 1.0


def test_lttb_preserves_endpoints_and_pinned_markers() -> None:
    ts = list(range(1000))
    vals = [float(np.sin(i * 0.05)) for i in ts]
    pinned = {123, 456, 789}
    idx = lttb_downsample_indices(ts, vals, threshold=50, pinned_timestamps=pinned)
    assert idx[0] == 0
    assert idx[-1] == 999
    assert pinned.issubset(set(idx))
