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
import { InfoTip } from "./InfoTip";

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
        background: { type: ColorType.Solid, color: "#0D0D12" },
        textColor: "#E5E7EB",
        fontFamily: '"Times New Roman", Times, Georgia, serif',
        fontSize: 13,
      },
      grid: {
        vertLines: { color: "#1F202B" },
        horzLines: { color: "#1F202B" },
      },
      crosshair: {
        vertLine: { color: "#9CA3AF" },
        horzLine: { color: "#9CA3AF" },
      },
      rightPriceScale: { borderColor: "#2A2130" },
      timeScale: { borderColor: "#2A2130", timeVisible: true },
      width: container.clientWidth,
      height: 360,
    });

    const candleSeries = chart.addSeries(CandlestickSeries, {
      upColor: "#10B981",
      downColor: "#E11D48",
      borderVisible: false,
      wickUpColor: "#0D8A5E",
      wickDownColor: "#C81E46",
    });

    const volumeSeries = chart.addSeries(HistogramSeries, {
      priceFormat: { type: "volume" },
      priceScaleId: "",
    });
    volumeSeries.priceScale().applyOptions({
      scaleMargins: { top: 0.8, bottom: 0 },
    });

    const seen = new Set<number>();
    const candles: CandlestickData<Time>[] = [];
    const volumes: HistogramData<Time>[] = [];

    for (const bar of bars) {
      const sec = toUtcSeconds(bar.timestamp);
      if (seen.has(sec)) continue;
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
        color:
          bar.close >= bar.open
            ? "rgba(16, 185, 129, 0.30)"
            : "rgba(225, 29, 72, 0.28)",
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
          color: t.side === "BUY" ? "#0D8A5E" : "#C81E46",
          shape: t.side === "BUY" ? "arrowUp" : "arrowDown",
          text: t.side === "BUY" ? "L" : "S",
        });
      }
      const exitSec = toUtcSeconds(t.exit_time);
      if (seen.has(exitSec)) {
        markers.push({
          time: exitSec,
          position: t.side === "BUY" ? "aboveBar" : "belowBar",
          color: t.pnl >= 0 ? "#0B1957" : "#D97706",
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
        chart.timeScale().fitContent();
      }
    });
    observer.observe(container);

    return () => {
      observer.disconnect();
      chart.remove();
    };
  }, [bars, trades]);

  return (
    <div className="cb-panel">
      <div className="cb-panel-header">
        <h3 className="cb-panel-title">
          {symbolLabel} Price Chart{" "}
          <InfoTip text="Green candles = price rose that day. Red = price fell. Arrows mark trade entries (L = Buy, S = Sell); dots mark exits." />
        </h3>
      </div>
      <div ref={containerRef} style={{ height: 360, width: "100%" }} />
    </div>
  );
}
