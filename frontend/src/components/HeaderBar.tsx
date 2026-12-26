import { Activity, Cpu, History } from "lucide-react";

import type { BacktestResponse, HealthResponse } from "../api/types";

interface HeaderBarProps {
  health: HealthResponse | null;
  backtest: BacktestResponse | null;
  runCount: number;
  onToggleHistory: () => void;
}

export function HeaderBar({
  health,
  backtest,
  runCount,
  onToggleHistory,
}: HeaderBarProps) {
  const barsPerSec =
    backtest && backtest.engine_execution_ms > 0
      ? Math.round(backtest.bar_count / (backtest.engine_execution_ms / 1000))
      : null;

  return (
    <header className="flex h-14 items-center justify-between border-b border-slate-800 bg-[#0D131F] px-4">
      <div className="flex items-center gap-3">
        <div className="flex h-8 w-8 items-center justify-center rounded border border-emerald-500/40 bg-emerald-500/10 text-emerald-400">
          <Activity className="h-4 w-4" />
        </div>
        <div>
          <h1 className="text-sm font-semibold tracking-tight text-slate-100">
            ChronoBacktest
          </h1>
          <p className="text-[11px] text-slate-400">
            Zero-Lookahead C++20 Research Workbench
          </p>
        </div>
      </div>

      <div className="flex items-center gap-3">
        {health && (
          <div className="hidden items-center gap-2 rounded border border-slate-800 bg-[#111827] px-2.5 py-1 text-[11px] text-slate-300 sm:flex">
            <Cpu className="h-3.5 w-3.5 text-cyan-400" />
            <span>
              C++{health.cpp_standard} ({health.compiler}) · {health.hardware_threads}T
            </span>
          </div>
        )}

        {backtest && (
          <div className="flex items-center gap-2 rounded border border-emerald-500/30 bg-emerald-500/10 px-2.5 py-1 text-[11px] text-emerald-300 tabular-nums">
            <span>{backtest.engine_execution_ms.toFixed(2)} ms</span>
            {barsPerSec !== null && (
              <span className="text-emerald-400/80">
                ({(barsPerSec / 1_000_000).toFixed(2)}M bars/s)
              </span>
            )}
          </div>
        )}

        <button
          type="button"
          onClick={onToggleHistory}
          className="flex items-center gap-1.5 rounded border border-slate-700 bg-[#111827] px-3 py-1.5 text-xs font-medium text-slate-200 transition hover:border-slate-500 hover:bg-slate-800"
        >
          <History className="h-3.5 w-3.5 text-slate-400" />
          <span>Runs</span>
          <span className="rounded bg-slate-800 px-1.5 py-0.5 text-[10px] text-slate-300 tabular-nums">
            {runCount}
          </span>
        </button>
      </div>
    </header>
  );
}
