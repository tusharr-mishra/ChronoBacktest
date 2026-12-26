import { useEffect, useRef, useState } from "react";
import {
  CandlestickSeries,
  ColorType,
  createChart,
  createSeriesMarkers,
  type CandlestickData,
  type ISeriesApi,
  type ISeriesMarkersPluginApi,
  type SeriesMarker,
  type Time,
  type UTCTimestamp,
} from "lightweight-charts";
import { Pause, Play, RotateCcw } from "lucide-react";

import { InfoTip } from "./InfoTip";

type LiveSymbol = "BTCUSDT" | "ETHUSDT" | "SOLUSDT";
type LiveInterval = "1m" | "5m";
type LiveStatus = "idle" | "connecting" | "live" | "simulated";

interface LiveFill {
  time: number;
  side: "BUY" | "SELL";
  price: number;
  qty: number;
  pnl: number | null;
}

const SYMBOLS: LiveSymbol[] = ["BTCUSDT", "ETHUSDT", "SOLUSDT"];
const INTERVALS: LiveInterval[] = ["1m", "5m"];
const STARTING_CASH = 100_000;

function seedBasePrice(symbol: LiveSymbol): number {
  if (symbol === "BTCUSDT") return 95_000;
  if (symbol === "ETHUSDT") return 3_400;
  return 210;
}

export function LivePaperTradingPanel() {
  const [symbol, setSymbol] = useState<LiveSymbol>("BTCUSDT");
  const [interval, setIntervalVal] = useState<LiveInterval>("1m");
  const [running, setRunning] = useState(true);
  const [status, setStatus] = useState<LiveStatus>("connecting");
  const [lastPrice, setLastPrice] = useState<number>(0);
  const [cash, setCash] = useState<number>(STARTING_CASH);
  const [posQty, setPosQty] = useState<number>(0);
  const [entryPrice, setEntryPrice] = useState<number>(0);
  const [fills, setFills] = useState<LiveFill[]>([]);
  const [resetTick, setResetTick] = useState(0);

  const containerRef = useRef<HTMLDivElement | null>(null);
  const seriesRef = useRef<ISeriesApi<"Candlestick", Time> | null>(null);
  const markerApiRef = useRef<ISeriesMarkersPluginApi<Time> | null>(null);
  const markersRef = useRef<SeriesMarker<Time>[]>([]);

  // Mutable trading state refs keep the WS callback allocation-free and race-safe.
  const cashRef = useRef(STARTING_CASH);
  const qtyRef = useRef(0);
  const entryRef = useRef(0);
  const closesRef = useRef<number[]>([]);
  const lastClosedTimeRef = useRef<number>(0);
  const prevBullRef = useRef<boolean | null>(null);

  const placeManualTrade = (side: "BUY" | "SELL") => {
    if (lastPrice <= 0) return;
    const nowSec = (lastClosedTimeRef.current > 0
      ? lastClosedTimeRef.current
      : Math.floor(Date.now() / 1000)) as UTCTimestamp;

    if (side === "BUY") {
      const tradeNotional = Math.min(cashRef.current * 0.25, STARTING_CASH * 0.25);
      if (tradeNotional <= 10) return;
      const buyQty = tradeNotional / lastPrice;
      const prevQty = qtyRef.current;
      const totalQty = prevQty + buyQty;
      const newEntry =
        prevQty > 0
          ? (prevQty * entryRef.current + buyQty * lastPrice) / totalQty
          : lastPrice;
      qtyRef.current = totalQty;
      entryRef.current = newEntry;
      setPosQty(totalQty);
      setEntryPrice(newEntry);
      setFills((prev) => [
        { time: nowSec, side: "BUY", price: lastPrice, qty: buyQty, pnl: null },
        ...prev.slice(0, 29),
      ]);
      markersRef.current = [
        ...markersRef.current,
        { time: nowSec, position: "belowBar", color: "#10B981", shape: "arrowUp", text: "BUY" },
      ];
      markerApiRef.current?.setMarkers(markersRef.current);
    } else if (qtyRef.current > 0) {
      const sellQty = qtyRef.current;
      const realized = sellQty * (lastPrice - entryRef.current);
      cashRef.current += realized;
      qtyRef.current = 0;
      entryRef.current = 0;
      setCash(cashRef.current);
      setPosQty(0);
      setEntryPrice(0);
      setFills((prev) => [
        { time: nowSec, side: "SELL", price: lastPrice, qty: sellQty, pnl: realized },
        ...prev.slice(0, 29),
      ]);
      markersRef.current = [
        ...markersRef.current,
        { time: nowSec, position: "aboveBar", color: "#F43F5E", shape: "arrowDown", text: "SELL" },
      ];
      markerApiRef.current?.setMarkers(markersRef.current);
    }
  };

  const handleReset = () => {
    cashRef.current = STARTING_CASH;
    qtyRef.current = 0;
    entryRef.current = 0;
    closesRef.current = [];
    lastClosedTimeRef.current = 0;
    prevBullRef.current = null;
    markersRef.current = [];
    setCash(STARTING_CASH);
    setPosQty(0);
    setEntryPrice(0);
    setFills([]);
    setResetTick((t) => t + 1);
  };

  useEffect(() => {
    const container = containerRef.current;
    if (!container) return;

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
      rightPriceScale: { borderColor: "#2A2130" },
      timeScale: { borderColor: "#2A2130", timeVisible: true, secondsVisible: true },
      width: container.clientWidth,
      height: 360,
    });

    const series = chart.addSeries(CandlestickSeries, {
      upColor: "#10B981",
      downColor: "#E11D48",
      borderVisible: false,
      wickUpColor: "#0D8A5E",
      wickDownColor: "#C81E46",
    });

    const markerApi = createSeriesMarkers(series, []);
    seriesRef.current = series;
    markerApiRef.current = markerApi;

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
      seriesRef.current = null;
      markerApiRef.current = null;
    };
  }, []);

  useEffect(() => {
    if (!running) {
      setStatus("idle");
      return;
    }

    let disposed = false;
    let ws: WebSocket | null = null;
    let simTimer: number | null = null;

    const evaluateCloseSignal = (close: number, timeSec: UTCTimestamp) => {
      const hist = closesRef.current;
      hist.push(close);
      if (hist.length > 60) {
        hist.shift();
      }
      if (hist.length < 15) return;

      const fastSlice = hist.slice(-5);
      const slowSlice = hist.slice(-15);
      const fast = fastSlice.reduce((a, b) => a + b, 0) / fastSlice.length;
      const slow = slowSlice.reduce((a, b) => a + b, 0) / slowSlice.length;
      const bullish = fast > slow;

      if (prevBullRef.current === null) {
        prevBullRef.current = bullish;
        return;
      }
      if (bullish === prevBullRef.current) return;
      prevBullRef.current = bullish;

      const currentQty = qtyRef.current;
      const tradeNotional = Math.min(cashRef.current * 0.25, STARTING_CASH * 0.25);

      if (bullish && currentQty <= 0 && tradeNotional > 10) {
        const buyQty = tradeNotional / close;
        let realized: number | null = null;
        if (currentQty < 0) {
          realized = Math.abs(currentQty) * (entryRef.current - close);
          cashRef.current += realized;
        }
        qtyRef.current = buyQty;
        entryRef.current = close;
        setCash(cashRef.current);
        setPosQty(buyQty);
        setEntryPrice(close);
        setFills((prev) => [
          { time: timeSec, side: "BUY", price: close, qty: buyQty, pnl: realized },
          ...prev.slice(0, 29),
        ]);
        markersRef.current = [
          ...markersRef.current,
          {
            time: timeSec,
            position: "belowBar",
            color: "#10B981",
            shape: "arrowUp",
            text: "BUY",
          },
        ];
        markerApiRef.current?.setMarkers(markersRef.current);
      } else if (!bullish && currentQty > 0) {
        const realized = currentQty * (close - entryRef.current);
        cashRef.current += realized;
        qtyRef.current = 0;
        entryRef.current = 0;
        setCash(cashRef.current);
        setPosQty(0);
        setEntryPrice(0);
        setFills((prev) => [
          { time: timeSec, side: "SELL", price: close, qty: currentQty, pnl: realized },
          ...prev.slice(0, 29),
        ]);
        markersRef.current = [
          ...markersRef.current,
          {
            time: timeSec,
            position: "aboveBar",
            color: "#F43F5E",
            shape: "arrowDown",
            text: "SELL",
          },
        ];
        markerApiRef.current?.setMarkers(markersRef.current);
      }
    };

    const startSimulatedFeed = () => {
      if (disposed || simTimer !== null) return;
      setStatus("simulated");
      const base = seedBasePrice(symbol);
      const nowSec = Math.floor(Date.now() / 1000);
      const candles: CandlestickData<Time>[] = [];
      let p = base;
      closesRef.current = [];
      for (let i = 80; i >= 1; i--) {
        const t = (nowSec - i * 60) as UTCTimestamp;
        const op = p;
        const cl = Math.max(1, op * (1 + (Math.random() - 0.495) * 0.006));
        const hi = Math.max(op, cl) * (1 + Math.random() * 0.003);
        const lo = Math.min(op, cl) * (1 - Math.random() * 0.003);
        candles.push({ time: t, open: op, high: hi, low: lo, close: cl });
        closesRef.current.push(cl);
        p = cl;
      }
      seriesRef.current?.setData(candles);
      setLastPrice(p);
      let simTime = nowSec;
      simTimer = window.setInterval(() => {
        if (disposed) return;
        simTime += 60;
        const t = simTime as UTCTimestamp;
        const op = p;
        const cl = Math.max(1, op * (1 + (Math.random() - 0.495) * 0.008));
        const hi = Math.max(op, cl) * (1 + Math.random() * 0.003);
        const lo = Math.min(op, cl) * (1 - Math.random() * 0.003);
        p = cl;
        seriesRef.current?.update({ time: t, open: op, high: hi, low: lo, close: cl });
        setLastPrice(cl);
        evaluateCloseSignal(cl, t);
      }, 1500);
    };

    async function connectBinance() {
      setStatus("connecting");
      try {
        const restUrl = `https://api.binance.com/api/v3/klines?symbol=${symbol}&interval=${interval}&limit=100`;
        const resp = await fetch(restUrl);
        if (!resp.ok) throw new Error(`HTTP ${resp.status}`);
        const raw = (await resp.json()) as Array<[number, string, string, string, string]>;
        if (disposed) return;

        const candles: CandlestickData<Time>[] = raw.map((row) => ({
          time: Math.floor(row[0] / 1000) as UTCTimestamp,
          open: Number(row[1]),
          high: Number(row[2]),
          low: Number(row[3]),
          close: Number(row[4]),
        }));
        closesRef.current = candles.map((c) => c.close);
        seriesRef.current?.setData(candles);
        if (candles.length > 0) {
          setLastPrice(candles[candles.length - 1].close);
          lastClosedTimeRef.current = Number(candles[candles.length - 1].time);
        }

        const wsUrl = `wss://stream.binance.com:9443/ws/${symbol.toLowerCase()}@kline_${interval}`;
        ws = new WebSocket(wsUrl);
        ws.onopen = () => {
          if (!disposed) setStatus("live");
        };
        ws.onmessage = (evt: MessageEvent<string>) => {
          if (disposed) return;
          const msg = JSON.parse(evt.data) as {
            k?: { t: number; o: string; h: string; l: string; c: string; x: boolean };
          };
          if (!msg.k) return;
          const t = Math.floor(msg.k.t / 1000) as UTCTimestamp;
          const cl = Number(msg.k.c);
          seriesRef.current?.update({
            time: t,
            open: Number(msg.k.o),
            high: Number(msg.k.h),
            low: Number(msg.k.l),
            close: cl,
          });
          setLastPrice(cl);
          if (msg.k.x && Number(t) > lastClosedTimeRef.current) {
            lastClosedTimeRef.current = Number(t);
            evaluateCloseSignal(cl, t);
          }
        };
        ws.onerror = () => {
          ws?.close();
          startSimulatedFeed();
        };
      } catch {
        startSimulatedFeed();
      }
    }

    void connectBinance();

    return () => {
      disposed = true;
      ws?.close();
      if (simTimer !== null) {
        window.clearInterval(simTimer);
      }
    };
  }, [symbol, interval, running, resetTick]);

  const unrealized = posQty > 0 && lastPrice > 0 ? posQty * (lastPrice - entryPrice) : 0;
  const equity = cash + unrealized;
  const statusLabel =
    status === "live"
      ? "LIVE · BINANCE"
      : status === "simulated"
        ? "SIMULATED LIVE"
        : status === "connecting"
          ? "CONNECTING..."
          : "PAUSED";

  return (
    <div className="cb-stack">
      <div className="cb-panel">
        <div className="cb-toolbar" style={{ marginBottom: 0 }}>
          <div style={{ display: "flex", flexWrap: "wrap", alignItems: "center", gap: 10 }}>
            <select
              className="cb-select"
              style={{ width: 130 }}
              value={symbol}
              onChange={(e) => {
                setSymbol(e.target.value as LiveSymbol);
                handleReset();
              }}
            >
              {SYMBOLS.map((s) => (
                <option key={s} value={s}>
                  {s}
                </option>
              ))}
            </select>

            <select
              className="cb-select"
              style={{ width: 90 }}
              value={interval}
              onChange={(e) => {
                setIntervalVal(e.target.value as LiveInterval);
                handleReset();
              }}
            >
              {INTERVALS.map((iv) => (
                <option key={iv} value={iv}>
                  {iv}
                </option>
              ))}
            </select>

            <span className="cb-pill cb-pill-coral tabular-nums">{statusLabel}</span>
          </div>

          <div style={{ display: "flex", flexWrap: "wrap", alignItems: "center", gap: 10 }}>
            <button
              type="button"
              className="cb-btn-outline"
              style={{ borderColor: "#10b981", color: "#6ee7b7" }}
              disabled={lastPrice <= 0}
              onClick={() => placeManualTrade("BUY")}
            >
              <span>Buy (Paper)</span>
            </button>
            <button
              type="button"
              className="cb-btn-outline"
              style={{ borderColor: "#f43f5e", color: "#fda4af" }}
              disabled={posQty <= 0 || lastPrice <= 0}
              onClick={() => placeManualTrade("SELL")}
            >
              <span>Sell (Close)</span>
            </button>
            <button
              type="button"
              className="cb-btn-outline"
              onClick={() => setRunning((r) => !r)}
            >
              {running ? <Pause size={14} /> : <Play size={14} />}
              <span>{running ? "Pause" : "Resume"}</span>
            </button>
            <button type="button" className="cb-btn-outline" onClick={handleReset}>
              <RotateCcw size={14} />
              <span>Reset</span>
            </button>
          </div>
        </div>
      </div>

      <div className="cb-kpi-grid">
        <div className="cb-kpi-card cb-kpi-card-hero">
          <div className="cb-kpi-top">
            <span className="cb-kpi-label">Live Price</span>
            <InfoTip text="Current streaming market price from Binance public WebSocket (or simulated fallback)." />
          </div>
          <div className="cb-kpi-value tabular-nums">
            ${lastPrice.toLocaleString(undefined, { maximumFractionDigits: 2 })}
          </div>
          <div className="cb-kpi-sub">{symbol}</div>
        </div>

        <div className="cb-kpi-card">
          <div className="cb-kpi-top">
            <span className="cb-kpi-label">Paper Equity</span>
            <InfoTip text="Your pretend $100,000 balance plus open profit/loss. Zero real money is used." />
          </div>
          <div className="cb-kpi-value tabular-nums">
            ${equity.toLocaleString(undefined, { maximumFractionDigits: 2 })}
          </div>
          <div className="cb-kpi-sub tabular-nums">
            Cash ${cash.toLocaleString(undefined, { maximumFractionDigits: 2 })}
          </div>
        </div>

        <div className="cb-kpi-card">
          <div className="cb-kpi-label">Position</div>
          <div className="cb-kpi-value tabular-nums">
            {posQty > 0 ? "LONG" : "FLAT"}
          </div>
          <div className="cb-kpi-sub tabular-nums">
            {posQty > 0 ? `${posQty.toFixed(4)} units` : "Waiting for signal"}
          </div>
        </div>

        <div className="cb-kpi-card">
          <div className="cb-kpi-label">Open P&amp;L</div>
          <div
            className={`cb-kpi-value tabular-nums ${
              unrealized >= 0 ? "cb-text-profit" : "cb-text-loss"
            }`}
          >
            {unrealized >= 0 ? "+" : ""}${unrealized.toFixed(2)}
          </div>
          <div className="cb-kpi-sub tabular-nums">{fills.length} live fills</div>
        </div>
      </div>

      <div className="cb-panel">
        <div className="cb-panel-header">
          <h3 className="cb-panel-title">
            {symbol} Live Stream{" "}
            <InfoTip text="Streams free real-time candles and auto-simulates EMA(5/15) crossover paper trades when a candle closes." />
          </h3>
        </div>
        <div ref={containerRef} style={{ height: 360, width: "100%" }} />
      </div>

      <div className="cb-panel">
        <div className="cb-panel-header">
          <h3 className="cb-panel-title">Live Paper Trade Log</h3>
        </div>
        <div className="cb-table-wrap">
          <table className="cb-table">
            <thead>
              <tr>
                <th>Time</th>
                <th>Side</th>
                <th className="right">Price</th>
                <th className="right">Quantity</th>
                <th className="right">Realized P&amp;L</th>
              </tr>
            </thead>
            <tbody className="tabular-nums">
              {fills.length === 0 ? (
                <tr>
                  <td colSpan={5} style={{ textAlign: "center", padding: 28, color: "#b098a8" }}>
                    Watching live candles for the next EMA crossover signal...
                  </td>
                </tr>
              ) : (
                fills.map((f, idx) => (
                  <tr key={`${f.time}-${idx}`}>
                    <td>{new Date(f.time * 1000).toLocaleTimeString()}</td>
                    <td>
                      <span
                        className={`cb-side-badge ${
                          f.side === "BUY" ? "cb-side-buy" : "cb-side-sell"
                        }`}
                      >
                        {f.side}
                      </span>
                    </td>
                    <td className="right">${f.price.toFixed(2)}</td>
                    <td className="right">{f.qty.toFixed(5)}</td>
                    <td
                      className={`right ${
                        f.pnl === null ? "" : f.pnl >= 0 ? "cb-text-profit" : "cb-text-loss"
                      }`}
                    >
                      {f.pnl === null ? "—" : `${f.pnl >= 0 ? "+" : ""}$${f.pnl.toFixed(2)}`}
                    </td>
                  </tr>
                ))
              )}
            </tbody>
          </table>
        </div>
      </div>
    </div>
  );
}
