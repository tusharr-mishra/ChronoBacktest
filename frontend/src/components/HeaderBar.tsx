import { Activity, HelpCircle, History, LogIn, LogOut } from "lucide-react";

import type { UserDTO } from "../api/types";

interface HeaderBarProps {
  runCount: number;
  user: UserDTO | null;
  onToggleHistory: () => void;
  onOpenGuide: () => void;
  onGoHome: () => void;
  onOpenAuth: () => void;
  onLogout: () => void;
}

export function HeaderBar({
  runCount,
  user,
  onToggleHistory,
  onOpenGuide,
  onGoHome,
  onOpenAuth,
  onLogout,
}: HeaderBarProps) {
  return (
    <header className="cb-header">
      <button
        type="button"
        onClick={onGoHome}
        className="cb-brand"
        style={{ background: "none", border: "none", padding: 0, cursor: "pointer" }}
        aria-label="Go to Overview"
      >
        <div className="cb-brand-badge">
          <Activity size={20} />
        </div>
        <h1 className="cb-brand-title">ChronoBacktest</h1>
      </button>

      <div className="cb-header-actions">
        <button type="button" onClick={onOpenGuide} className="cb-btn-outline">
          <HelpCircle size={15} />
          <span>Guide</span>
        </button>

        {user ? (
          <>
            <span className="cb-pill">{user.email}</span>
            <button type="button" onClick={onToggleHistory} className="cb-header-btn">
              <History size={16} />
              <span>Runs</span>
              <span className="cb-count-badge tabular-nums">{runCount}</span>
            </button>
            <button type="button" onClick={onLogout} className="cb-btn-outline">
              <LogOut size={15} />
              <span>Sign Out</span>
            </button>
          </>
        ) : (
          <button type="button" onClick={onOpenAuth} className="cb-header-btn">
            <LogIn size={16} />
            <span>Sign In</span>
          </button>
        )}
      </div>
    </header>
  );
}
