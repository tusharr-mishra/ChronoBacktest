<div align="center">

# ChronoBacktest

**Zero-lookahead C++20/Python backtesting engine with walk-forward risk analysis**

[![Live Demo](https://img.shields.io/badge/Live%20Demo-Render-EC4899?style=flat-square&logo=render&logoColor=white)](https://chronobacktest.onrender.com/)
[![CI](https://img.shields.io/github/actions/workflow/status/tusharr-mishra/ChronoBacktest/ci.yml?branch=main&label=CI&style=flat-square)](https://github.com/tusharr-mishra/ChronoBacktest/actions/workflows/ci.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=cplusplus&logoColor=white)
![Python 3.12+](https://img.shields.io/badge/Python-3.12%2B-3776AB?style=flat-square&logo=python&logoColor=white)
[![MIT License](https://img.shields.io/badge/License-MIT-green?style=flat-square)](LICENSE)

[**Live App**](https://chronobacktest.onrender.com/) · [**API Docs**](https://chronobacktest.onrender.com/docs)

</div>

ChronoBacktest replays historical market data one bar at a time, without access to future prices, to measure strategy returns, trading friction and overfitting risk before any capital is at stake.

It combines:

- **`libchrono`**, a standalone C++20 simulation core
- **`nanobind` bindings** that release the GIL during simulation
- **A FastAPI backend** with SQLite (WAL) persistence and JWT authentication
- **A React 19 web interface** with TradingView `lightweight-charts` and Binance live paper trading

## Architecture

<p align="center">
  <img src="docs/architecture.jpg" alt="ChronoBacktest system architecture" width="90%" />
</p>

Each bar `t` is processed in two phases:

1. **Execute:** orders created on bars `≤ t-1` are filled from the open of bar `t`, applying gap fills, participation caps, square-root market impact and fees.
2. **Evaluate:** the portfolio is marked to market at the close, indicators update in O(1), the strategy runs, risk limits are checked, and new orders are queued for bar `t+1` or later.

Core event layouts are enforced with `static_assert`: `Bar` (56 B), `OrderEvent` (48 B) and `FillEvent` (64 B).

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the formulas and concurrency model.

## Features

- **Execution simulation:** multi-symbol min-heap feed, gap fills, causal prior-volume participation caps, market impact, intra-bar stop/target tie-break (`Pessimistic`/`Optimistic`) with ambiguity count, drawdown kill-switch
- **Indicators:** SMA, EMA, ATR, RSI, Donchian channel and rolling statistics (Welford)
- **Strategies:** dual EMA with ATR, Bollinger z-score, Donchian breakout, statistical pairs (rolling OLS hedge)
- **Risk analytics:** Deflated Sharpe Ratio, Monte Carlo bootstrap (1,000 paths), walk-forward efficiency and Sharpe decay
- **API:** 12 endpoints, Pydantic v2 schemas, `scrypt` password hashing, HS256 JWT, per-user run isolation
- **Web interface:** candlestick, equity and drawdown charts, LTTB downsampling, trade blotter CSV export, built-in guide

## Performance

Measured on 1,000,000 synthetic OHLCV bars (16 logical threads, Windows 11, MSVC 2022 Release `/O2`).

| Workload | Wall time | Per bar | Bars/sec |
| --- | ---: | ---: | ---: |
| Pure-Python baseline (dual EMA/ATR) | 6.512 s | 6,512 ns | 153.6K |
| C++ via Python, single thread, incl. NumPy ingest | 0.276 s | 276.3 ns | 3.62M |
| Native C++ (`bench_engine`) | 104 ms | 104.0 ns | 9.74M |
| Parallel walk-forward (288 backtests, 144M bars) | 9.428 s | n/a | 15.27M |

The single-threaded Python binding is **23.57× faster** than the pure-Python baseline. See [docs/BENCHMARKS.md](docs/BENCHMARKS.md) for methodology and [raw results](docs/benchmark_results.json).

## Getting Started

Build and test the C++ core (on Windows, use an MSVC x64 Developer Prompt):

```bash
cmake --preset release-o3
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Install the Python package.

**Windows**

```bat
uv venv --python 3.13 .venv
.venv\Scripts\activate
uv pip install scikit-build-core nanobind numpy scipy pandas fastapi uvicorn pydantic httpx psutil pytest ruff mypy yfinance
uv pip install --no-build-isolation --no-deps -e .
```

**Linux / macOS**

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install -e ".[dev]"
```

Start the application from the activated environment:

```bash
npm --prefix frontend install
python scripts/run_dev.py
```

- Web interface: `http://localhost:5173`
- API documentation: `http://127.0.0.1:8000/docs`

## Testing

The suite covers lookahead fuzzing (100 seeds), truncation equivalence, accounting invariants and C++/Python parity (tolerance `1e-8`).

```bash
ctest --test-dir build --output-on-failure
pytest -v
ruff check python scripts
npm --prefix frontend run typecheck
npm --prefix frontend run lint
npm --prefix frontend run build
```

## Project Layout

| Path | Contents |
| --- | --- |
| [`cpp/src/engine.cpp`](cpp/src/engine.cpp) | Event loop and walk-forward thread pool |
| [`cpp/src/execution_sim.cpp`](cpp/src/execution_sim.cpp) | Fill and market impact model |
| [`cpp/src/strategy.cpp`](cpp/src/strategy.cpp) | Built-in strategies |
| [`cpp/bindings/`](cpp/bindings/nanobind_module.cpp) | Python bindings |
| [`python/chrono_backtest/`](python/chrono_backtest) | Statistics and API |
| [`frontend/`](frontend) | React web interface |

## License

Released under the [MIT License](LICENSE).
