"""Walk-forward isolation, chronological ordering, and determinism tests."""

from __future__ import annotations

import math

from chrono_backtest import StrategyParams, WalkForwardConfig, run_walk_forward_arrays
from chrono_backtest.data_loader import SAMPLES_DIR, load_ohlcv_csv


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
