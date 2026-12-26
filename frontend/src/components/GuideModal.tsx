import { X } from "lucide-react";

interface GuideModalProps {
  open: boolean;
  onClose: () => void;
}

const GUIDE_ITEMS = [
  {
    title: "What is Backtesting?",
    body: "A backtest replays historical stock prices day by day to see how much money a trading rule would have made or lost — without risking real money.",
  },
  {
    title: "Zero-Lookahead Guarantee",
    body: "The simulator never cheats by peeking at future prices. Any buy or sell decision made at today's close only executes on tomorrow's opening price.",
  },
  {
    title: "Reading the Charts",
    body: "Green candles mean the price went up that day; red candles mean it went down. Arrows mark when a trade started (L = Buy/Long, S = Sell/Short), and dots mark when it closed.",
  },
  {
    title: "Key Metrics Explained",
    body: "Total Return is overall profit or loss. Sharpe Ratio measures return per unit of risk (above 1.0 is strong). Max Drawdown is the worst peak-to-bottom drop. Deflated Sharpe checks whether the result is real or just lucky.",
  },
  {
    title: "The 4 Strategies",
    body: "Dual EMA + ATR follows trends using fast vs. slow moving averages. Bollinger Z-Score buys extreme dips and sells extreme spikes. Donchian Breakout buys new highs / sells new lows. Statistical Pairs trades the gap between two linked assets.",
  },
  {
    title: "Walk-Forward & Monte Carlo",
    body: "Walk-Forward trains on past data and tests on unseen future chunks to catch overfitting. Monte Carlo shuffles trade order 1,000 times to show best-case, typical, and worst-case paths.",
  },
  {
    title: "Live Paper Trading",
    body: "Streams free real-time Binance crypto candles (with a simulated fallback if blocked) and runs automated fake-money ($100,000) EMA crossover paper trades with zero risk.",
  },
];

export function GuideModal({ open, onClose }: GuideModalProps) {
  if (!open) {
    return null;
  }

  return (
    <div className="cb-drawer-backdrop" onClick={onClose}>
      <div
        className="cb-drawer cb-guide-drawer"
        onClick={(e) => e.stopPropagation()}
        role="dialog"
        aria-label="Beginner Guide"
      >
        <div className="cb-drawer-header">
          <h2 style={{ margin: 0, fontSize: 16, fontWeight: 700 }}>
            Quick Guide
          </h2>
          <button
            type="button"
            onClick={onClose}
            className="cb-btn-outline"
            style={{ padding: "4px 7px" }}
            aria-label="Close guide"
          >
            <X size={15} />
          </button>
        </div>

        <div className="cb-drawer-body">
          {GUIDE_ITEMS.map((item) => (
            <div key={item.title} className="cb-run-card">
              <h3 className="cb-step-title" style={{ color: "#fbcfe8" }}>
                {item.title}
              </h3>
              <p className="cb-step-desc">{item.body}</p>
            </div>
          ))}
        </div>
      </div>
    </div>
  );
}
