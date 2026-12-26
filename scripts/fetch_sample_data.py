"""Download compact demo OHLCV CSVs into data/samples/ (with offline synthetic fallback)."""

from __future__ import annotations

from datetime import UTC, datetime, timedelta
from pathlib import Path

import numpy as np
import pandas as pd
from chrono_backtest.data_loader import SAMPLES_DIR, download_yfinance_csv, validate_ohlcv_frame

DEMO_SYMBOLS = [
    ("SPY", 420.0, 0.0004, 0.011, 101),
    ("NVDA", 55.0, 0.0012, 0.028, 202),
    ("QQQ", 360.0, 0.0005, 0.014, 303),
]


def generate_synthetic_csv(
    symbol: str,
    start_price: float,
    drift: float,
    vol: float,
    seed: int,
    n_bars: int = 1260,
    output_dir: Path = SAMPLES_DIR,
) -> Path:
    """Create a deterministic realistic daily OHLCV sample when offline."""
    rng = np.random.default_rng(seed)
    start_dt = datetime(2021, 1, 4, tzinfo=UTC)
    dates: list[int] = []
    curr = start_dt
    while len(dates) < n_bars:
        if curr.weekday() < 5:
            dates.append(int(curr.timestamp() * 1_000_000_000))
        curr += timedelta(days=1)

    opens = np.empty(n_bars, dtype=np.float64)
    highs = np.empty(n_bars, dtype=np.float64)
    lows = np.empty(n_bars, dtype=np.float64)
    closes = np.empty(n_bars, dtype=np.float64)
    volumes = rng.integers(15_000_000, 95_000_000, size=n_bars).astype(np.float64)

    price = start_price
    rets = rng.normal(drift, vol, size=n_bars)
    for i in range(n_bars):
        op = price * (1.0 + rng.normal(0.0, vol * 0.25))
        cl = max(1.0, op * (1.0 + rets[i]))
        hi = max(op, cl) * (1.0 + abs(rng.normal(0.0, vol * 0.5)))
        lo = max(0.5, min(op, cl) * (1.0 - abs(rng.normal(0.0, vol * 0.5))))
        opens[i] = round(op, 4)
        highs[i] = round(hi, 4)
        lows[i] = round(lo, 4)
        closes[i] = round(cl, 4)
        price = cl

    df = validate_ohlcv_frame(
        pd.DataFrame(
            {
                "timestamp": dates,
                "open": opens,
                "high": highs,
                "low": lows,
                "close": closes,
                "volume": volumes,
            }
        )
    )
    output_dir.mkdir(parents=True, exist_ok=True)
    out_path = output_dir / f"{symbol}_1d.csv"
    df.to_csv(out_path, index=False)
    return out_path


def main() -> None:
    SAMPLES_DIR.mkdir(parents=True, exist_ok=True)
    for symbol, start_price, drift, vol, seed in DEMO_SYMBOLS:
        try:
            path = download_yfinance_csv(symbol, interval="1d", period="5y", output_dir=SAMPLES_DIR)
            print(f"[yfinance] Saved {path} ({path.stat().st_size:,} bytes)")
        except Exception as exc:
            print(f"[fallback] yfinance failed for {symbol} ({exc}); generating synthetic CSV")
            path = generate_synthetic_csv(symbol, start_price, drift, vol, seed)
            print(f"[synthetic] Saved {path} ({path.stat().st_size:,} bytes)")


if __name__ == "__main__":
    main()
