import { useEffect, useRef } from "react";
import {
  CandlestickSeries,
  ColorType,
  HistogramSeries,
  createChart,
  createSeriesMarkers,
  type CandlestickData,
  type HistogramData,
  type SeriesMarker,
  type Time,
  type UTCTimestamp,
} from "lightweight-charts";

import type { BarDTO, TradeDTO } from "../api/types";

interface CandlestickChartProps {
  bars: BarDTO[];
  trades: TradeDTO[];
  symbolLabel: string;
}

function toUtcSeconds(tsNs: number): UTCTimestamp {
  return Math.floor(tsNs / 1e9) as UTCTimestamp;
}

export function CandlestickChart({
  bars,
  trades,
  symbolLabel,
}: CandlestickChartProps) {
  const containerRef = useRef<HTMLDivElement | null>(null);

  useEffect(() => {
    const container = containerRef.current;
    if (!container || bars.length === 0) {
      return;
    }

    const chart = createChart(container, {
      layout: {
        background: { type: ColorType.Solid, color: "#111827" },
        textColor: "#94A3B8",
      },
      grid: {
        vertLines: { color: "#1F2937" },
        horzLines: { color: "#1F2937" },
      },
      crosshair: {
        vertLine: { color: "#475569" },
        horzLine: { color: "#475569" },
      },
      rightPriceScale: { borderColor: "#1F2937" },
      timeScale: { borderColor: "#1F2937", timeVisible: true },
      width: container.clientWidth,
      height: 360,
    });

    const candleSeries = chart.addSeries(CandlestickSeries, {
      upColor: "#10B981",
      downColor: "#F43F5E",
      borderVisible: false,
      wickUpColor: "#10B981",
      wickDownColor: "#F43F5E",
    });

    const volumeSeries = chart.addSeries(HistogramSeries, {
      priceFormat: { type: "volume" },
      priceScaleId: "",
    });
    volumeSeries.priceScale().applyOptions({
      scaleMargins: { top: 0.8, bottom: 0 },
    });

    // Enforce strictly ascending unique UTCTimestamp seconds for lightweight-charts v5.
    const seen = new Set<number>();
    const candles: CandlestickData<Time>[] = [];
    const volumes: HistogramData<Time>[] = [];

    for (const bar of bars) {
      const sec = toUtcSeconds(bar.timestamp);
      if (seen.has(sec)) {
        continue;
      }
      seen.add(sec);
      candles.push({
        time: sec,
        open: bar.open,
        high: bar.high,
        low: bar.low,
        close: bar.close,
      });
      volumes.push({
        time: sec,
        value: bar.volume,
        color: bar.close >= bar.open ? "rgba(16,185,129,0.28)" : "rgba(244,63,94,0.28)",
      });
    }

    candleSeries.setData(candles);
    volumeSeries.setData(volumes);

    const markers: SeriesMarker<Time>[] = [];
    for (const t of trades) {
      const entrySec = toUtcSeconds(t.entry_time);
      if (seen.has(entrySec)) {
        markers.push({
          time: entrySec,
          position: t.side === "BUY" ? "belowBar" : "aboveBar",
          color: t.side === "BUY" ? "#10B981" : "#F43F5E",
          shape: t.side === "BUY" ? "arrowUp" : "arrowDown",
          text: t.side === "BUY" ? "L" : "S",
        });
      }
      const exitSec = toUtcSeconds(t.exit_time);
      if (seen.has(exitSec)) {
        markers.push({
          time: exitSec,
          position: t.side === "BUY" ? "aboveBar" : "belowBar",
          color: t.pnl >= 0 ? "#22D3EE" : "#F59E0B",
          shape: "circle",
          text: t.pnl >= 0 ? "+" : "-",
        });
      }
    }
    markers.sort((a, b) => Number(a.time) - Number(b.time));
    createSeriesMarkers(candleSeries, markers);

    chart.timeScale().fitContent();

    const observer = new ResizeObserver((entries) => {
      const width = entries[0]?.contentRect.width;
      if (width && width > 0) {
        chart.applyOptions({ width });
      }
    });
    observer.observe(container);

    return () => {
      observer.disconnect();
      chart.remove();
    };
  }, [bars, trades]);

  return (
    <div className="rounded border border-slate-800 bg-[#111827] p-3">
      <div className="mb-2 flex items-center justify-between">
        <h3 className="text-xs font-semibold text-slate-200">
          {symbolLabel} Price Action & Trade Markers
        </h3>
        <span className="text-[11px] text-slate-400 tabular-nums">
          {bars.length.toLocaleString()} bars · {trades.length} round-trips
        </span>
      </div>
      <div ref={containerRef} className="h-[360px] w-full" />
    </div>
  );
}
