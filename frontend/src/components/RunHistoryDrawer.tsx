import { RotateCcw, Trash2, X } from "lucide-react";

import type { RunSummaryDTO } from "../api/types";

interface RunHistoryDrawerProps {
  open: boolean;
  runs: RunSummaryDTO[];
  onClose: () => void;
  onReload: (runId: string) => void;
  onDelete: (runId: string) => void;
}

export function RunHistoryDrawer({
  open,
  runs,
  onClose,
  onReload,
  onDelete,
}: RunHistoryDrawerProps) {
  if (!open) {
    return null;
  }

  return (
    <div className="cb-drawer-backdrop" onClick={onClose}>
      <div className="cb-drawer" onClick={(e) => e.stopPropagation()}>
        <div className="cb-drawer-header">
          <h2 style={{ margin: 0, fontSize: 15, fontWeight: 700, letterSpacing: "0.04em" }}>
            SQLite Run History ({runs.length})
          </h2>
          <button
            type="button"
            onClick={onClose}
            className="cb-btn-outline"
            style={{ padding: "4px 7px" }}
            aria-label="Close run history"
          >
            <X size={15} />
          </button>
        </div>

        <div className="cb-drawer-body">
          {runs.length === 0 ? (
            <p style={{ textAlign: "center", padding: 32, color: "#64708f", fontSize: 13 }}>
              No persisted runs yet.
            </p>
          ) : (
            runs.map((run) => {
              const sharpe = run.metrics.sharpe ?? 0;
              const ret = run.metrics.total_return ?? 0;
              return (
                <div key={run.run_id} className="cb-run-card">
                  <div
                    style={{
                      display: "flex",
                      alignItems: "center",
                      justifyContent: "space-between",
                      gap: 8,
                    }}
                  >
                    <strong style={{ fontSize: 14, color: "#0f172a" }}>
                      {run.dataset_id} · {run.strategy.replaceAll("_", " ")}
                    </strong>
                    <span className="cb-risk-badge" style={{ background: "rgba(224,108,101,0.16)", color: "#be4f49" }}>
                      {run.run_type.toUpperCase()}
                    </span>
                  </div>
                  <div
                    className="tabular-nums"
                    style={{
                      display: "flex",
                      gap: 12,
                      marginTop: 6,
                      fontSize: 12,
                      color: "#3b4668",
                    }}
                  >
                    <span className={ret >= 0 ? "cb-text-profit" : "cb-text-loss"}>
                      Ret {(ret * 100).toFixed(2)}%
                    </span>
                    <span>Sharpe {sharpe.toFixed(2)}</span>
                    <span>{run.engine_execution_ms.toFixed(2)} ms</span>
                  </div>
                  <div
                    style={{
                      display: "flex",
                      justifyContent: "flex-end",
                      gap: 8,
                      marginTop: 10,
                    }}
                  >
                    {run.run_type === "backtest" && (
                      <button
                        type="button"
                        onClick={() => onReload(run.run_id)}
                        className="cb-btn-outline"
                      >
                        <RotateCcw size={12} />
                        <span>Reload</span>
                      </button>
                    )}
                    <button
                      type="button"
                      onClick={() => onDelete(run.run_id)}
                      className="cb-btn-danger"
                    >
                      <Trash2 size={12} />
                      <span>Delete</span>
                    </button>
                  </div>
                </div>
              );
            })
          )}
        </div>
      </div>
    </div>
  );
}
