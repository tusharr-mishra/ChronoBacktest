import {
  Area,
  CartesianGrid,
  ComposedChart,
  Line,
  ResponsiveContainer,
  Tooltip,
  XAxis,
  YAxis,
} from "recharts";

import type { MonteCarloDTO } from "../api/types";

interface MonteCarloModalProps {
  monteCarlo: MonteCarloDTO;
  var95: number;
}

export function MonteCarloModal({ monteCarlo, var95 }: MonteCarloModalProps) {
  const data = monteCarlo.p50.map((_, idx) => ({
    step: idx,
    p05: Math.round(monteCarlo.p05[idx]),
    p25: Math.round(monteCarlo.p25[idx]),
    p50: Math.round(monteCarlo.p50[idx]),
    p75: Math.round(monteCarlo.p75[idx]),
    p95: Math.round(monteCarlo.p95[idx]),
  }));

  return (
    <div className="cb-stack">
      <div className="cb-kpi-grid">
        <div className="cb-kpi-card">
          <div className="cb-kpi-label">Bootstrap Simulations</div>
          <div className="cb-kpi-value tabular-nums">
            {monteCarlo.n_simulations.toLocaleString()}
          </div>
          <div className="cb-kpi-sub">Vectorized NumPy trade resamples</div>
        </div>
        <div className="cb-kpi-card">
          <div className="cb-kpi-label">Prob. Drawdown &gt; 20%</div>
          <div
            className={`cb-kpi-value tabular-nums ${
              monteCarlo.prob_dd_gt_20 > 0.25 ? "cb-text-loss" : "cb-text-profit"
            }`}
          >
            {(monteCarlo.prob_dd_gt_20 * 100).toFixed(1)}%
          </div>
          <div className="cb-kpi-sub">Share of paths breaching 20% drawdown</div>
        </div>
        <div className="cb-kpi-card">
          <div className="cb-kpi-label">VaR (95% / bar)</div>
          <div className="cb-kpi-value tabular-nums cb-text-warn">
            {(var95 * 100).toFixed(2)}%
          </div>
          <div className="cb-kpi-sub">Historical 5th-percentile bar loss</div>
        </div>
        <div className="cb-kpi-card">
          <div className="cb-kpi-label">Terminal 95% CI</div>
          <div className="cb-kpi-value tabular-nums" style={{ fontSize: 18 }}>
            ${Math.round(monteCarlo.terminal_equity_ci_95[0]).toLocaleString()} – $
            {Math.round(monteCarlo.terminal_equity_ci_95[1]).toLocaleString()}
          </div>
          <div className="cb-kpi-sub tabular-nums">
            Max DD CI: {(monteCarlo.max_drawdown_ci_95[0] * 100).toFixed(1)}% –{" "}
            {(monteCarlo.max_drawdown_ci_95[1] * 100).toFixed(1)}%
          </div>
        </div>
      </div>

      <div className="cb-panel">
        <div className="cb-panel-header">
          <h3 className="cb-panel-title">
            Bootstrap Equity Confidence Fan (5th / 25th / 50th / 75th / 95th Percentiles)
          </h3>
          <span className="cb-panel-meta">
            Reshuffles realized trade order to stress-test sequence risk
          </span>
        </div>

        <div style={{ height: 340, width: "100%" }}>
          <ResponsiveContainer width="100%" height="100%">
            <ComposedChart data={data}>
              <CartesianGrid stroke="#E6D8C7" strokeDasharray="3 3" />
              <XAxis dataKey="step" stroke="#0B1957" fontSize={12} />
              <YAxis
                stroke="#0B1957"
                fontSize={12}
                tickFormatter={(v: number) => `$${(v / 1000).toFixed(0)}k`}
              />
              <Tooltip
                contentStyle={{
                  backgroundColor: "#FDFBF7",
                  border: "1px solid #0B1957",
                  color: "#0B1957",
                  fontFamily: '"Times New Roman", Times, serif',
                }}
              />
              <Area
                type="monotone"
                dataKey="p95"
                stroke="#0284C7"
                fill="rgba(14,165,233,0.14)"
                name="95th Percentile"
              />
              <Area
                type="monotone"
                dataKey="p75"
                stroke="#0D8A5E"
                fill="rgba(16,185,129,0.16)"
                name="75th Percentile"
              />
              <Line
                type="monotone"
                dataKey="p50"
                stroke="#0B1957"
                strokeWidth={2.5}
                dot={false}
                name="Median (50th)"
              />
              <Line
                type="monotone"
                dataKey="p25"
                stroke="#D97706"
                strokeWidth={1.75}
                dot={false}
                name="25th Percentile"
              />
              <Line
                type="monotone"
                dataKey="p05"
                stroke="#C81E46"
                strokeWidth={1.75}
                dot={false}
                name="5th Percentile"
              />
            </ComposedChart>
          </ResponsiveContainer>
        </div>
      </div>
    </div>
  );
}
