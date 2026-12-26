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
    <header className="cb-header">
      <div className="cb-brand">
        <div className="cb-brand-badge">
          <Activity size={22} />
        </div>
        <div>
          <h1 className="cb-brand-title">ChronoBacktest</h1>
          <p className="cb-brand-subtitle">
            Zero-Lookahead C++20 Quantitative Research Workbench
          </p>
        </div>
      </div>

      <div className="cb-header-actions">
        {health && (
          <div className="cb-pill">
            <Cpu size={15} />
            <span>
              C++{health.cpp_standard} ({health.compiler}) · {health.hardware_threads} Threads
            </span>
          </div>
        )}

        {backtest && (
          <div className="cb-pill cb-pill-accent tabular-nums">
            <span>{backtest.engine_execution_ms.toFixed(2)} ms</span>
            {barsPerSec !== null && (
              <span>· {(barsPerSec / 1_000_000).toFixed(2)}M bars/sec</span>
            )}
          </div>
        )}

        <button type="button" onClick={onToggleHistory} className="cb-header-btn">
          <History size={16} />
          <span>Run History</span>
          <span className="cb-count-badge tabular-nums">{runCount}</span>
        </button>
      </div>
    </header>
  );
}
