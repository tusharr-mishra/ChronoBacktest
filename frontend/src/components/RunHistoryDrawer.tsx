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
    <div className="fixed inset-0 z-50 flex justify-end bg-black/50">
      <div className="flex h-full w-96 flex-col border-l border-slate-800 bg-[#0D131F] shadow-2xl">
        <div className="flex items-center justify-between border-b border-slate-800 px-4 py-3">
          <h2 className="text-xs font-semibold tracking-wider text-slate-200 uppercase">
            SQLite Run History ({runs.length})
          </h2>
          <button
            type="button"
            onClick={onClose}
            className="rounded p-1 text-slate-400 hover:bg-slate-800 hover:text-white"
          >
            <X className="h-4 w-4" />
          </button>
        </div>

        <div className="flex-1 space-y-2 overflow-y-auto p-3">
          {runs.length === 0 ? (
            <p className="py-8 text-center text-xs text-slate-500">
              No persisted runs yet.
            </p>
          ) : (
            runs.map((run) => {
              const sharpe = run.metrics.sharpe ?? 0;
              const ret = run.metrics.total_return ?? 0;
              return (
                <div
                  key={run.run_id}
                  className="rounded border border-slate-800 bg-[#111827] p-3"
                >
                  <div className="flex items-center justify-between">
                    <span className="text-xs font-semibold text-slate-100">
                      {run.dataset_id} · {run.strategy}
                    </span>
                    <span className="rounded bg-slate-800 px-1.5 py-0.5 text-[10px] text-slate-300 uppercase">
                      {run.run_type}
                    </span>
                  </div>
                  <div className="mt-1.5 flex items-center gap-3 text-[11px] text-slate-400 tabular-nums">
                    <span className={ret >= 0 ? "text-emerald-400" : "text-rose-400"}>
                      Ret {(ret * 100).toFixed(2)}%
                    </span>
                    <span>Sharpe {sharpe.toFixed(2)}</span>
                    <span className="text-cyan-400">
                      {run.engine_execution_ms.toFixed(2)} ms
                    </span>
                  </div>
                  <div className="mt-2 flex items-center justify-end gap-2">
                    {run.run_type === "backtest" && (
                      <button
                        type="button"
                        onClick={() => onReload(run.run_id)}
                        className="flex items-center gap-1 rounded border border-slate-700 px-2 py-1 text-[11px] text-slate-200 hover:bg-slate-800"
                      >
                        <RotateCcw className="h-3 w-3" />
                        <span>Reload</span>
                      </button>
                    )}
                    <button
                      type="button"
                      onClick={() => onDelete(run.run_id)}
                      className="flex items-center gap-1 rounded border border-rose-500/30 px-2 py-1 text-[11px] text-rose-300 hover:bg-rose-500/10"
                    >
                      <Trash2 className="h-3 w-3" />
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
