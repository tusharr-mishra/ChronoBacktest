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
import { InfoTip } from "./InfoTip";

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
      <div className="cb-empty-panel">
        <p className="cb-panel-meta">
          Running parallel C++20 walk-forward grid search across CPU threads...
        </p>
      </div>
    );
  }

  if (!result) {
    return (
      <div className="cb-empty-panel">
        <p style={{ margin: 0, maxWidth: 520, color: "#e2d4dc", fontSize: 14 }}>
          Run a rolling Out-of-Sample walk-forward sweep to measure In-Sample vs. Out-of-Sample
          Sharpe decay and trial-adjusted Deflated Sharpe Ratio.
        </p>
        <button
          type="button"
          onClick={onRun}
          className="cb-btn-secondary"
          style={{ width: "auto", padding: "10px 22px" }}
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
    <div className="cb-stack">
      <div className="cb-kpi-grid">
        <div className="cb-kpi-card">
          <div className="cb-kpi-label">Walk-Forward Efficiency</div>
          <div className="cb-kpi-value tabular-nums">
            {(result.walk_forward_efficiency * 100).toFixed(1)}%
          </div>
          <div className="cb-kpi-sub">Mean OOS return / Mean IS return</div>
        </div>
        <div className="cb-kpi-card">
          <div className="cb-kpi-label">Mean Sharpe Decay</div>
          <div className="cb-kpi-value tabular-nums cb-text-warn">
            {result.mean_sharpe_decay.toFixed(2)}
          </div>
          <div className="cb-kpi-sub">Lower decay indicates stronger robustness</div>
        </div>
        <div className="cb-kpi-card">
          <div className="cb-kpi-label">Trials Tested (M)</div>
          <div className="cb-kpi-value tabular-nums">
            {result.trials_tested.toLocaleString()}
          </div>
          <div className="cb-kpi-sub">{result.folds.length} non-overlapping folds</div>
        </div>
        <div className="cb-kpi-card">
          <div className="cb-kpi-label">Trial-Adjusted DSR</div>
          <div className="cb-kpi-value tabular-nums">
            {result.dsr.dsr.toFixed(3)}
          </div>
          <div className="cb-kpi-sub">Overfit Risk: {result.dsr.overfit_risk}</div>
        </div>
      </div>

      <EquityDrawdownChart
        equityCurve={result.stitched_oos_equity}
        title="Stitched Out-of-Sample Equity & Drawdown"
      />

      <div className="cb-panel">
        <div className="cb-panel-header">
          <h3 className="cb-panel-title">
            In-Sample vs. Out-of-Sample Sharpe{" "}
            <InfoTip text="Compares training performance (blue) against unseen future data (green). Similar bars indicate less overfitting." />
          </h3>
        </div>
        <div style={{ height: 260, width: "100%" }}>
          <ResponsiveContainer width="100%" height="100%">
            <BarChart data={chartData}>
              <CartesianGrid stroke="#1F202B" strokeDasharray="3 3" />
              <XAxis dataKey="fold" stroke="#E5E7EB" fontSize={12} />
              <YAxis stroke="#E5E7EB" fontSize={12} />
              <Tooltip
                contentStyle={{
                  backgroundColor: "#0D0D12",
                  border: "1px solid #EC4899",
                  color: "#FDF2F8",
                  fontFamily: '"Times New Roman", Times, serif',
                }}
              />
              <Legend wrapperStyle={{ fontSize: "12px", color: "#E5E7EB" }} />
              <ReferenceLine y={0} stroke="#6B7280" />
              <Bar dataKey="IS Sharpe" fill="#3B82F6" radius={[4, 4, 0, 0]} />
              <Bar dataKey="OOS Sharpe" fill="#10B981" radius={[4, 4, 0, 0]} />
            </BarChart>
          </ResponsiveContainer>
        </div>
      </div>

      <div className="cb-panel">
        <div className="cb-panel-header">
          <h3 className="cb-panel-title">Per-Fold Optimization Ledger</h3>
          <span className="cb-panel-meta">{result.folds.length} folds</span>
        </div>
        <div className="cb-table-wrap">
          <table className="cb-table">
            <thead>
              <tr>
                <th>Fold</th>
                <th>Train Bars</th>
                <th>Test Bars</th>
                <th>Optimal Params</th>
                <th className="right">IS Sharpe</th>
                <th className="right">OOS Sharpe</th>
                <th className="right">Decay</th>
                <th className="right">OOS Return</th>
              </tr>
            </thead>
            <tbody className="tabular-nums">
              {result.folds.map((f) => {
                const paramSummary =
                  result.strategy === "dual_ema_atr"
                    ? `fast=${f.best_params.fast_period}, slow=${f.best_params.slow_period}`
                    : `win=${f.best_params.window}, z=${f.best_params.entry_z}`;
                return (
                  <tr key={f.fold_index}>
                    <td>
                      <strong>F{f.fold_index + 1}</strong>
                    </td>
                    <td>
                      {f.is_start}..{f.is_end}
                    </td>
                    <td>
                      {f.oos_start}..{f.oos_end}
                    </td>
                    <td>{paramSummary}</td>
                    <td className="right">{f.is_sharpe.toFixed(2)}</td>
                    <td
                      className={`right ${
                        f.oos_sharpe >= 0 ? "cb-text-profit" : "cb-text-loss"
                      }`}
                    >
                      {f.oos_sharpe.toFixed(2)}
                    </td>
                    <td className="right cb-text-warn">{f.sharpe_decay.toFixed(2)}</td>
                    <td
                      className={`right ${
                        f.oos_return >= 0 ? "cb-text-profit" : "cb-text-loss"
                      }`}
                    >
                      <strong>{(f.oos_return * 100).toFixed(2)}%</strong>
                    </td>
                  </tr>
                );
              })}
            </tbody>
          </table>
        </div>
      </div>
    </div>
  );
}
