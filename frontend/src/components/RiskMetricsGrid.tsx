import type { BacktestResponse, OverfitRisk } from "../api/types";

interface RiskMetricsGridProps {
  backtest: BacktestResponse | null;
  loading: boolean;
  compact?: boolean;
}

function pct(v: number): string {
  return `${(v * 100).toFixed(2)}%`;
}

function riskBadgeClass(risk: OverfitRisk): string {
  if (risk === "LOW") return "cb-risk-badge cb-risk-low";
  if (risk === "MODERATE") return "cb-risk-badge cb-risk-moderate";
  return "cb-risk-badge cb-risk-high";
}

export function RiskMetricsGrid({
  backtest,
  loading,
  compact = false,
}: RiskMetricsGridProps) {
  if (loading && !backtest) {
    return (
      <div className="cb-kpi-grid">
        {Array.from({ length: compact ? 4 : 8 }).map((_, i) => (
          <div key={i} className="cb-skeleton" />
        ))}
      </div>
    );
  }

  if (!backtest) {
    return null;
  }

  const { metrics, dsr, engine_execution_ms, bar_count } = backtest;
  const retPositive = metrics.total_return >= 0;

  return (
    <div className="cb-kpi-grid">
      <div className="cb-kpi-card cb-kpi-card-hero">
        <div className="cb-kpi-label">Total Return</div>
        <div
          className="cb-kpi-value tabular-nums"
          style={{ color: retPositive ? "#6EE7B7" : "#FCA5A5" }}
        >
          {pct(metrics.total_return)}
        </div>
        <div className="cb-kpi-sub tabular-nums">CAGR {pct(metrics.cagr)}</div>
      </div>

      <MetricCard
        label="Sharpe Ratio"
        value={metrics.sharpe.toFixed(2)}
        sub={`VaR (95%) ${pct(metrics.var_95)}`}
        tone={metrics.sharpe >= 1 ? "profit" : "default"}
      />

      <MetricCard
        label="Max Drawdown"
        value={`-${pct(metrics.max_drawdown)}`}
        sub={`Ending $${metrics.final_equity.toLocaleString(undefined, {
          maximumFractionDigits: 0,
        })}`}
        tone="loss"
      />

      <div className="cb-kpi-card">
        <div className="cb-kpi-top">
          <span className="cb-kpi-label">Deflated Sharpe</span>
          <span className={riskBadgeClass(dsr.overfit_risk)}>
            {dsr.overfit_risk}
          </span>
        </div>
        <div className="cb-kpi-value tabular-nums">{dsr.dsr.toFixed(3)}</div>
        <div className="cb-kpi-sub tabular-nums">
          Skew {dsr.skewness.toFixed(2)} · Kurt {dsr.excess_kurtosis.toFixed(2)}
        </div>
      </div>

      {!compact && (
        <>
          <MetricCard
            label="Sortino Ratio"
            value={metrics.sortino.toFixed(2)}
            sub={`Turnover ${metrics.turnover.toFixed(2)}×`}
          />
          <MetricCard
            label="Calmar Ratio"
            value={metrics.calmar.toFixed(2)}
            sub={`${metrics.total_trades} closed trades`}
          />
          <MetricCard
            label="Win Rate"
            value={pct(metrics.win_rate)}
            sub={`Profit Factor ${
              metrics.profit_factor >= 1e8 ? "∞" : metrics.profit_factor.toFixed(2)
            }`}
          />
          <MetricCard
            label="Execution Time"
            value={`${engine_execution_ms.toFixed(2)} ms`}
            sub={`${bar_count.toLocaleString()} bars · ${metrics.total_fills} fills`}
          />
        </>
      )}
    </div>
  );
}

interface MetricCardProps {
  label: string;
  value: string;
  sub: string;
  tone?: "default" | "profit" | "loss";
}

function MetricCard({ label, value, sub, tone = "default" }: MetricCardProps) {
  const toneClass =
    tone === "profit"
      ? "cb-text-profit"
      : tone === "loss"
        ? "cb-text-loss"
        : "";
  return (
    <div className="cb-kpi-card">
      <div className="cb-kpi-label">{label}</div>
      <div className={`cb-kpi-value tabular-nums ${toneClass}`}>{value}</div>
      <div className="cb-kpi-sub tabular-nums">{sub}</div>
    </div>
  );
}
