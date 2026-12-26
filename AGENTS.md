# ChronoBacktest — Workspace Engineering Standards

## Core Philosophy

- **Human-like, idiomatic code:** Use clear, self-documenting names and concise *why*-comments explaining invariants, numerical stability (e.g., Welford's online algorithm), or cache layout. Never write robotic *what*-comments (e.g., `// increment counter`), dead code, placeholder `TODO`s, or swallowed exceptions.
- **Strict Zero-Lookahead Invariant:** Orders generated on Bar `t` MUST NOT execute earlier than Bar `t+1` open. Strategies never see future bars or the full price vector — only the current bar `t` and a bounded read-only lookback window `[t-k, t]`.
- **Zero-Docker Native Build:** Every target must compile and run natively on Windows (MSVC 2022), Linux (GCC 13+), and macOS (Clang 16+) using CMake presets and Ninja.
- **Atomic Git Hygiene:** Commit per logical verified milestone using Conventional Commits. Before every commit, verify clean builds with zero warnings and passing tests. Never commit build artifacts (`build/`), virtualenvs (`.venv/`), `node_modules/`, compiled binaries, or database files.

## Architecture Boundaries

- `cpp/` — Standalone C++20 core simulation engine (`libchrono`), Catch2 v3 test suite, and Google Benchmark harness. Zero Python or web dependencies.
- `python/` — Reserved for `nanobind` bindings and FastAPI orchestration (Parts 2–3).
- `frontend/` — Reserved for React 19 + TypeScript + TradingView `lightweight-charts` v5 workbench (Part 3).
- `data/samples/` — Only compact demo CSV files may be tracked here; all other `data/*` files are gitignored.
