import type { BacktestResponse } from "../api/types";

interface BackendPipelineCardProps {
  backtest: BacktestResponse | null;
}

export function BackendPipelineCard({ backtest }: BackendPipelineCardProps) {
  return (
    <section className="cb-panel">
      <div className="cb-panel-header">
        <h3 className="cb-panel-title">Engine Architecture &amp; Execution Flow</h3>
        {backtest && (
          <span className="cb-panel-meta tabular-nums">
            Last run: {backtest.bar_count.toLocaleString()} bars in{" "}
            {backtest.engine_execution_ms.toFixed(2)} ms
          </span>
        )}
      </div>

      <div className="cb-pipeline-steps">
        <div className="cb-step-card">
          <span className="cb-step-num">Stage 01</span>
          <h4 className="cb-step-title">Data Ingestion</h4>
          <p className="cb-step-desc">
            OHLCV CSV series are validated for monotonicity and passed as contiguous NumPy arrays
            into C++20 via nanobind.
          </p>
        </div>

        <div className="cb-step-card">
          <span className="cb-step-num">Stage 02</span>
          <h4 className="cb-step-title">Causal Simulation</h4>
          <p className="cb-step-desc">
            Orders generated on bar <em>t</em> execute no earlier than bar <em>t+1</em> open with
            gap-aware Limit/Stop matching.
          </p>
        </div>

        <div className="cb-step-card">
          <span className="cb-step-num">Stage 03</span>
          <h4 className="cb-step-title">Risk &amp; Friction</h4>
          <p className="cb-step-desc">
            Applies volume participation caps, square-root market impact slippage, commissions,
            leverage limits, and drawdown kill-switch.
          </p>
        </div>

        <div className="cb-step-card">
          <span className="cb-step-num">Stage 04</span>
          <h4 className="cb-step-title">Validation &amp; Persistence</h4>
          <p className="cb-step-desc">
            Computes Deflated Sharpe Ratio, 1,000-path Monte Carlo bootstrap intervals, and stores
            run metadata in SQLite WAL.
          </p>
        </div>
      </div>
    </section>
  );
}
