# ChronoBacktest Benchmarks

All numbers below are measured directly on this hardware from [benchmark_results.json](benchmark_results.json) and the native Google Benchmark harness (`build/cpp/bench_engine.exe`).

## Hardware & Build Environment

- **OS:** Windows 11 (`Windows-11-10.0.26300-SP0`)
- **CPU:** `Intel64 Family 6 Model 186 Stepping 2, GenuineIntel` (**16 logical threads**)
- **Compiler:** MSVC 2022 (`19.44.35230` x64), C++20, `Release NOMINSIZE (/O2 /Ob2)`
- **Python:** 3.13.7 with `nanobind` 3.1.0 + `nb::gil_scoped_release`

## End-to-End Python vs C++20 (`scripts/run_benchmarks.py --bars 1000000`)

Measured over **1,000,000 synthetic OHLCV bars** (`DualEmaAtr`, `fast=10`, `slow=30`, `atr=14`, exact `161` fills in both implementations):

| Engine / Workload | Wall Time | Latency | Bars / sec | Events / sec | Speedup |
| --- | ---: | ---: | ---: | ---: | ---: |
| Pure-Python baseline (single thread) | `6.512 s` | `6,512.37 ns/bar` | **153,554** | 153,579 | `1.00×` |
| C++20 `nanobind` (single thread, includes NumPy → C++ ingest) | `0.276 s` | **`276.29 ns/bar`** | **3,619,376** | 3,619,959 | **23.57×** |
| C++20 parallel Walk-Forward (`std::jthread`, 6 folds × 48 combos = **288 backtests / 144M IS bars**) | `9.428 s` | — | **15,273,679** | — | — |

- **Peak RSS memory:** `322.77 MB`
- **Fill count parity:** `161` (Python) vs `161` (C++20)

## Native C++20 Google Benchmark (`bench_engine.exe`)

Measured directly in C++ without Python/NumPy ingestion overhead:

| Benchmark | Wall Time | Latency | Throughput |
| --- | ---: | ---: | ---: |
| `BM_SingleThreadEngine/100000` | `10.0 ms` | `100.0 ns/bar` | **9.99M bars/sec** |
| `BM_SingleThreadEngine/1000000` | `104 ms` | `104.0 ns/bar` | **9.74M bars/sec** |
| `BM_WalkForwardParallel` (6 folds × 16 combos × 40K IS bars) | `218 ms` | — | **~17.6M bars/sec** wall-clock |

## Key Engineering Finding

`scikit-build-core` defaulted to `Debug` (`/Od`) during initial editable install, capping Python-invoked throughput at ~904K bars/sec (`69.1s` for 288 backtests on 250K bars). Adding `cmake.build-type = "Release"` and explicit `/O2 /Ob2` (`-O3` on GCC/Clang) delivered a **~99× speedup** on the 250K-bar walk-forward sweep (`69.1s → 0.696s`).

## Reproduce

```bash
# Native C++20 microbenchmarks
cmake --preset release-o3
cmake --build build --parallel
./build/cpp/bench_engine

# End-to-end Python vs C++20 benchmark
python scripts/run_benchmarks.py --bars 1000000
```
