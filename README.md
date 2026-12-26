# ChronoBacktest

[![MIT License](https://img.shields.io/badge/license-MIT-emerald.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](cpp/CMakeLists.txt)
[![Python 3.12+](https://img.shields.io/badge/python-3.12%2B-blue.svg)](pyproject.toml)
[![React 19](https://img.shields.io/badge/react-19-61dafb.svg)](frontend/package.json)

**ChronoBacktest** is a zero-lookahead, event-driven C++20/Python algorithmic backtesting engine and walk-forward risk workbench. It separates the hot simulation loop into a standalone cache-aligned C++20 library (`libchrono`), exposes it to Python via a GIL-free `nanobind` extension, computes institutional overfitting diagnostics (Deflated Sharpe Ratio & Monte Carlo bootstrap), and renders interactive visualizations in a dark-mode React 19 + TradingView `lightweight-charts` v5 terminal.

## Architecture

```text
React 19 + TS + lightweight-charts v5  ──(/api/*)──►  FastAPI + Pydantic v2 + SQLite WAL
                                                               │
                                                   nanobind (nb::gil_scoped_release)
                                                               │
                                                               ▼
                                          libchrono (C++20, O(1) indicators, std::jthread WF)
```

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the full two-phase causal timeline, struct memory layouts (`Bar` 56 B, `OrderEvent` 48 B, `FillEvent` 64 B), concurrency model, and quantitative math formulas.

## Key Engineering Guarantees

- **Strict Zero-Lookahead Invariant:** Orders generated at bar `t` never execute earlier than bar `t+1` open. Verified by a **100-seed lookahead fuzz test** (10× spikes, 90% crashes, and truncation equivalence) across all 4 built-in strategies.
- **Accounting Conservation:** `|cash + market_value - equity| < 1e-6` asserted on every bar; realized PnL and fees reconciled to exact parity.
- **C++/Python Equivalence:** C++20 `nanobind` core matches the pure-Python reference engine on fills, fees, equity curve, and final equity to `< 1e-8` relative tolerance.
- **Overfitting Protection:** Multi-threaded `std::jthread` rolling/anchored Walk-Forward optimizer + Bailey & López de Prado **Deflated Sharpe Ratio (DSR)** adjusted across all `M` tested parameter trials + 1,000-path vectorized Monte Carlo bootstrap.

## Measured Benchmarks (16-Thread CPU, MSVC 2022 Release `/O2`)

See [docs/BENCHMARKS.md](docs/BENCHMARKS.md) and [docs/benchmark_results.json](docs/benchmark_results.json) for full methodology.

| Workload (1,000,000 bars) | Wall Time | Latency | Throughput | Speedup |
| --- | ---: | ---: | ---: | ---: |
| Pure-Python baseline (`DualEmaAtr`) | `6.512 s` | `6,512 ns/bar` | **153.6K bars/sec** | `1.00×` |
| C++20 `nanobind` single-thread | `0.276 s` | **`276.3 ns/bar`** | **3.62M bars/sec** | **23.57×** |
| C++20 parallel Walk-Forward (288 backtests / 144M IS bars) | `9.428 s` | — | **15.27M bars/sec** | — |
| Native C++20 `bench_engine` (no Python ingest) | `104 ms` | **`104.0 ns/bar`** | **9.74M bars/sec** | — |

## Zero-Docker Quick Start

### Prerequisites
- CMake 3.24+ & Ninja
- C++20 compiler: MSVC 2022 (Windows), GCC 13+ (Linux), or Clang 16+ (macOS)
- Python 3.12+ (`uv` recommended) and Node.js 20+

### 1. Build C++20 Core & Run Catch2 Tests
```bash
cmake --preset release-o3
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### 2. Install Python Extension & Backend
```bash
# Windows (inside MSVC x64 Developer Command Prompt or after vcvars64.bat)
uv venv --python 3.13 .venv
uv pip install --python .venv\Scripts\python.exe scikit-build-core nanobind numpy scipy pandas fastapi uvicorn pydantic httpx psutil pytest ruff mypy yfinance
uv pip install --python .venv\Scripts\python.exe --no-build-isolation --no-deps -e .

# Linux / macOS
python3 -m venv .venv && source .venv/bin/activate
pip install -e ".[dev]"
```

### 3. Install Frontend & Launch Workbench
```bash
npm --prefix frontend install
python scripts/run_dev.py
```
- **Web Workbench:** `http://localhost:5173`
- **FastAPI Docs:** `http://127.0.0.1:8000/docs`

## Verification Suite
- **C++20 tests:** `ctest --test-dir build --output-on-failure` (17/17 passing)
- **Python tests:** `pytest -v` (10/10 passing)
- **Python lint:** `ruff check python scripts`
- **Frontend checks:** `npm --prefix frontend run typecheck && npm --prefix frontend run lint && npm --prefix frontend run build`

## License
[MIT](LICENSE)
