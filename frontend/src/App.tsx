import { useState } from "react";

import { AuthModal } from "./components/AuthModal";
import { BackendPipelineCard } from "./components/BackendPipelineCard";
import { CandlestickChart } from "./components/CandlestickChart";
import { EquityDrawdownChart } from "./components/EquityDrawdownChart";
import { GuideModal } from "./components/GuideModal";
import { HeaderBar } from "./components/HeaderBar";
import { LivePaperTradingPanel } from "./components/LivePaperTradingPanel";
import { MonteCarloModal } from "./components/MonteCarloModal";
import { RiskMetricsGrid } from "./components/RiskMetricsGrid";
import { RunHistoryDrawer } from "./components/RunHistoryDrawer";
import { StrategyConfigSidebar } from "./components/StrategyConfigSidebar";
import { TradeBlotter } from "./components/TradeBlotter";
import { WalkForwardPanel } from "./components/WalkForwardPanel";
import { useBacktestWorkbench } from "./hooks/useBacktestWorkbench";

type TabId = "overview" | "analytics" | "walk-forward" | "monte-carlo" | "trades" | "live";

const TABS: { id: TabId; label: string }[] = [
  { id: "overview", label: "Overview" },
  { id: "analytics", label: "Analytics" },
  { id: "walk-forward", label: "Walk-Forward" },
  { id: "monte-carlo", label: "Monte Carlo" },
  { id: "trades", label: "Trades" },
  { id: "live", label: "Live Paper" },
];

export default function App() {
  const wb = useBacktestWorkbench();
  const [activeTab, setActiveTab] = useState<TabId>("overview");
  const [historyOpen, setHistoryOpen] = useState(false);
  const [guideOpen, setGuideOpen] = useState(false);
  const [authOpen, setAuthOpen] = useState(false);

  return (
    <div className="cb-app">
      <HeaderBar
        runCount={wb.runs.length}
        user={wb.user}
        onToggleHistory={() => setHistoryOpen(true)}
        onOpenGuide={() => setGuideOpen(true)}
        onOpenAuth={() => setAuthOpen(true)}
        onLogout={wb.logout}
        onGoHome={() => {
          setActiveTab("overview");
          window.scrollTo({ top: 0, behavior: "smooth" });
        }}
      />

      <div className="cb-body">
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

        <main className="cb-main">
          <nav className="cb-nav" aria-label="Primary navigation">
            {TABS.map((tab) => (
              <button
                key={tab.id}
                type="button"
                onClick={() => setActiveTab(tab.id)}
                className={`cb-tab ${activeTab === tab.id ? "cb-tab-active" : ""}`}
              >
                {tab.label}
              </button>
            ))}
          </nav>

          {wb.error && (
            <div className="cb-error-banner">
              <span>{wb.error}</span>
              <button
                type="button"
                onClick={() => wb.setError(null)}
                className="cb-btn-danger"
              >
                Dismiss
              </button>
            </div>
          )}

          {activeTab === "overview" && (
            <div className="cb-stack">
              <RiskMetricsGrid backtest={wb.backtest} loading={wb.loading} compact />
              {wb.backtest && (
                <>
                  <EquityDrawdownChart equityCurve={wb.backtest.equity_curve} />
                  <CandlestickChart
                    bars={wb.bars}
                    trades={wb.backtest.trades}
                    symbolLabel={wb.config.dataset_id}
                  />
                </>
              )}
            </div>
          )}

          {activeTab === "analytics" && (
            <div className="cb-stack">
              <RiskMetricsGrid backtest={wb.backtest} loading={wb.loading} />
              <BackendPipelineCard backtest={wb.backtest} />
            </div>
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

          {activeTab === "trades" && wb.backtest && (
            <TradeBlotter trades={wb.backtest.trades} />
          )}

          {activeTab === "live" && <LivePaperTradingPanel />}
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

      <GuideModal open={guideOpen} onClose={() => setGuideOpen(false)} />

      <AuthModal
        open={authOpen}
        onClose={() => setAuthOpen(false)}
        onAuthenticated={wb.handleAuthenticated}
      />
    </div>
  );
}
