# ChronoBacktest Architecture

## High-Level System Diagram

```text
+-------------------------------------------------------------------------+
|                    React 19 + TypeScript Workbench                      |
|  TradingView lightweight-charts v5  |  Recharts  |  Vanilla CSS         |
|  Overview | Analytics | Walk-Forward | Monte Carlo | Trades | Live Paper|
+------------------------------------+------------------------------------+
                                     | HTTP JSON (/api/* via Vite proxy)
                                     v
+-------------------------------------------------------------------------+
|                  FastAPI Orchestration Layer (Python 3.12+)             |
|  Pydantic v2 schemas  |  SQLite WAL (users + runs)  |  scrypt/HS256 JWT |
|  Deflated Sharpe Ratio (DSR) |  1,000-sim Monte Carlo  |  LTTB          |
+------------------------------------+------------------------------------+
                                     | nanobind (NOMINSIZE, /O2 / -O3)
                                     | nb::gil_scoped_release
                                     v
+-------------------------------------------------------------------------+
|                  libchrono — Standalone C++20 Engine                    |
|  Min-Heap CsvDataFeed  |  O(1) Indicators (Welford, Monotonic Deque)    |
|  Two-Phase Causal Loop |  ExecutionSimulator  |  RiskManager            |
|  Portfolio Accounting  |  4 Built-in Strategies | std::jthread WF Pool  |
+-------------------------------------------------------------------------+
```

## Two-Phase Causal Execution Timeline

At every bar `t`, ChronoBacktest enforces the **Strict Zero-Lookahead Invariant** structurally:

```text
Bar t arrives (OHLCV at timestamp t)
  ├── Phase A (Execution):
  │     Evaluate resting/pending OrderEvents created strictly on bars <= t-1.
  │     Apply gap-aware Limit/Stop triggers, causal prior-bar volume participation cap,
  │     square-root market impact slippage, and tiered fees.
  │     Resolve simultaneous Stop + Limit triggers inside the same OHLC bar via
  │     IntraBarTieBreak (Pessimistic/Optimistic) and increment ambiguous_bar_count.
  │     Update Portfolio cash, realized PnL, and position quantities.
  │
  └── Phase B (Decision):
        Mark portfolio to market at bar[t].close and record EquityPoint.
        Push bar[t] into bounded read-only RingBuffer history [t-k, t].
        Invoke IStrategy::on_bar(CausalContext& ctx).
        Validate emitted OrderEvents via RiskManager.
        Queue approved orders strictly for >= bar[t+1] open.
```

Strategies never receive future bars or the full `std::vector<Bar>`.

## Cache-Aligned Struct Layouts (`static_assert`-enforced)

Fields are ordered largest-to-smallest alignment to eliminate hidden padding:

| Struct | `sizeof` | `alignof` | Field Layout |
| --- | ---: | ---: | --- |
| `Bar` | **56 B** | 8 B | `timestamp(8)`, `open(8)`, `high(8)`, `low(8)`, `close(8)`, `volume(8)`, `symbol_id(4)`, `reserved(4)` |
| `OrderEvent` | **48 B** | 8 B | `timestamp(8)`, `order_id(8)`, `quantity(8)`, `limit_price(8)`, `stop_price(8)`, `symbol_id(4)`, `side(1)`, `type(1)`, `tif(1)`, `reserved(1)` |
| `FillEvent` | **64 B** | 8 B | `timestamp(8)`, `order_id(8)`, `quantity(8)`, `fill_price(8)`, `fee(8)`, `slippage(8)`, `remaining_qty(8)`, `symbol_id(4)`, `side(1)`, `is_partial(1)`, `reserved(2)` |

`FillEvent` fits cleanly inside a single 64-byte L1 cache line.

## Concurrency Model

- Every `nanobind` simulation and walk-forward entrypoint releases the Python GIL via `nb::gil_scoped_release`.
- `WalkForwardRunner` spawns a `std::jthread` worker pool where each worker pulls parameter indices via `std::atomic::fetch_add(..., std::memory_order_relaxed)` and owns an isolated `Engine` + strategy instance reading from `const std::span<const Bar>`.
- Tie-breaking is deterministic (strictly higher Sharpe, else lower grid index), ensuring bit-identical results across single- and multi-threaded runs.

## Quantitative Formulas

### Slippage & Square-Root Market Impact

$$P_{\text{fill}} = P_{\text{ref}} \cdot \left(1 + \text{side} \cdot \left(s_{\text{bps}} \cdot 10^{-4} + \eta \cdot \sigma_t \cdot \sqrt{\frac{|q|}{\max(V_{t-1}, 1)}}\right)\right)$$

### Risk & Performance Metrics

- **Sharpe Ratio:** $(\bar{r} - r_f) / s_r \cdot \sqrt{N_{\text{year}}}$ (single-pass Welford online mean/variance).
- **Sortino Ratio:** $(\bar{r} - r_f) / \sigma_{\text{down}} \cdot \sqrt{N_{\text{year}}}$.
- **Max Drawdown:** $\max_t (P_t - E_t) / P_t$, where $P_t = \max_{s \le t} E_s$.
- **Deflated Sharpe Ratio (Bailey & López de Prado, 2014):**

$$\text{SR}^* = \sqrt{V[\{\widehat{\text{SR}}_m\}]} \left((1 - \gamma)\Phi^{-1}\left(1 - \frac{1}{M}\right) + \gamma\Phi^{-1}\left(1 - \frac{1}{Me}\right)\right)$$

$$\text{DSR} = \Phi\left(\frac{(\widehat{\text{SR}} - \text{SR}^*)\sqrt{T - 1}}{\sqrt{1 - \gamma_3\widehat{\text{SR}} + \frac{\gamma_4 - 1}{4}\widehat{\text{SR}}^2}}\right)$$
