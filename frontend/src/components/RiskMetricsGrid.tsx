import type { BacktestResponse, OverfitRisk } from "../api/types";
import { InfoTip } from "./InfoTip";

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
        <div className="cb-kpi-top">
          <span className="cb-kpi-label">Total Return</span>
          <InfoTip text="Overall profit or loss from start to end of the test period." />
        </div>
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
        tip="Return earned per unit of risk. Higher is better; above 1.0 is generally strong."
        value={metrics.sharpe.toFixed(2)}
        sub={`VaR ${pct(metrics.var_95)}`}
        tone={metrics.sharpe >= 1 ? "profit" : "default"}
      />

      <MetricCard
        label="Max Drawdown"
        tip="Largest drop from a peak balance to a subsequent low during the test."
        value={`-${pct(metrics.max_drawdown)}`}
        sub={`Final $${metrics.final_equity.toLocaleString(undefined, {
          maximumFractionDigits: 0,
        })}`}
        tone="loss"
      />

      <div className="cb-kpi-card">
        <div className="cb-kpi-top">
          <span className="cb-kpi-label">
            Deflated Sharpe{" "}
            <InfoTip text="Adjusts the Sharpe Ratio for luck and multiple strategy trials. Closer to 1.0 means lower chance of overfitting." />
          </span>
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
            tip="Similar to Sharpe, but only penalizes losing volatility instead of upside swings."
            value={metrics.sortino.toFixed(2)}
            sub={`Turnover ${metrics.turnover.toFixed(2)}×`}
          />
          <MetricCard
            label="Calmar Ratio"
            tip="Annualized return divided by maximum drawdown. Higher means smoother growth."
            value={metrics.calmar.toFixed(2)}
            sub={`${metrics.total_trades} trades`}
          />
          <MetricCard
            label="Win Rate"
            tip="Percentage of closed trades that ended with a net profit after fees."
            value={pct(metrics.win_rate)}
            sub={`PF ${metrics.profit_factor >= 1e8 ? "∞" : metrics.profit_factor.toFixed(2)}`}
          />
          <MetricCard
            label="Engine Time"
            tip="How fast the C++20 engine simulated every historical bar."
            value={`${engine_execution_ms.toFixed(2)} ms`}
            sub={`${bar_count.toLocaleString()} bars`}
          />
        </>
      )}
    </div>
  );
}

interface MetricCardProps {
  label: string;
  tip: string;
  value: string;
  sub: string;
  tone?: "default" | "profit" | "loss";
}

function MetricCard({ label, tip, value, sub, tone = "default" }: MetricCardProps) {
  const toneClass =
    tone === "profit"
      ? "cb-text-profit"
      : tone === "loss"
        ? "cb-text-loss"
        : "";
  return (
    <div className="cb-kpi-card">
      <div className="cb-kpi-top">
        <span className="cb-kpi-label">{label}</span>
        <InfoTip text={tip} />
      </div>
      <div className={`cb-kpi-value tabular-nums ${toneClass}`}>{value}</div>
      <div className="cb-kpi-sub tabular-nums">{sub}</div>
    </div>
  );
}
