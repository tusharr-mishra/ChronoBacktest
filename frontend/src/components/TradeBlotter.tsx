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
    <div className="rounded border border-slate-800 bg-[#111827]">
      <div className="flex flex-wrap items-center justify-between gap-2 border-b border-slate-800 px-3 py-2.5">
        <input
          type="text"
          value={query}
          onChange={(e) => {
            setQuery(e.target.value);
            setPage(0);
          }}
          placeholder="Filter by side or YYYY-MM-DD..."
          className="w-64 rounded border border-slate-700 bg-[#0D131F] px-2.5 py-1 text-xs text-slate-100 placeholder:text-slate-500 focus:border-cyan-500 focus:outline-none"
        />
        <button
          type="button"
          onClick={exportCsv}
          className="flex items-center gap-1.5 rounded border border-slate-700 bg-[#0D131F] px-2.5 py-1 text-xs text-slate-200 hover:bg-slate-800"
        >
          <Download className="h-3.5 w-3.5" />
          <span>Export CSV</span>
        </button>
      </div>

      <div className="overflow-x-auto">
        <table className="w-full text-left text-xs">
          <thead className="border-b border-slate-800 bg-[#0D131F] text-[11px] text-slate-400">
            <tr>
              <th className="px-3 py-2">Side</th>
              <th className="px-3 py-2">Entry Date</th>
              <th
                className="cursor-pointer px-3 py-2 hover:text-slate-200"
                onClick={() => handleSort("exit_time")}
              >
                Exit Date {sortKey === "exit_time" ? (desc ? "↓" : "↑") : ""}
              </th>
              <th className="px-3 py-2 text-right">Entry $</th>
              <th className="px-3 py-2 text-right">Exit $</th>
              <th
                className="cursor-pointer px-3 py-2 text-right hover:text-slate-200"
                onClick={() => handleSort("quantity")}
              >
                Qty {sortKey === "quantity" ? (desc ? "↓" : "↑") : ""}
              </th>
              <th
                className="cursor-pointer px-3 py-2 text-right hover:text-slate-200"
                onClick={() => handleSort("pnl")}
              >
                Net PnL {sortKey === "pnl" ? (desc ? "↓" : "↑") : ""}
              </th>
              <th
                className="cursor-pointer px-3 py-2 text-right hover:text-slate-200"
                onClick={() => handleSort("fees")}
              >
                Fees {sortKey === "fees" ? (desc ? "↓" : "↑") : ""}
              </th>
            </tr>
          </thead>
          <tbody className="divide-y divide-slate-800/70 tabular-nums">
            {slice.length === 0 ? (
              <tr>
                <td colSpan={8} className="px-3 py-8 text-center text-slate-500">
                  No trades match the current filter.
                </td>
              </tr>
            ) : (
              slice.map((t, idx) => (
                <tr key={`${t.exit_time}-${idx}`} className="hover:bg-slate-800/30">
                  <td className="px-3 py-2">
                    <span
                      className={`rounded px-1.5 py-0.5 text-[10px] font-semibold ${
                        t.side === "BUY"
                          ? "bg-emerald-500/15 text-emerald-300"
                          : "bg-rose-500/15 text-rose-300"
                      }`}
                    >
                      {t.side}
                    </span>
                  </td>
                  <td className="px-3 py-2 text-slate-400">{fmtDate(t.entry_time)}</td>
                  <td className="px-3 py-2 text-slate-300">{fmtDate(t.exit_time)}</td>
                  <td className="px-3 py-2 text-right text-slate-200">
                    {t.entry_price.toFixed(2)}
                  </td>
                  <td className="px-3 py-2 text-right text-slate-200">
                    {t.exit_price.toFixed(2)}
                  </td>
                  <td className="px-3 py-2 text-right text-slate-300">
                    {t.quantity.toFixed(2)}
                  </td>
                  <td
                    className={`px-3 py-2 text-right font-medium ${
                      t.pnl >= 0 ? "text-emerald-400" : "text-rose-400"
                    }`}
                  >
                    {t.pnl >= 0 ? "+" : ""}${t.pnl.toFixed(2)}
                  </td>
                  <td className="px-3 py-2 text-right text-slate-400">
                    ${t.fees.toFixed(2)}
                  </td>
                </tr>
              ))
            )}
          </tbody>
        </table>
      </div>

      <div className="flex items-center justify-between border-t border-slate-800 px-3 py-2 text-[11px] text-slate-400">
        <span>
          Showing {slice.length} of {filtered.length} trades
        </span>
        <div className="flex items-center gap-2">
          <button
            type="button"
            disabled={safePage === 0}
            onClick={() => setPage((p) => Math.max(0, p - 1))}
            className="rounded border border-slate-700 px-2 py-0.5 hover:bg-slate-800 disabled:opacity-40"
          >
            Prev
          </button>
          <span className="tabular-nums">
            {safePage + 1} / {totalPages}
          </span>
          <button
            type="button"
            disabled={safePage >= totalPages - 1}
            onClick={() => setPage((p) => Math.min(totalPages - 1, p + 1))}
            className="rounded border border-slate-700 px-2 py-0.5 hover:bg-slate-800 disabled:opacity-40"
          >
            Next
          </button>
        </div>
      </div>
    </div>
  );
}
