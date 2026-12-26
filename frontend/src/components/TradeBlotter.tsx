import { Download } from "lucide-react";
import { useMemo, useState } from "react";

import type { TradeDTO } from "../api/types";

interface TradeBlotterProps {
  trades: TradeDTO[];
}

type SortKey = "exit_time" | "pnl" | "quantity" | "fees";

function fmtDate(tsNs: number): string {
  return new Date(tsNs / 1e6).toISOString().slice(0, 10);
}

export function TradeBlotter({ trades }: TradeBlotterProps) {
  const [query, setQuery] = useState("");
  const [sortKey, setSortKey] = useState<SortKey>("exit_time");
  const [desc, setDesc] = useState(true);
  const [page, setPage] = useState(0);
  const pageSize = 15;

  const filtered = useMemo(() => {
    const q = query.trim().toLowerCase();
    const list = trades.filter((t) => {
      if (!q) return true;
      return (
        t.side.toLowerCase().includes(q) ||
        fmtDate(t.entry_time).includes(q) ||
        fmtDate(t.exit_time).includes(q)
      );
    });
    return [...list].sort((a, b) => {
      const diff = a[sortKey] - b[sortKey];
      return desc ? -diff : diff;
    });
  }, [trades, query, sortKey, desc]);

  const totalPages = Math.max(1, Math.ceil(filtered.length / pageSize));
  const safePage = Math.min(page, totalPages - 1);
  const slice = filtered.slice(safePage * pageSize, (safePage + 1) * pageSize);

  const handleSort = (key: SortKey) => {
    if (key === sortKey) {
      setDesc((d) => !d);
    } else {
      setSortKey(key);
      setDesc(true);
    }
  };

  const exportCsv = () => {
    const header = "side,entry_date,exit_date,entry_price,exit_price,quantity,pnl,fees\n";
    const rows = filtered
      .map(
        (t) =>
          `${t.side},${fmtDate(t.entry_time)},${fmtDate(t.exit_time)},${t.entry_price.toFixed(4)},${t.exit_price.toFixed(4)},${t.quantity.toFixed(4)},${t.pnl.toFixed(4)},${t.fees.toFixed(4)}`,
      )
      .join("\n");
    const blob = new Blob([header + rows], { type: "text/csv;charset=utf-8" });
    const url = URL.createObjectURL(blob);
    const a = document.createElement("a");
    a.href = url;
    a.download = "chrono_trades.csv";
    a.click();
    URL.revokeObjectURL(url);
  };

  return (
    <div className="cb-panel">
      <div className="cb-toolbar">
        <input
          type="text"
          className="cb-input cb-input-light"
          style={{ maxWidth: 320 }}
          value={query}
          onChange={(e) => {
            setQuery(e.target.value);
            setPage(0);
          }}
          placeholder="Filter by BUY/SELL or YYYY-MM-DD..."
        />
        <button type="button" onClick={exportCsv} className="cb-btn-outline">
          <Download size={14} />
          <span>Export CSV</span>
        </button>
      </div>

      <div className="cb-table-wrap">
        <table className="cb-table">
          <thead>
            <tr>
              <th>Side</th>
              <th>Entry Date</th>
              <th style={{ cursor: "pointer" }} onClick={() => handleSort("exit_time")}>
                Exit Date {sortKey === "exit_time" ? (desc ? "↓" : "↑") : ""}
              </th>
              <th className="right">Entry Price</th>
              <th className="right">Exit Price</th>
              <th
                className="right"
                style={{ cursor: "pointer" }}
                onClick={() => handleSort("quantity")}
              >
                Qty {sortKey === "quantity" ? (desc ? "↓" : "↑") : ""}
              </th>
              <th
                className="right"
                style={{ cursor: "pointer" }}
                onClick={() => handleSort("pnl")}
              >
                Net PnL {sortKey === "pnl" ? (desc ? "↓" : "↑") : ""}
              </th>
              <th
                className="right"
                style={{ cursor: "pointer" }}
                onClick={() => handleSort("fees")}
              >
                Fees {sortKey === "fees" ? (desc ? "↓" : "↑") : ""}
              </th>
            </tr>
          </thead>
          <tbody className="tabular-nums">
            {slice.length === 0 ? (
              <tr>
                <td colSpan={8} style={{ textAlign: "center", padding: 32, color: "#64708f" }}>
                  No trades match the current filter.
                </td>
              </tr>
            ) : (
              slice.map((t, idx) => (
                <tr key={`${t.exit_time}-${idx}`}>
                  <td>
                    <span
                      className={`cb-side-badge ${
                        t.side === "BUY" ? "cb-side-buy" : "cb-side-sell"
                      }`}
                    >
                      {t.side}
                    </span>
                  </td>
                  <td>{fmtDate(t.entry_time)}</td>
                  <td>{fmtDate(t.exit_time)}</td>
                  <td className="right">${t.entry_price.toFixed(2)}</td>
                  <td className="right">${t.exit_price.toFixed(2)}</td>
                  <td className="right">{t.quantity.toFixed(2)}</td>
                  <td
                    className={`right ${t.pnl >= 0 ? "cb-text-profit" : "cb-text-loss"}`}
                  >
                    <strong>
                      {t.pnl >= 0 ? "+" : ""}${t.pnl.toFixed(2)}
                    </strong>
                  </td>
                  <td className="right">${t.fees.toFixed(2)}</td>
                </tr>
              ))
            )}
          </tbody>
        </table>
      </div>

      <div className="cb-pagination">
        <span>
          Showing {slice.length} of {filtered.length} closed trades
        </span>
        <div style={{ display: "flex", alignItems: "center", gap: 8 }}>
          <button
            type="button"
            className="cb-btn-outline"
            disabled={safePage === 0}
            onClick={() => setPage((p) => Math.max(0, p - 1))}
          >
            Prev
          </button>
          <span className="tabular-nums">
            Page {safePage + 1} of {totalPages}
          </span>
          <button
            type="button"
            className="cb-btn-outline"
            disabled={safePage >= totalPages - 1}
            onClick={() => setPage((p) => Math.min(totalPages - 1, p + 1))}
          >
            Next
          </button>
        </div>
      </div>
    </div>
  );
}
