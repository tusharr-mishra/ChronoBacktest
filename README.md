<div align="center">

# ChronoBacktest

**Zero-lookahead C++20/Python backtesting engine & walk-forward risk workbench.**

<p>
  <a href="https://github.com/tusharr-mishra/ChronoBacktest/actions/workflows/ci.yml"><img src="https://img.shields.io/github/actions/workflow/status/tusharr-mishra/ChronoBacktest/ci.yml?branch=main&label=CI&style=flat-square" alt="CI Status" /></a>
  <img src="https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=cplusplus&logoColor=white" alt="C++20" />
  <img src="https://img.shields.io/badge/Python-3.12%2B-3776AB?style=flat-square&logo=python&logoColor=white" alt="Python 3.12+" />
  <img src="https://img.shields.io/badge/FastAPI-009688?style=flat-square&logo=fastapi&logoColor=white" alt="FastAPI" />
  <img src="https://img.shields.io/badge/React-19-61DAFB?style=flat-square&logo=react&logoColor=black" alt="React 19" />
  <img src="https://img.shields.io/badge/TypeScript-5.7-3178C6?style=flat-square&logo=typescript&logoColor=white" alt="TypeScript" />
  <img src="https://img.shields.io/badge/SQLite-WAL-003B57?style=flat-square&logo=sqlite&logoColor=white" alt="SQLite WAL" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-MIT-EC4899?style=flat-square" alt="MIT License" /></a>
</p>

<p>
  <a href="#architecture">Architecture</a> ·
  <a href="#engineering-highlights-google-xyz">Highlights</a> ·
  <a href="#benchmarks">Benchmarks</a> ·
  <a href="#features">Features</a> ·
  <a href="#quick-start">Quick Start</a> ·
  <a href="docs/ARCHITECTURE.md">Tech Spec</a> ·
  <a href="docs/BENCHMARKS.md">Benchmark Report</a>
</p>

</div>

---

**ChronoBacktest** replays years of historical market prices **one bar at a time** — never peeking into the future — so you can measure strategy returns, realistic trading friction, and overfitting risk without risking real capital. It pairs a standalone **C++20 simulation core** (`libchrono`) with a GIL-free **`nanobind`** bridge, a **FastAPI + SQLite WAL** backend (with `scrypt`/JWT auth), and a **React 19 + TradingView `lightweight-charts` v5** research workbench featuring free **Binance Live Paper Trading**.

---

## Architecture

<p align="center">
  <img src="docs/architecture.jpg" alt="ChronoBacktest System Architecture" width="90%" />
</p>

- **Two-Phase Zero-Lookahead Loop:** Phase A executes resting orders created strictly on bars `≤ t-1` at bar `t` open (gap fills, participation caps, square-root impact, fees). Phase B marks to market at bar `t` close, updates O(1) indicators, runs the strategy, checks risk limits, and queues new orders strictly for `≥ t+1`.
- **Cache-Aligned Layouts (`static_assert`):** `Bar` (`56 B`), `OrderEvent` (`48 B`), and `FillEvent` (`64 B`, single L1 cache line).
- Full mathematical formulas and concurrency spec: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

---

## Engineering Highlights (Google XYZ)

- **Throughput & Parallelism:** Engineered a zero-lookahead C++20 backtesting engine achieving **3.62M bars/sec** (`276.29 ns/bar`) and a **23.57× speedup** over a faithful pure-Python baseline (and **15.27M bars/sec** across 144M bars / 288 parallel walk-forward backtests in `9.43 s`), by designing cache-aligned `56B`/`48B`/`64B` structs, O(1) streaming indicators, and GIL-free `nanobind` + `std::jthread` parallelism.
- **Causality & Verification:** Guaranteed strict zero-lookahead correctness across 4 strategies with **17/17 Catch2** and **10/10 pytest** checks passing (including `< 1e-8` C++/Python parity and `|cash + MV - equity| < 1e-6`), by enforcing a two-phase bar loop, 100-seed future-mutation fuzzing, truncation equivalence, and GitHub Actions CI.
- **Full-Stack Risk Workbench:** Built a **12-endpoint** FastAPI, SQLite WAL, and React 19 TypeScript workbench executing `1,255`-bar `SPY` backtests in **`0.14 ms`**, by integrating TradingView `lightweight-charts` v5, `scrypt`/HS256 JWT auth with owner-scoped runs, Deflated Sharpe Ratio (DSR), 1,000-path Monte Carlo bootstrap, and Binance live paper trading.

---

## Benchmarks

Measured on **1,000,000 synthetic OHLCV bars** (`16` logical threads, Windows 11, MSVC 2022 Release `/O2`). Raw data: [docs/benchmark_results.json](docs/benchmark_results.json) · Full report: [docs/BENCHMARKS.md](docs/BENCHMARKS.md).

| Workload | Wall Time | Latency | Throughput | Speedup |
| --- | ---: | ---: | ---: | ---: |
| Pure-Python baseline (`DualEmaAtr`) | `6.512 s` | `6,512 ns/bar` | **153.6K bars/sec** | `1.00×` |
| C++20 `nanobind` single-thread (incl. NumPy ingest) | `0.276 s` | **`276.3 ns/bar`** | **3.62M bars/sec** | **23.57×** |
| C++20 parallel Walk-Forward (288 backtests / 144M bars) | `9.428 s` | — | **15.27M bars/sec** | — |
| Native C++20 `bench_engine` (no Python ingest) | `104 ms` | **`104.0 ns/bar`** | **9.74M bars/sec** | — |

---

## Features

| Area | Capabilities | Key Files |
| --- | --- | --- |
| **C++20 Core Engine** | Min-heap multi-symbol feed, O(1) indicators (SMA, EMA, ATR, Welford `RollingStats`, RSI, Donchian), gap fills, participation caps, sqrt market impact, drawdown kill-switch | [engine.cpp](cpp/src/engine.cpp) · [execution_sim.cpp](cpp/src/execution_sim.cpp) · [indicators.cpp](cpp/src/indicators.cpp) |
| **4 Built-in Strategies** | `DualEmaAtrStrategy`, `BollingerZScoreStrategy`, `DonchianBreakoutStrategy`, `StatisticalPairsStrategy` (rolling OLS hedge + causal forward-fill) | [strategy.cpp](cpp/src/strategy.cpp) |
| **Quant Risk & Stats** | Bailey & López de Prado **Deflated Sharpe Ratio**, 1,000-path vectorized **Monte Carlo bootstrap**, **LTTB** downsampling, Walk-Forward efficiency & Sharpe decay | [stats.py](python/chrono_backtest/stats.py) |
| **API & Auth (MVC)** | **12 FastAPI endpoints**, Pydantic v2 schemas, SQLite WAL persistence, salted `scrypt` hashing + HS256 JWT, strict owner-scoped run isolation | [routes_backtest.py](python/chrono_backtest/api/routes_backtest.py) · [auth.py](python/chrono_backtest/api/auth.py) · [storage.py](python/chrono_backtest/api/storage.py) |
| **Interactive Workbench** | Black & Pink **Vanilla CSS** UI (`Times New Roman`), TradingView v5 candlestick + equity/drawdown charts, plain-English `?` tooltips & Guide, trade blotter CSV export, **free Binance Live Paper Trading** | [App.tsx](frontend/src/App.tsx) · [LivePaperTradingPanel.tsx](frontend/src/components/LivePaperTradingPanel.tsx) |
| **Verification & CI** | 100-seed lookahead fuzzing, accounting invariants, `< 1e-8` C++/Python parity, GitHub Actions CI | [test_engine_invariants.cpp](cpp/tests/test_engine_invariants.cpp) · [ci.yml](.github/workflows/ci.yml) |

---

## Quick Start

<details>
<summary><strong>Click to expand zero-Docker setup instructions (Windows / Linux / macOS)</strong></summary>

```bash
# 1. Build C++20 core & run Catch2 tests
cmake --preset release-o3
cmake --build build --parallel
ctest --test-dir build --output-on-failure

# 2. Set up Python venv & compile the nanobind extension
# Windows (inside MSVC x64 Developer Prompt / after vcvars64.bat):
uv venv --python 3.13 .venv
uv pip install --python .venv/Scripts/python.exe scikit-build-core nanobind numpy scipy pandas fastapi uvicorn pydantic httpx psutil pytest ruff mypy yfinance
uv pip install --python .venv/Scripts/python.exe --no-build-isolation --no-deps -e .

# Linux / macOS:
python3 -m venv .venv && source .venv/bin/activate
pip install -e ".[dev]"

# 3. Install frontend packages & launch both servers
npm --prefix frontend install
.venv/Scripts/python.exe scripts/run_dev.py
```

- **Web Workbench:** `http://localhost:5173`
- **Swagger API Docs:** `http://127.0.0.1:8000/docs`

</details>

<details>
<summary><strong>Top 8 Files to Review for Interviews</strong></summary>

1. [types.hpp](cpp/include/chrono/types.hpp) & [events.hpp](cpp/include/chrono/events.hpp) — Cache-aligned structs & `std::variant` events
2. [engine.cpp](cpp/src/engine.cpp) — Two-phase causal loop & `std::jthread` Walk-Forward pool
3. [execution_sim.cpp](cpp/src/execution_sim.cpp) — Gap fills, participation caps, square-root impact formula
4. [indicators.cpp](cpp/src/indicators.cpp) — O(1) Welford online stats & monotonic deque Donchian channel
5. [test_engine_invariants.cpp](cpp/tests/test_engine_invariants.cpp) — 100-seed zero-lookahead fuzz & accounting checks
6. [nanobind_module.cpp](cpp/bindings/nanobind_module.cpp) — Zero-copy NumPy bridge & `nb::gil_scoped_release`
7. [stats.py](python/chrono_backtest/stats.py) — Deflated Sharpe Ratio, Monte Carlo bootstrap, LTTB
8. [auth.py](python/chrono_backtest/api/auth.py) — Salted `scrypt` hashing & HS256 JWT authorization

</details>

---

## Verification

```bash
ctest --test-dir build --output-on-failure                                                # 17/17 C++20 tests
pytest -v                                                                                  # 10/10 Python/API/auth tests
ruff check python scripts                                                                  # Zero lint issues
npm --prefix frontend run typecheck && npm --prefix frontend run lint && npm --prefix frontend run build
```

## License

Released under the [MIT License](LICENSE).
