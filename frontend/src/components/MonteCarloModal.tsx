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
import { InfoTip } from "./InfoTip";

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
            Monte Carlo Confidence Fan{" "}
            <InfoTip text="Shuffles your past trades 1,000 times to show optimistic (top), typical (middle), and pessimistic (bottom) outcomes." />
          </h3>
        </div>

        <div style={{ height: 340, width: "100%" }}>
          <ResponsiveContainer width="100%" height="100%">
            <ComposedChart data={data}>
              <CartesianGrid stroke="#1F202B" strokeDasharray="3 3" />
              <XAxis dataKey="step" stroke="#E5E7EB" fontSize={12} />
              <YAxis
                stroke="#E5E7EB"
                fontSize={12}
                tickFormatter={(v: number) => `$${(v / 1000).toFixed(0)}k`}
              />
              <Tooltip
                contentStyle={{
                  backgroundColor: "#0D0D12",
                  border: "1px solid #EC4899",
                  color: "#FDF2F8",
                  fontFamily: '"Times New Roman", Times, serif',
                }}
              />
              <Area
                type="monotone"
                dataKey="p95"
                stroke="#22D3EE"
                fill="rgba(34,211,238,0.12)"
                name="95th Percentile"
              />
              <Area
                type="monotone"
                dataKey="p75"
                stroke="#10B981"
                fill="rgba(16,185,129,0.14)"
                name="75th Percentile"
              />
              <Line
                type="monotone"
                dataKey="p50"
                stroke="#E5E7EB"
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
