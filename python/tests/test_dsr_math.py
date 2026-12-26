"""Analytical tests for Deflated Sharpe Ratio, Monte Carlo bootstrap, and LTTB."""

from __future__ import annotations

import numpy as np
from chrono_backtest.stats import (
    compute_deflated_sharpe_ratio,
    lttb_downsample_indices,
    run_monte_carlo_bootstrap,
)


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
