import { useState } from "react";

import { CandlestickChart } from "./components/CandlestickChart";
import { EquityDrawdownChart } from "./components/EquityDrawdownChart";
import { HeaderBar } from "./components/HeaderBar";
import { MonteCarloModal } from "./components/MonteCarloModal";
import { RiskMetricsGrid } from "./components/RiskMetricsGrid";
import { RunHistoryDrawer } from "./components/RunHistoryDrawer";
import { StrategyConfigSidebar } from "./components/StrategyConfigSidebar";
import { TradeBlotter } from "./components/TradeBlotter";
import { WalkForwardPanel } from "./components/WalkForwardPanel";
import { useBacktestWorkbench } from "./hooks/useBacktestWorkbench";

type TabId = "overview" | "walk-forward" | "monte-carlo" | "blotter";

const TABS: { id: TabId; label: string }[] = [
  { id: "overview", label: "Overview & Charts" },
  { id: "walk-forward", label: "Walk-Forward Analysis" },
  { id: "monte-carlo", label: "Monte Carlo" },
  { id: "blotter", label: "Trade Blotter" },
];

export default function App() {
  const wb = useBacktestWorkbench();
  const [activeTab, setActiveTab] = useState<TabId>("overview");
  const [historyOpen, setHistoryOpen] = useState(false);

  return (
    <div className="flex h-screen flex-col overflow-hidden bg-[#0B0F17] text-slate-100">
      <HeaderBar
        health={wb.health}
        backtest={wb.backtest}
        runCount={wb.runs.length}
        onToggleHistory={() => setHistoryOpen(true)}
      />

      <div className="flex min-h-0 flex-1">
        <StrategyConfigSidebar
          datasets={wb.datasets}
          config={wb.config}
          loading={wb.loading}
          wfLoading={wb.wfLoading}
          onChange={wb.setConfig}
          onRunBacktest={() => {
            setActiveTab("overview");
            void wb.runBacktest();
          }}
          onRunWalkForward={() => {
            setActiveTab("walk-forward");
            void wb.runWalkForward();
          }}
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

          <div className="mt-4 flex gap-1 border-b border-slate-800">
            {TABS.map((tab) => (
              <button
                key={tab.id}
                type="button"
                onClick={() => setActiveTab(tab.id)}
                className={`border-b-2 px-3 py-2 text-xs font-medium transition ${
                  activeTab === tab.id
                    ? "border-emerald-500 text-emerald-300"
                    : "border-transparent text-slate-400 hover:text-slate-200"
                }`}
              >
                {tab.label}
              </button>
            ))}
          </div>

          <div className="mt-4 space-y-4">
            {activeTab === "overview" && wb.backtest && (
              <>
                <CandlestickChart
                  bars={wb.bars}
                  trades={wb.backtest.trades}
                  symbolLabel={wb.config.dataset_id}
                />
                <EquityDrawdownChart equityCurve={wb.backtest.equity_curve} />
              </>
            )}

            {activeTab === "walk-forward" && (
              <WalkForwardPanel
                result={wb.walkForward}
                loading={wb.wfLoading}
                onRun={() => void wb.runWalkForward()}
              />
            )}

            {activeTab === "monte-carlo" && wb.backtest && (
              <MonteCarloModal
                monteCarlo={wb.backtest.monte_carlo}
                var95={wb.backtest.metrics.var_95}
              />
            )}

            {activeTab === "blotter" && wb.backtest && (
              <TradeBlotter trades={wb.backtest.trades} />
            )}
          </div>
        </main>
      </div>

      <RunHistoryDrawer
        open={historyOpen}
        runs={wb.runs}
        onClose={() => setHistoryOpen(false)}
        onReload={(id) => {
          setHistoryOpen(false);
          setActiveTab("overview");
          void wb.reloadRun(id);
        }}
        onDelete={(id) => void wb.deleteRun(id)}
      />
    </div>
  );
}
