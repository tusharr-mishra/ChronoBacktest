import type { BacktestResponse, OverfitRisk } from "../api/types";

interface RiskMetricsGridProps {
  backtest: BacktestResponse | null;
  loading: boolean;
}

function pct(v: number): string {
  return `${(v * 100).toFixed(2)}%`;
}

function riskBadgeClass(risk: OverfitRisk): string {
  if (risk === "LOW") {
    return "border-emerald-500/40 bg-emerald-500/15 text-emerald-300";
  }
  if (risk === "MODERATE") {
    return "border-amber-500/40 bg-amber-500/15 text-amber-300";
  }
  return "border-rose-500/40 bg-rose-500/15 text-rose-300";
}

export function RiskMetricsGrid({ backtest, loading }: RiskMetricsGridProps) {
  if (loading && !backtest) {
    return (
      <div className="grid grid-cols-2 gap-3 lg:grid-cols-4">
        {Array.from({ length: 8 }).map((_, i) => (
          <div
            key={i}
            className="h-20 animate-pulse rounded border border-slate-800 bg-[#111827]"
          />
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
    <div className="grid grid-cols-2 gap-3 lg:grid-cols-4">
      <MetricCard
        label="Total Return / CAGR"
        value={pct(metrics.total_return)}
        sub={`CAGR ${pct(metrics.cagr)}`}
        accent={retPositive ? "emerald" : "rose"}
      />
      <MetricCard
        label="Annualized Sharpe"
        value={metrics.sharpe.toFixed(2)}
        sub={`VaR(95%) ${pct(metrics.var_95)}`}
        accent={metrics.sharpe >= 1 ? "emerald" : "default"}
      />
      <div className="rounded border border-slate-800 bg-[#111827] p-3">
        <div className="flex items-center justify-between">
          <span className="text-[11px] font-medium text-slate-400">
            Deflated Sharpe (DSR)
          </span>
          <span
            className={`rounded border px-1.5 py-0.5 text-[10px] font-semibold ${riskBadgeClass(
              dsr.overfit_risk,
            )}`}
          >
            {dsr.overfit_risk}
          </span>
        </div>
        <div className="mt-1.5 text-lg font-semibold text-slate-100 tabular-nums">
          {dsr.dsr.toFixed(3)}
        </div>
        <div className="mt-0.5 text-[11px] text-slate-400 tabular-nums">
          Skew {dsr.skewness.toFixed(2)} · Kurt {dsr.excess_kurtosis.toFixed(2)}
        </div>
      </div>
      <MetricCard
        label="Sortino Ratio"
        value={metrics.sortino.toFixed(2)}
        sub={`Turnover ${metrics.turnover.toFixed(2)}x`}
      />
      <MetricCard
        label="Max Drawdown"
        value={`-${pct(metrics.max_drawdown)}`}
        sub={`Final $${metrics.final_equity.toLocaleString(undefined, { maximumFractionDigits: 0 })}`}
        accent="rose"
      />
      <MetricCard
        label="Calmar Ratio"
        value={metrics.calmar.toFixed(2)}
        sub={`Trades ${metrics.total_trades}`}
      />
      <MetricCard
        label="Win Rate / PF"
        value={pct(metrics.win_rate)}
        sub={`PF ${metrics.profit_factor >= 1e8 ? "∞" : metrics.profit_factor.toFixed(2)}`}
      />
      <MetricCard
        label="C++20 Exec Time"
        value={`${engine_execution_ms.toFixed(2)} ms`}
        sub={`${bar_count.toLocaleString()} bars · ${metrics.total_fills} fills`}
        accent="cyan"
      />
    </div>
  );
}

interface MetricCardProps {
  label: string;
  value: string;
  sub: string;
  accent?: "default" | "emerald" | "rose" | "cyan";
}

function MetricCard({ label, value, sub, accent = "default" }: MetricCardProps) {
  const color =
    accent === "emerald"
      ? "text-emerald-400"
      : accent === "rose"
        ? "text-rose-400"
        : accent === "cyan"
          ? "text-cyan-400"
          : "text-slate-100";

  return (
    <div className="rounded border border-slate-800 bg-[#111827] p-3">
      <div className="text-[11px] font-medium text-slate-400">{label}</div>
      <div className={`mt-1.5 text-lg font-semibold tabular-nums ${color}`}>
        {value}
      </div>
      <div className="mt-0.5 text-[11px] text-slate-400 tabular-nums">{sub}</div>
    </div>
  );
}
