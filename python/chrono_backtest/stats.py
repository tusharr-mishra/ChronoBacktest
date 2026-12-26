"""Institutional quantitative statistics: Deflated Sharpe Ratio, Monte Carlo, and LTTB."""

from __future__ import annotations

import math
from dataclasses import dataclass
from typing import Literal

import numpy as np
from numpy.typing import NDArray
from scipy.stats import norm

EULER_GAMMA = 0.5772156649015329
OverfitRisk = Literal["LOW", "MODERATE", "HIGH"]


@dataclass(frozen=True, slots=True)
class DSRResult:
    """Deflated Sharpe Ratio diagnostic (Bailey & López de Prado, 2014)."""

    dsr: float
    expected_max_sr: float
    skewness: float
    excess_kurtosis: float
    overfit_risk: OverfitRisk


@dataclass(frozen=True, slots=True)
class MonteCarloResult:
    """Vectorized bootstrap equity fan paths and drawdown risk intervals."""

    p05: list[float]
    p25: list[float]
    p50: list[float]
    p75: list[float]
    p95: list[float]
    prob_dd_gt_20: float
    terminal_equity_ci_95: tuple[float, float]
    max_drawdown_ci_95: tuple[float, float]
    n_simulations: int


def compute_returns_from_equity(equity: NDArray[np.float64] | list[float]) -> NDArray[np.float64]:
    """Compute simple period returns from an equity curve."""
    arr = np.asarray(equity, dtype=np.float64)
    if arr.size < 2:
        return np.empty(0, dtype=np.float64)
    prev = arr[:-1]
    safe_prev = np.where(np.abs(prev) > 1e-12, prev, np.nan)
    rets = (arr[1:] - prev) / safe_prev
    return np.nan_to_num(rets, nan=0.0, posinf=0.0, neginf=0.0)


def compute_deflated_sharpe_ratio(
    returns: NDArray[np.float64] | list[float],
    num_trials: int = 1,
    trial_sr_variance: float = 0.0,
    observed_sr: float | None = None,
) -> DSRResult:
    """Compute Bailey & López de Prado's Deflated Sharpe Ratio (DSR).

    Uses per-period (non-annualized) Sharpe ratios inside the variance-adjusted
    test statistic so the sample size T and higher moments are dimensionally aligned.
    """
    r = np.asarray(returns, dtype=np.float64)
    t_obs = int(r.size)
    if t_obs < 4:
        return DSRResult(
            dsr=0.0,
            expected_max_sr=0.0,
            skewness=0.0,
            excess_kurtosis=0.0,
            overfit_risk="HIGH",
        )

    mean = float(np.mean(r))
    std = float(np.std(r, ddof=1))
    if std <= 1e-12:
        return DSRResult(
            dsr=0.0,
            expected_max_sr=0.0,
            skewness=0.0,
            excess_kurtosis=0.0,
            overfit_risk="HIGH",
        )

    sr_hat = (mean / std) if observed_sr is None else float(observed_sr)

    centered = (r - mean) / std
    skew = float(np.mean(centered**3))
    kurt = float(np.mean(centered**4))  # Pearson kurtosis (normal = 3.0)
    excess_kurt = kurt - 3.0

    # Expected maximum Sharpe across M independent trials under the null.
    m_trials = max(1, int(num_trials))
    sr_var = max(0.0, float(trial_sr_variance))
    if m_trials <= 1 or sr_var <= 1e-15:
        sr_star = 0.0
    else:
        p1 = min(1.0 - 1e-12, 1.0 - 1.0 / m_trials)
        p2 = min(1.0 - 1e-12, 1.0 - 1.0 / (m_trials * math.e))
        z1 = float(norm.ppf(p1))
        z2 = float(norm.ppf(p2))
        sr_star = math.sqrt(sr_var) * ((1.0 - EULER_GAMMA) * z1 + EULER_GAMMA * z2)

    denom_sq = 1.0 - skew * sr_hat + ((kurt - 1.0) / 4.0) * (sr_hat**2)
    denom = math.sqrt(max(denom_sq, 1e-12))
    z_score = ((sr_hat - sr_star) * math.sqrt(t_obs - 1)) / denom
    dsr_val = float(np.clip(norm.cdf(z_score), 0.0, 1.0))

    if dsr_val >= 0.95:
        risk: OverfitRisk = "LOW"
    elif dsr_val >= 0.50:
        risk = "MODERATE"
    else:
        risk = "HIGH"

    return DSRResult(
        dsr=dsr_val,
        expected_max_sr=sr_star,
        skewness=skew,
        excess_kurtosis=excess_kurt,
        overfit_risk=risk,
    )


def run_monte_carlo_bootstrap(
    trade_pnls: NDArray[np.float64] | list[float],
    initial_capital: float,
    n_simulations: int = 1000,
    seed: int | None = 42,
) -> MonteCarloResult:
    """Vectorized bootstrap resampling of trade PnLs to estimate equity/DD uncertainty."""
    pnls = np.asarray(trade_pnls, dtype=np.float64)
    n_sims = max(1, int(n_simulations))
    if pnls.size == 0:
        flat = [float(initial_capital)]
        return MonteCarloResult(
            p05=flat,
            p25=flat,
            p50=flat,
            p75=flat,
            p95=flat,
            prob_dd_gt_20=0.0,
            terminal_equity_ci_95=(float(initial_capital), float(initial_capital)),
            max_drawdown_ci_95=(0.0, 0.0),
            n_simulations=n_sims,
        )

    rng = np.random.default_rng(seed)
    n_trades = int(pnls.size)
    indices = rng.integers(0, n_trades, size=(n_sims, n_trades))
    sampled = pnls[indices]

    paths = np.empty((n_sims, n_trades + 1), dtype=np.float64)
    paths[:, 0] = initial_capital
    np.cumsum(sampled, axis=1, out=paths[:, 1:])
    paths[:, 1:] += initial_capital

    pct = np.percentile(paths, [5.0, 25.0, 50.0, 75.0, 95.0], axis=0)
    peaks = np.maximum.accumulate(paths, axis=1)
    safe_peaks = np.where(peaks > 1e-12, peaks, 1.0)
    drawdowns = np.where(peaks > 1e-12, (peaks - paths) / safe_peaks, 0.0)
    max_dds = np.max(drawdowns, axis=1)

    terminals = paths[:, -1]
    term_lo, term_hi = np.percentile(terminals, [2.5, 97.5])
    dd_lo, dd_hi = np.percentile(max_dds, [2.5, 97.5])

    return MonteCarloResult(
        p05=[float(x) for x in pct[0]],
        p25=[float(x) for x in pct[1]],
        p50=[float(x) for x in pct[2]],
        p75=[float(x) for x in pct[3]],
        p95=[float(x) for x in pct[4]],
        prob_dd_gt_20=float(np.mean(max_dds > 0.20)),
        terminal_equity_ci_95=(float(term_lo), float(term_hi)),
        max_drawdown_ci_95=(float(dd_lo), float(dd_hi)),
        n_simulations=n_sims,
    )


def lttb_downsample_indices(
    timestamps: NDArray[np.int64] | list[int],
    values: NDArray[np.float64] | list[float],
    threshold: int,
    pinned_timestamps: set[int] | None = None,
) -> list[int]:
    """Largest-Triangle-Three-Buckets downsampling preserving peaks and pinned markers."""
    n = len(timestamps)
    if threshold <= 0 or n <= threshold or threshold < 3:
        return list(range(n))

    x = np.asarray(timestamps, dtype=np.float64)
    y = np.asarray(values, dtype=np.float64)

    sampled: list[int] = [0]
    bucket_size = (n - 2) / (threshold - 2)
    a = 0

    for i in range(threshold - 2):
        avg_start = int(math.floor((i + 1) * bucket_size)) + 1
        avg_end = int(math.floor((i + 2) * bucket_size)) + 1
        avg_end = min(avg_end, n)
        if avg_end <= avg_start:
            avg_x = x[min(avg_start, n - 1)]
            avg_y = y[min(avg_start, n - 1)]
        else:
            avg_x = float(np.mean(x[avg_start:avg_end]))
            avg_y = float(np.mean(y[avg_start:avg_end]))

        range_offs = int(math.floor(i * bucket_size)) + 1
        range_to = int(math.floor((i + 1) * bucket_size)) + 1
        range_to = min(range_to, n - 1)

        if range_to <= range_offs:
            next_idx = min(range_offs, n - 2)
        else:
            px = x[range_offs:range_to]
            py = y[range_offs:range_to]
            areas = np.abs((x[a] - avg_x) * (py - y[a]) - (x[a] - px) * (avg_y - y[a]))
            next_idx = range_offs + int(np.argmax(areas))

        sampled.append(next_idx)
        a = next_idx

    sampled.append(n - 1)

    if pinned_timestamps:
        keep = set(sampled)
        for idx, ts in enumerate(timestamps):
            if int(ts) in pinned_timestamps:
                keep.add(idx)
        return sorted(keep)

    return sampled
