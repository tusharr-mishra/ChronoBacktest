import { useState } from "react";

import { HeaderBar } from "./components/HeaderBar";
import { RiskMetricsGrid } from "./components/RiskMetricsGrid";
import { StrategyConfigSidebar } from "./components/StrategyConfigSidebar";
import { useBacktestWorkbench } from "./hooks/useBacktestWorkbench";

export default function App() {
  const wb = useBacktestWorkbench();
  const [historyOpen, setHistoryOpen] = useState(false);

  return (
    <div className="flex h-screen flex-col overflow-hidden bg-[#0B0F17] text-slate-100">
      <HeaderBar
        health={wb.health}
        backtest={wb.backtest}
        runCount={wb.runs.length}
        onToggleHistory={() => setHistoryOpen((prev) => !prev)}
      />

      <div className="flex min-h-0 flex-1">
        <StrategyConfigSidebar
          datasets={wb.datasets}
          config={wb.config}
          loading={wb.loading}
          wfLoading={wb.wfLoading}
          onChange={wb.setConfig}
          onRunBacktest={() => void wb.runBacktest()}
          onRunWalkForward={() => void wb.runWalkForward()}
        />

        <main className="flex-1 overflow-y-auto p-4">
          {wb.error && (
            <div className="mb-4 flex items-center justify-between rounded border border-rose-500/40 bg-rose-500/10 px-3 py-2 text-xs text-rose-200">
              <span>{wb.error}</span>
              <button
                type="button"
                onClick={() => wb.setError(null)}
                className="text-rose-300 hover:text-white"
              >
                Dismiss
              </button>
            </div>
          )}

          <RiskMetricsGrid backtest={wb.backtest} loading={wb.loading} />

          <div className="mt-4 rounded border border-slate-800 bg-[#111827] p-6 text-center text-xs text-slate-400">
            Interactive charts, Walk-Forward analysis, Monte Carlo fan, and Trade Blotter load here
            in Milestone 10. {historyOpen ? `(${wb.runs.length} saved runs available)` : ""}
          </div>
        </main>
      </div>
    </div>
  );
}
