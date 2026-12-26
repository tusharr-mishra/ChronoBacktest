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
    <div className="space-y-4">
      <div className="grid grid-cols-2 gap-3 lg:grid-cols-4">
        <TailCard
          label="Simulations"
          value={monteCarlo.n_simulations.toLocaleString()}
        />
        <TailCard
          label="Prob. DD > 20%"
          value={`${(monteCarlo.prob_dd_gt_20 * 100).toFixed(1)}%`}
          accent={monteCarlo.prob_dd_gt_20 > 0.25 ? "rose" : "emerald"}
        />
        <TailCard
          label="VaR (95% / bar)"
          value={`${(var95 * 100).toFixed(2)}%`}
          accent="amber"
        />
        <TailCard
          label="Terminal 95% CI"
          value={`$${Math.round(monteCarlo.terminal_equity_ci_95[0]).toLocaleString()} – $${Math.round(monteCarlo.terminal_equity_ci_95[1]).toLocaleString()}`}
        />
      </div>

      <div className="rounded border border-slate-800 bg-[#111827] p-3">
        <div className="mb-2 flex items-center justify-between">
          <h3 className="text-xs font-semibold text-slate-200">
            Bootstrap Equity Confidence Fan (5th / 25th / 50th / 75th / 95th Percentiles)
          </h3>
          <span className="text-[11px] text-slate-400 tabular-nums">
            Max DD 95% CI: {(monteCarlo.max_drawdown_ci_95[0] * 100).toFixed(1)}% –{" "}
            {(monteCarlo.max_drawdown_ci_95[1] * 100).toFixed(1)}%
          </span>
        </div>

        <div className="h-[340px] w-full">
          <ResponsiveContainer width="100%" height="100%">
            <ComposedChart data={data}>
              <CartesianGrid stroke="#1F2937" strokeDasharray="3 3" />
              <XAxis dataKey="step" stroke="#94A3B8" fontSize={11} />
              <YAxis
                stroke="#94A3B8"
                fontSize={11}
                tickFormatter={(v: number) => `$${(v / 1000).toFixed(0)}k`}
              />
              <Tooltip
                contentStyle={{
                  backgroundColor: "#0D131F",
                  border: "1px solid #334155",
                  fontSize: "12px",
                }}
              />
              <Area
                type="monotone"
                dataKey="p95"
                stroke="#22D3EE"
                fill="rgba(34,211,238,0.08)"
                name="95th Pct"
              />
              <Area
                type="monotone"
                dataKey="p75"
                stroke="#10B981"
                fill="rgba(16,185,129,0.12)"
                name="75th Pct"
              />
              <Line
                type="monotone"
                dataKey="p50"
                stroke="#E2E8F0"
                strokeWidth={2}
                dot={false}
                name="Median (50th)"
              />
              <Line
                type="monotone"
                dataKey="p25"
                stroke="#F59E0B"
                strokeWidth={1.5}
                dot={false}
                name="25th Pct"
              />
              <Line
                type="monotone"
                dataKey="p05"
                stroke="#F43F5E"
                strokeWidth={1.5}
                dot={false}
                name="5th Pct"
              />
            </ComposedChart>
          </ResponsiveContainer>
        </div>
      </div>
    </div>
  );
}

function TailCard({
  label,
  value,
  accent = "default",
}: {
  label: string;
  value: string;
  accent?: "default" | "emerald" | "rose" | "amber";
}) {
  const color =
    accent === "emerald"
      ? "text-emerald-400"
      : accent === "rose"
        ? "text-rose-400"
        : accent === "amber"
          ? "text-amber-300"
          : "text-slate-100";

  return (
    <div className="rounded border border-slate-800 bg-[#111827] p-3">
      <div className="text-[11px] text-slate-400">{label}</div>
      <div className={`mt-1 text-sm font-semibold tabular-nums ${color}`}>
        {value}
      </div>
    </div>
  );
}
