"""OHLCV CSV loading, validation, catalog listing, and market-data downloaders."""

from __future__ import annotations

import io
import os
import zipfile
from dataclasses import dataclass
from datetime import UTC, datetime
from pathlib import Path

import httpx
import numpy as np
import pandas as pd
from numpy.typing import NDArray

REQUIRED_COLUMNS = ("timestamp", "open", "high", "low", "close", "volume")


def _resolve_repo_root() -> Path:
    env_root = os.environ.get("CHRONO_REPO_ROOT")
    if env_root:
        return Path(env_root).resolve()
    # Check source-tree location (editable install) and cwd (non-editable wheel on Render).
    for candidate in (Path(__file__).resolve().parents[2], Path.cwd().resolve()):
        if (candidate / "data" / "samples").is_dir() or (candidate / "frontend" / "dist").is_dir():
            return candidate
    return Path.cwd().resolve()


REPO_ROOT = _resolve_repo_root()
DATA_DIR = REPO_ROOT / "data"
SAMPLES_DIR = DATA_DIR / "samples"


@dataclass(frozen=True, slots=True)
class DatasetInfo:
    """Metadata describing a locally available OHLCV CSV dataset."""

    id: str
    symbol: str
    timeframe: str
    path: str
    bar_count: int
    start_date: str
    end_date: str
    size_bytes: int
    is_sample: bool


@dataclass(frozen=True, slots=True)
class OHLCVArrays:
    """Contiguous NumPy arrays ready for zero-copy C++ ingestion."""

    timestamps: NDArray[np.int64]
    open: NDArray[np.float64]
    high: NDArray[np.float64]
    low: NDArray[np.float64]
    close: NDArray[np.float64]
    volume: NDArray[np.float64]

    def __len__(self) -> int:
        return int(self.timestamps.shape[0])


def validate_ohlcv_frame(df: pd.DataFrame) -> pd.DataFrame:
    """Validate OHLCV invariants and return a normalized DataFrame."""
    missing = [col for col in REQUIRED_COLUMNS if col not in df.columns]
    if missing:
        raise ValueError(f"Missing required OHLCV columns: {missing}")

    clean = df.loc[:, list(REQUIRED_COLUMNS)].copy()
    clean["timestamp"] = clean["timestamp"].astype(np.int64)
    for col in ("open", "high", "low", "close", "volume"):
        clean[col] = clean[col].astype(np.float64)

    if len(clean) == 0:
        raise ValueError("OHLCV dataset is empty")

    price_cols = clean.loc[:, ["open", "high", "low", "close", "volume"]].to_numpy()
    if not np.all(np.isfinite(price_cols)):
        raise ValueError("OHLCV dataset contains non-finite (NaN/Inf) values")

    ts = clean["timestamp"].to_numpy()
    if len(ts) > 1 and not np.all(ts[1:] > ts[:-1]):
        raise ValueError("Timestamps must be strictly monotonically increasing")

    max_oc = np.maximum(clean["open"].to_numpy(), clean["close"].to_numpy())
    min_oc = np.minimum(clean["open"].to_numpy(), clean["close"].to_numpy())
    high = clean["high"].to_numpy()
    low = clean["low"].to_numpy()
    if not np.all(high + 1e-12 >= max_oc):
        raise ValueError("OHLCV invariant violated: high < max(open, close)")
    if not np.all(low - 1e-12 <= min_oc):
        raise ValueError("OHLCV invariant violated: low > min(open, close)")
    if not np.all(clean["volume"].to_numpy() >= 0.0):
        raise ValueError("OHLCV invariant violated: negative volume")

    return clean


def load_ohlcv_csv(csv_path: str | Path) -> OHLCVArrays:
    """Read, validate, and convert an OHLCV CSV file into contiguous NumPy arrays."""
    path = Path(csv_path)
    if not path.is_file():
        raise FileNotFoundError(f"Dataset CSV not found: {path}")
    df = pd.read_csv(path)
    clean = validate_ohlcv_frame(df)
    return OHLCVArrays(
        timestamps=np.ascontiguousarray(clean["timestamp"].to_numpy(dtype=np.int64)),
        open=np.ascontiguousarray(clean["open"].to_numpy(dtype=np.float64)),
        high=np.ascontiguousarray(clean["high"].to_numpy(dtype=np.float64)),
        low=np.ascontiguousarray(clean["low"].to_numpy(dtype=np.float64)),
        close=np.ascontiguousarray(clean["close"].to_numpy(dtype=np.float64)),
        volume=np.ascontiguousarray(clean["volume"].to_numpy(dtype=np.float64)),
    )


def resolve_dataset_path(dataset_id: str) -> Path:
    """Resolve a dataset ID (e.g. 'SPY_1d') or filename to its CSV path."""
    stem = dataset_id.removesuffix(".csv")
    candidates = [
        SAMPLES_DIR / f"{stem}.csv",
        DATA_DIR / f"{stem}.csv",
    ]
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    raise FileNotFoundError(f"Dataset '{dataset_id}' not found in data/samples/ or data/")


def _ns_to_iso_date(ts_ns: int) -> str:
    return datetime.fromtimestamp(ts_ns / 1e9, tz=UTC).strftime("%Y-%m-%d")


def _parse_symbol_timeframe(stem: str) -> tuple[str, str]:
    if "_" in stem:
        symbol, tf = stem.rsplit("_", 1)
        return symbol.upper(), tf
    return stem.upper(), "1d"


def list_available_datasets(
    samples_dir: Path = SAMPLES_DIR,
    data_dir: Path = DATA_DIR,
) -> list[DatasetInfo]:
    """List validated CSV datasets available in data/samples/ and data/."""
    results: list[DatasetInfo] = []
    seen_ids: set[str] = set()

    for directory, is_sample in ((samples_dir, True), (data_dir, False)):
        if not directory.exists():
            continue
        for csv_file in sorted(directory.glob("*.csv")):
            dataset_id = csv_file.stem
            if dataset_id in seen_ids:
                continue
            try:
                arrays = load_ohlcv_csv(csv_file)
            except ValueError:
                continue
            seen_ids.add(dataset_id)
            symbol, timeframe = _parse_symbol_timeframe(dataset_id)
            results.append(
                DatasetInfo(
                    id=dataset_id,
                    symbol=symbol,
                    timeframe=timeframe,
                    path=str(csv_file),
                    bar_count=len(arrays),
                    start_date=_ns_to_iso_date(int(arrays.timestamps[0])),
                    end_date=_ns_to_iso_date(int(arrays.timestamps[-1])),
                    size_bytes=csv_file.stat().st_size,
                    is_sample=is_sample,
                )
            )
    return results


def download_yfinance_csv(
    symbol: str,
    interval: str = "1d",
    period: str = "5y",
    output_dir: Path = DATA_DIR,
) -> Path:
    """Download equity/ETF OHLCV bars via yfinance and save validated CSV."""
    import yfinance as yf

    ticker = yf.Ticker(symbol)
    hist = ticker.history(period=period, interval=interval, auto_adjust=True)
    if hist.empty:
        raise RuntimeError(f"yfinance returned no data for {symbol} ({interval}, {period})")

    idx = pd.to_datetime(hist.index, utc=True).as_unit("ns")
    timestamps_ns = idx.asi8.astype(np.int64, copy=False)

    open_p = hist["Open"].to_numpy(dtype=np.float64)
    close_p = hist["Close"].to_numpy(dtype=np.float64)
    high_p = np.maximum(hist["High"].to_numpy(dtype=np.float64), np.maximum(open_p, close_p))
    low_p = np.minimum(hist["Low"].to_numpy(dtype=np.float64), np.minimum(open_p, close_p))
    vol = np.maximum(hist["Volume"].to_numpy(dtype=np.float64), 0.0)

    df = validate_ohlcv_frame(
        pd.DataFrame(
            {
                "timestamp": timestamps_ns,
                "open": open_p,
                "high": high_p,
                "low": low_p,
                "close": close_p,
                "volume": vol,
            }
        )
    )

    output_dir.mkdir(parents=True, exist_ok=True)
    out_path = output_dir / f"{symbol.upper()}_{interval}.csv"
    df.to_csv(out_path, index=False)
    return out_path


def download_binance_vision_csv(
    symbol: str,
    interval: str = "1m",
    year: int = 2025,
    month: int = 1,
    output_dir: Path = DATA_DIR,
) -> Path:
    """Download monthly crypto klines from Binance Vision public ZIP archive."""
    sym = symbol.upper()
    url = (
        f"https://data.binance.vision/data/spot/monthly/klines/"
        f"{sym}/{interval}/{sym}-{interval}-{year:04d}-{month:02d}.zip"
    )
    response = httpx.get(url, timeout=30.0, follow_redirects=True)
    response.raise_for_status()

    with zipfile.ZipFile(io.BytesIO(response.content)) as zf:
        csv_names = [name for name in zf.namelist() if name.endswith(".csv")]
        if not csv_names:
            raise RuntimeError(f"No CSV found inside Binance Vision archive: {url}")
        with zf.open(csv_names[0]) as fh:
            raw = pd.read_csv(fh, header=None)

    raw_ts = raw.iloc[:, 0].to_numpy(dtype=np.int64)
    # Binance spot klines switched from ms to us in 2025; normalize to Unix nanoseconds.
    timestamps_ns = raw_ts * 1_000_000 if raw_ts.max() < 10_000_000_000_000 else raw_ts * 1_000

    open_p = raw.iloc[:, 1].to_numpy(dtype=np.float64)
    high_p = raw.iloc[:, 2].to_numpy(dtype=np.float64)
    low_p = raw.iloc[:, 3].to_numpy(dtype=np.float64)
    close_p = raw.iloc[:, 4].to_numpy(dtype=np.float64)
    vol = raw.iloc[:, 5].to_numpy(dtype=np.float64)

    df = validate_ohlcv_frame(
        pd.DataFrame(
            {
                "timestamp": timestamps_ns,
                "open": open_p,
                "high": np.maximum(high_p, np.maximum(open_p, close_p)),
                "low": np.minimum(low_p, np.minimum(open_p, close_p)),
                "close": close_p,
                "volume": np.maximum(vol, 0.0),
            }
        )
    )

    output_dir.mkdir(parents=True, exist_ok=True)
    out_path = output_dir / f"{sym}_{interval}_{year:04d}-{month:02d}.csv"
    df.to_csv(out_path, index=False)
    return out_path
