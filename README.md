# ChronoBacktest

**ChronoBacktest** is a fast, zero-lookahead trading simulator and research workbench. Think of it as a *time-machine practice run* for trading strategies: you pick a real asset (like `SPY`, `NVDA`, or `QQQ`) and a strategy rule, and the engine replays years of past prices **one bar at a time** — never peeking into the future — to show profit/loss, realistic trading costs, overfitting risk, and worst-case scenarios.

It also includes a **free Live Paper-Trading tab** (real-time Binance crypto prices with fake money, zero API key needed) and optional **JWT authentication** so multiple users can keep private saved runs.

---

## System Architecture (MVC + High-Performance Core)

```text
┌──────────────────────────────────────────────────────────────────────┐
│  VIEW — React 19 + TypeScript + Vanilla CSS (frontend/)              │
│  Overview │ Analytics │ Walk-Forward │ Monte Carlo │ Trades │ Live   │
│  TradingView lightweight-charts v5  ·  Recharts  ·  Guide & Tooltips │
└───────────────────────────────────┬──────────────────────────────────┘
                                    │ HTTP JSON (/api/* via Vite proxy)
                                    ▼
┌──────────────────────────────────────────────────────────────────────┐
│  CONTROLLER — FastAPI Routers (python/chrono_backtest/api/)          │
│  routes_auth.py      → /api/auth/register, /login, /me               │
│  routes_backtest.py  → /api/health, /datasets, /backtest,            │
│                        /walk-forward, /runs (owner-scoped)           │
└───────────────────┬──────────────────────────────────┬───────────────┘
                    │                                  │
                    ▼                                  ▼
┌────────────────────────────────────┐  ┌──────────────────────────────┐
│  MODEL — Schemas & Persistence     │  │  SERVICES — Quant & Auth     │
│  schemas.py (Pydantic v2)          │  │  auth.py (scrypt + HS256 JWT)│
│  storage.py (SQLite WAL, users +   │  │  stats.py (DSR, Monte Carlo, │
│              owner-scoped runs)    │  │            LTTB downsampler) │
│                                    │  │  data_loader.py (CSV/yfinance│
└────────────────────────────────────┘  └──────────────┬───────────────┘
                                                       │ nanobind (GIL released)
                                                       ▼
┌──────────────────────────────────────────────────────────────────────┐
│  ENGINE — Standalone C++20 Core (cpp/)                               │
│  CsvDataFeed (min-heap)  ·  O(1) Indicators (Welford, Monotonic Deq) │
│  Two-Phase Causal Loop   ·  ExecutionSimulator (gap, fee, sqrt imp.) │
│  RiskManager & Portfolio ·  4 Strategies  ·  std::jthread WF Pool    │
└──────────────────────────────────────────────────────────────────────┘
```

### How Zero-Lookahead Works (Two-Phase Loop)
At every historical bar `t`:
1. **Phase A (Execute old orders):** Fills pending orders created strictly on bars `≤ t-1` at bar `t` open (modeling slippage, market impact, volume caps, and fees).
2. **Phase B (Decide for tomorrow):** Marks the portfolio to market at bar `t` close, updates indicators using only `[t-k, t]`, runs the strategy, checks risk limits, and queues new orders strictly for bar `t+1` or later.

---

## Project Structure

```text
ChronoBacktest/
├── cpp/                        # Standalone C++20 simulation engine (libchrono)
│   ├── include/chrono/         # Public headers (types, events, engine, indicators, strategy)
│   ├── src/                    # Implementations (no Python/web dependencies)
│   ├── bindings/               # nanobind C++ <-> Python bridge (GIL-free)
│   ├── tests/
│   │   ├── test_core.cpp              # RingBuffer, EventQueue, O(1) indicators, CsvDataFeed
│   │   └── test_engine_invariants.cpp # Slippage, accounting, 100-seed lookahead fuzz, WF
│   └── benchmarks/             # Google Benchmark native C++ microbenchmarks
│
├── python/                     # FastAPI backend, quant stats & persistence
│   ├── chrono_backtest/
│   │   ├── api/                # MVC layer: schemas & storage (Model), routes (Controller)
│   │   ├── data_loader.py      # CSV validator + yfinance & Binance Vision downloaders
│   │   ├── stats.py            # Deflated Sharpe Ratio, Monte Carlo bootstrap, LTTB
│   │   └── baseline_python_engine.py  # Pure-Python reference mirror for parity tests
│   └── tests/
│       ├── test_engine_and_stats.py   # C++/Python parity (<1e-8), WF, DSR, MC, LTTB
│       └── test_api_and_auth.py       # All HTTP endpoints, JWT auth, IDOR isolation
│
├── frontend/                   # React 19 + TypeScript + Vanilla CSS (Black & Pink UI)
│   └── src/
│       ├── api/                # Typed fetch client + Bearer token handling
│       ├── hooks/              # Workbench state hook (auto-loads SPY demo run)
│       └── components/         # Charts, TradeBlotter, WalkForward, MonteCarlo, LivePaper, Auth
│
├── data/samples/               # Tracked compact demo CSVs (SPY, NVDA, QQQ — ~396 KB)
├── docs/                       # ARCHITECTURE.md, BENCHMARKS.md, benchmark_results.json
├── scripts/                    # fetch_sample_data.py, run_benchmarks.py, run_dev.py
└── .github/workflows/ci.yml    # Automated CI for C++20, Python, and React
```

---

## Engineering Highlights (Google XYZ)

Each highlight follows Google’s **XYZ format** (*Accomplished [X], as measured by [Y], by doing [Z]*), backed strictly by verified repository measurements:

- **Engine Throughput & Parallelism:** Engineered a zero-lookahead C++20 backtesting engine achieving **3.62M bars/sec** (`276.29 ns/bar`) and a **23.57× speedup** over a faithful pure-Python baseline (and **15.27M bars/sec** across 144M bars / 288 parallel walk-forward backtests in `9.43 s`), by designing cache-aligned `56B`/`48B`/`64B` structs, O(1) streaming indicators, and GIL-free `nanobind` + `std::jthread` parallelism.
- **Causality & Verification:** Guaranteed strict zero-lookahead correctness across 4 strategies with **17/17 Catch2** and **10/10 pytest** checks passing (including `< 1e-8` C++/Python parity and `|cash + MV - equity| < 1e-6`), by enforcing a two-phase bar loop, 100-seed future-mutation fuzzing, truncation equivalence, and GitHub Actions CI.
- **Full-Stack Risk Workbench:** Built a **12-endpoint** FastAPI, SQLite WAL, and React 19 TypeScript workbench executing `1,255`-bar `SPY` backtests in **`0.14 ms`**, by integrating TradingView `lightweight-charts` v5, `scrypt`/HS256 JWT auth with owner-scoped runs, Deflated Sharpe Ratio (DSR), 1,000-path Monte Carlo bootstrap, and Binance live paper trading.

---

## Measured Benchmarks (1,000,000 Bars, 16-Thread CPU, MSVC Release `/O2`)

| Workload | Wall Time | Latency | Throughput | Speedup |
| --- | ---: | ---: | ---: | ---: |
| Pure-Python baseline (`DualEmaAtr`) | `6.512 s` | `6,512 ns/bar` | **153.6K bars/sec** | `1.00×` |
| C++20 `nanobind` single-thread | `0.276 s` | **`276.3 ns/bar`** | **3.62M bars/sec** | **23.57×** |
| C++20 parallel Walk-Forward (288 backtests / 144M IS bars) | `9.428 s` | — | **15.27M bars/sec** | — |
| Native C++20 `bench_engine` (no Python ingest) | `104 ms` | **`104.0 ns/bar`** | **9.74M bars/sec** | — |

Full methodology: [docs/BENCHMARKS.md](docs/BENCHMARKS.md) · Deep technical spec: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)

---

## Quick Start (Zero Docker)

```bash
# 1. Build C++20 core & run Catch2 tests
cmake --preset release-o3
cmake --build build --parallel
ctest --test-dir build --output-on-failure

# 2. Set up Python venv & compile the nanobind extension
# (On Windows, run inside an MSVC x64 Developer prompt / after vcvars64.bat)
uv venv --python 3.13 .venv
uv pip install --python .venv/Scripts/python.exe scikit-build-core nanobind numpy scipy pandas fastapi uvicorn pydantic httpx psutil pytest ruff mypy yfinance
uv pip install --python .venv/Scripts/python.exe --no-build-isolation --no-deps -e .

# 3. Install frontend packages & launch both servers together
npm --prefix frontend install
.venv/Scripts/python.exe scripts/run_dev.py
```

- **Web App:** `http://localhost:5173`
- **API Docs:** `http://127.0.0.1:8000/docs`

---

## Verification & Quality Gates

```bash
ctest --test-dir build --output-on-failure   # 17/17 C++20 tests (incl. 100-seed lookahead fuzz)
pytest -v                                     # 10/10 Python, parity, auth & IDOR tests
ruff check python scripts                     # Zero lint warnings
npm --prefix frontend run typecheck && npm --prefix frontend run lint && npm --prefix frontend run build
```

## Top 8 Files for Interview Prep

1. `cpp/include/chrono/types.hpp` & `events.hpp` — Cache-aligned structs & `std::variant` events
2. `cpp/src/engine.cpp` — Two-phase causal loop & `std::jthread` Walk-Forward pool
3. `cpp/src/execution_sim.cpp` — Gap fills, participation caps, square-root impact formula
4. `cpp/src/indicators.cpp` — O(1) Welford online stats & monotonic deque Donchian channel
5. `cpp/tests/test_engine_invariants.cpp` — 100-seed zero-lookahead fuzz & accounting checks
6. `cpp/bindings/nanobind_module.cpp` — Zero-copy NumPy bridge & `nb::gil_scoped_release`
7. `python/chrono_backtest/stats.py` — Deflated Sharpe Ratio, Monte Carlo bootstrap, LTTB
8. `python/chrono_backtest/api/auth.py` — Salted `scrypt` hashing & HS256 JWT authorization

## License
[MIT](LICENSE)
