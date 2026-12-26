import type { BacktestResponse } from "../api/types";

interface BackendPipelineCardProps {
  backtest: BacktestResponse | null;
}

const STRATEGY_DESCRIPTIONS: Record<string, string> = {
  dual_ema_atr: "Buys/sells fast vs. slow EMA crossovers with ATR volatility position sizing.",
  bollinger_zscore: "Mean-reverts price extremes using Welford online rolling mean & std Z-score.",
  donchian_breakout: "Follows N-bar high/low channel breakouts protected by an ATR trailing stop.",
  statistical_pairs: "Trades rolling OLS spread divergence between two synchronized assets.",
};

export function BackendPipelineCard({ backtest }: BackendPipelineCardProps) {
  const summary = backtest
    ? `Active Run: Simulated ${backtest.bar_count.toLocaleString()} bars of ${backtest.dataset_id} in ${backtest.engine_execution_ms.toFixed(2)} ms using ${backtest.strategy.replaceAll("_", " ")} — produced ${backtest.metrics.total_fills} fills (${backtest.metrics.total_trades} closed trades), computed DSR (${backtest.dsr.dsr.toFixed(3)}), and ran ${backtest.monte_carlo.n_simulations.toLocaleString()} Monte Carlo resamples.`
    : "Choose a dataset and strategy on the left, then click Run Backtest to stream OHLCV bars through the C++20 engine.";

  const strategyHint = backtest
    ? STRATEGY_DESCRIPTIONS[backtest.strategy] ?? ""
    : "Zero-lookahead guarantee: orders placed on bar t fill no earlier than bar t+1 open.";

  return (
    <section className="cb-pipeline" aria-label="Backend Execution Pipeline">
      <div className="cb-pipeline-top">
        <h2 className="cb-pipeline-title">How the Backend Processed This Run</h2>
        <p className="cb-pipeline-summary">{summary}</p>
      </div>

      <div className="cb-pipeline-steps">
        <div className="cb-step-card">
          <span className="cb-step-num">Step 1 · Data</span>
          <h3 className="cb-step-title">Validated Market Feed</h3>
          <p className="cb-step-desc">
            Reads strictly monotonic OHLCV CSV bars into contiguous NumPy arrays for zero-copy C++
            ingestion via nanobind.
          </p>
        </div>

        <div className="cb-step-card">
          <span className="cb-step-num">Step 2 · C++20</span>
          <h3 className="cb-step-title">Two-Phase Causal Engine</h3>
          <p className="cb-step-desc">
            Phase A fills prior orders at bar <em>t</em> open. Phase B updates O(1) indicators and
            queues new orders strictly for <em>t+1</em>.
          </p>
        </div>

        <div className="cb-step-card">
          <span className="cb-step-num">Step 3 · Risk</span>
          <h3 className="cb-step-title">Execution & Accounting</h3>
          <p className="cb-step-desc">{strategyHint}</p>
        </div>

        <div className="cb-step-card">
          <span className="cb-step-num">Step 4 · Python</span>
          <h3 className="cb-step-title">Overfitting & Storage</h3>
          <p className="cb-step-desc">
            Computes Deflated Sharpe Ratio, 1,000-path Monte Carlo bootstrap fan, LTTB chart
            downsampling, and saves to SQLite WAL.
          </p>
        </div>
      </div>
    </section>
  );
}
