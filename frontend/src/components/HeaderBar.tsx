import { Activity, HelpCircle, History } from "lucide-react";

interface HeaderBarProps {
  runCount: number;
  onToggleHistory: () => void;
  onOpenGuide: () => void;
}

export function HeaderBar({
  runCount,
  onToggleHistory,
  onOpenGuide,
}: HeaderBarProps) {
  return (
    <header className="cb-header">
      <div className="cb-brand">
        <div className="cb-brand-badge">
          <Activity size={20} />
        </div>
        <h1 className="cb-brand-title">ChronoBacktest</h1>
      </div>

      <div className="cb-header-actions">
        <button type="button" onClick={onOpenGuide} className="cb-btn-outline">
          <HelpCircle size={15} />
          <span>Guide</span>
        </button>

        <button type="button" onClick={onToggleHistory} className="cb-header-btn">
          <History size={16} />
          <span>Runs</span>
          <span className="cb-count-badge tabular-nums">{runCount}</span>
        </button>
      </div>
    </header>
  );
}
