import { useEffect, useRef } from "react";
import {
  AreaSeries,
  ColorType,
  createChart,
  type AreaData,
  type Time,
  type UTCTimestamp,
} from "lightweight-charts";

import type { EquityPointDTO } from "../api/types";

interface EquityDrawdownChartProps {
  equityCurve: EquityPointDTO[];
  title?: string;
}

function toUtcSeconds(tsNs: number): UTCTimestamp {
  return Math.floor(tsNs / 1e9) as UTCTimestamp;
}

export function EquityDrawdownChart({
  equityCurve,
  title = "Equity Curve & Underwater Drawdown",
}: EquityDrawdownChartProps) {
  const eqRef = useRef<HTMLDivElement | null>(null);
  const ddRef = useRef<HTMLDivElement | null>(null);

  useEffect(() => {
    const eqEl = eqRef.current;
    const ddEl = ddRef.current;
    if (!eqEl || !ddEl || equityCurve.length === 0) {
      return;
    }

    const eqChart = createChart(eqEl, {
      layout: {
        background: { type: ColorType.Solid, color: "#111827" },
        textColor: "#94A3B8",
      },
      grid: {
        vertLines: { color: "#1F2937" },
        horzLines: { color: "#1F2937" },
      },
      rightPriceScale: { borderColor: "#1F2937" },
      timeScale: { borderColor: "#1F2937", visible: false },
      width: eqEl.clientWidth,
      height: 220,
    });

    const ddChart = createChart(ddEl, {
      layout: {
        background: { type: ColorType.Solid, color: "#111827" },
        textColor: "#94A3B8",
      },
      grid: {
        vertLines: { color: "#1F2937" },
        horzLines: { color: "#1F2937" },
      },
      rightPriceScale: { borderColor: "#1F2937" },
      timeScale: { borderColor: "#1F2937", timeVisible: true },
      width: ddEl.clientWidth,
      height: 120,
    });

    const eqSeries = eqChart.addSeries(AreaSeries, {
      lineColor: "#10B981",
      topColor: "rgba(16, 185, 129, 0.28)",
      bottomColor: "rgba(16, 185, 129, 0.02)",
      lineWidth: 2,
    });

    const ddSeries = ddChart.addSeries(AreaSeries, {
      lineColor: "#F43F5E",
      topColor: "rgba(244, 63, 94, 0.02)",
      bottomColor: "rgba(244, 63, 94, 0.30)",
      lineWidth: 2,
    });

    const seen = new Set<number>();
    const eqData: AreaData<Time>[] = [];
    const ddData: AreaData<Time>[] = [];
    for (const pt of equityCurve) {
      const sec = toUtcSeconds(pt.timestamp);
      if (seen.has(sec)) {
        continue;
      }
      seen.add(sec);
      eqData.push({ time: sec, value: pt.equity });
      ddData.push({ time: sec, value: -(pt.drawdown * 100) });
    }

    eqSeries.setData(eqData);
    ddSeries.setData(ddData);
    eqChart.timeScale().fitContent();
    ddChart.timeScale().fitContent();

    let syncing = false;
    eqChart.timeScale().subscribeVisibleLogicalRangeChange((range) => {
      if (syncing || !range) return;
      syncing = true;
      ddChart.timeScale().setVisibleLogicalRange(range);
      syncing = false;
    });
    ddChart.timeScale().subscribeVisibleLogicalRangeChange((range) => {
      if (syncing || !range) return;
      syncing = true;
      eqChart.timeScale().setVisibleLogicalRange(range);
      syncing = false;
    });

    const observer = new ResizeObserver((entries) => {
      const width = entries[0]?.contentRect.width;
      if (width && width > 0) {
        eqChart.applyOptions({ width });
        ddChart.applyOptions({ width });
      }
    });
    observer.observe(eqEl);

    return () => {
      observer.disconnect();
      eqChart.remove();
      ddChart.remove();
    };
  }, [equityCurve]);

  return (
    <div className="rounded border border-slate-800 bg-[#111827] p-3">
      <div className="mb-2 flex items-center justify-between">
        <h3 className="text-xs font-semibold text-slate-200">{title}</h3>
        <span className="text-[11px] text-slate-400">
          Synchronized Equity ($) & Drawdown (%)
        </span>
      </div>
      <div ref={eqRef} className="h-[220px] w-full" />
      <div ref={ddRef} className="mt-1 h-[120px] w-full" />
    </div>
  );
}
