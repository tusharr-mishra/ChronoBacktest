import {
  Bar,
  BarChart,
  CartesianGrid,
  Legend,
  ReferenceLine,
  ResponsiveContainer,
  Tooltip,
  XAxis,
  YAxis,
} from "recharts";

import type { WalkForwardResponse } from "../api/types";
import { EquityDrawdownChart } from "./EquityDrawdownChart";

interface WalkForwardPanelProps {
  result: WalkForwardResponse | null;
  loading: boolean;
  onRun: () => void;
}

export function WalkForwardPanel({
  result,
  loading,
  onRun,
}: WalkForwardPanelProps) {
  if (loading) {
    return (
      <div className="rounded border border-slate-800 bg-[#111827] p-8 text-center text-xs text-slate-400">
        Running parallel C++20 walk-forward grid search across CPU threads...
      </div>
    );
  }

  if (!result) {
    return (
      <div className="flex flex-col items-center justify-center gap-3 rounded border border-dashed border-slate-700 bg-[#111827] p-10 text-center">
        <p className="text-xs text-slate-400">
          Run a rolling Out-of-Sample walk-forward sweep to measure IS-vs-OOS Sharpe decay and
          trial-adjusted Deflated Sharpe Ratio.
        </p>
        <button
          type="button"
          onClick={onRun}
          className="rounded border border-cyan-500/40 bg-cyan-500/10 px-4 py-1.5 text-xs font-semibold text-cyan-300 hover:bg-cyan-500/20"
        >
          Run Walk-Forward Analysis
        </button>
      </div>
    );
  }

  const chartData = result.folds.map((f) => ({
    fold: `F${f.fold_index + 1}`,
    "IS Sharpe": Number(f.is_sharpe.toFixed(2)),
    "OOS Sharpe": Number(f.oos_sharpe.toFixed(2)),
  }));

  return (
    <div className="space-y-4">
      <div className="grid grid-cols-2 gap-3 lg:grid-cols-4">
        <StatBox
          label="Walk-Forward Efficiency"
          value={`${(result.walk_forward_efficiency * 100).toFixed(1)}%`}
        />
        <StatBox
          label="Mean Sharpe Decay"
          value={result.mean_sharpe_decay.toFixed(2)}
        />
        <StatBox
          label="Trials Tested (M)"
          value={result.trials_tested.toLocaleString()}
        />
        <StatBox
          label="Trial-Adjusted DSR"
          value={`${result.dsr.dsr.toFixed(3)} (${result.dsr.overfit_risk})`}
        />
      </div>

      <EquityDrawdownChart
        equityCurve={result.stitched_oos_equity}
        title="Stitched Out-of-Sample Equity & Drawdown"
      />

      <div className="rounded border border-slate-800 bg-[#111827] p-3">
        <h3 className="mb-2 text-xs font-semibold text-slate-200">
          In-Sample vs Out-of-Sample Sharpe Decay
        </h3>
        <div className="h-[240px] w-full">
          <ResponsiveContainer width="100%" height="100%">
            <BarChart data={chartData}>
              <CartesianGrid stroke="#1F2937" strokeDasharray="3 3" />
              <XAxis dataKey="fold" stroke="#94A3B8" fontSize={11} />
              <YAxis stroke="#94A3B8" fontSize={11} />
              <Tooltip
                contentStyle={{
                  backgroundColor: "#0D131F",
                  border: "1px solid #334155",
                  fontSize: "12px",
                }}
              />
              <Legend wrapperStyle={{ fontSize: "11px" }} />
              <ReferenceLine y={0} stroke="#475569" />
              <Bar dataKey="IS Sharpe" fill="#22D3EE" radius={[2, 2, 0, 0]} />
              <Bar dataKey="OOS Sharpe" fill="#10B981" radius={[2, 2, 0, 0]} />
            </BarChart>
          </ResponsiveContainer>
        </div>
      </div>

      <div className="overflow-x-auto rounded border border-slate-800 bg-[#111827]">
        <table className="w-full text-left text-xs">
          <thead className="border-b border-slate-800 bg-[#0D131F] text-[11px] text-slate-400">
            <tr>
              <th className="px-3 py-2">Fold</th>
              <th className="px-3 py-2">Train Bars</th>
              <th className="px-3 py-2">Test Bars</th>
              <th className="px-3 py-2">Optimal Params</th>
              <th className="px-3 py-2 text-right">IS Sharpe</th>
              <th className="px-3 py-2 text-right">OOS Sharpe</th>
              <th className="px-3 py-2 text-right">Decay</th>
              <th className="px-3 py-2 text-right">OOS Ret</th>
            </tr>
          </thead>
          <tbody className="divide-y divide-slate-800/70 tabular-nums">
            {result.folds.map((f) => {
              const paramSummary =
                result.strategy === "dual_ema_atr"
                  ? `fast=${f.best_params.fast_period}, slow=${f.best_params.slow_period}`
                  : `win=${f.best_params.window}, z=${f.best_params.entry_z}`;
              return (
                <tr key={f.fold_index} className="hover:bg-slate-800/30">
                  <td className="px-3 py-2 font-medium text-slate-200">
                    F{f.fold_index + 1}
                  </td>
                  <td className="px-3 py-2 text-slate-400">
                    {f.is_start}..{f.is_end}
                  </td>
                  <td className="px-3 py-2 text-slate-400">
                    {f.oos_start}..{f.oos_end}
                  </td>
                  <td className="px-3 py-2 text-slate-300">{paramSummary}</td>
                  <td className="px-3 py-2 text-right text-cyan-300">
                    {f.is_sharpe.toFixed(2)}
                  </td>
                  <td
                    className={`px-3 py-2 text-right ${
                      f.oos_sharpe >= 0 ? "text-emerald-400" : "text-rose-400"
                    }`}
                  >
                    {f.oos_sharpe.toFixed(2)}
                  </td>
                  <td className="px-3 py-2 text-right text-amber-300">
                    {f.sharpe_decay.toFixed(2)}
                  </td>
                  <td
                    className={`px-3 py-2 text-right ${
                      f.oos_return >= 0 ? "text-emerald-400" : "text-rose-400"
                    }`}
                  >
                    {(f.oos_return * 100).toFixed(2)}%
                  </td>
                </tr>
              );
            })}
          </tbody>
        </table>
      </div>
    </div>
  );
}

function StatBox({ label, value }: { label: string; value: string }) {
  return (
    <div className="rounded border border-slate-800 bg-[#111827] p-3">
      <div className="text-[11px] text-slate-400">{label}</div>
      <div className="mt-1 text-base font-semibold text-slate-100 tabular-nums">
        {value}
      </div>
    </div>
  );
}
