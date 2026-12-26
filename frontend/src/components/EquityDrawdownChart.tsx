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
import { InfoTip } from "./InfoTip";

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
        background: { type: ColorType.Solid, color: "#0D0D12" },
        textColor: "#E5E7EB",
        fontFamily: '"Times New Roman", Times, Georgia, serif',
        fontSize: 13,
      },
      grid: {
        vertLines: { color: "#1F202B" },
        horzLines: { color: "#1F202B" },
      },
      rightPriceScale: { borderColor: "#2A2130" },
      timeScale: { borderColor: "#2A2130", visible: false },
      width: eqEl.clientWidth,
      height: 220,
    });

    const ddChart = createChart(ddEl, {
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
      rightPriceScale: { borderColor: "#2A2130" },
      timeScale: { borderColor: "#2A2130", timeVisible: true },
      width: ddEl.clientWidth,
      height: 120,
    });

    const eqSeries = eqChart.addSeries(AreaSeries, {
      lineColor: "#0D8A5E",
      topColor: "rgba(16, 185, 129, 0.30)",
      bottomColor: "rgba(16, 185, 129, 0.03)",
      lineWidth: 2,
    });

    const ddSeries = ddChart.addSeries(AreaSeries, {
      lineColor: "#C81E46",
      topColor: "rgba(225, 29, 72, 0.03)",
      bottomColor: "rgba(225, 29, 72, 0.28)",
      lineWidth: 2,
    });

    const seen = new Set<number>();
    const eqData: AreaData<Time>[] = [];
    const ddData: AreaData<Time>[] = [];
    for (const pt of equityCurve) {
      const sec = toUtcSeconds(pt.timestamp);
      if (seen.has(sec)) continue;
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
        eqChart.timeScale().fitContent();
        ddChart.timeScale().fitContent();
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
    <div className="cb-panel">
      <div className="cb-panel-header">
        <h3 className="cb-panel-title">
          {title}{" "}
          <InfoTip text="Green line tracks total account value over time. Red area below shows how far it dipped below its highest point." />
        </h3>
      </div>
      <div ref={eqRef} style={{ height: 220, width: "100%" }} />
      <div ref={ddRef} style={{ height: 120, width: "100%", marginTop: 6 }} />
    </div>
  );
}
