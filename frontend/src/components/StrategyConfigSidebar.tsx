import { GitCompare, Play, RefreshCw } from "lucide-react";

import type { BacktestRequest, DatasetResponse, StrategyName } from "../api/types";

interface StrategyConfigSidebarProps {
  datasets: DatasetResponse[];
  config: BacktestRequest;
  loading: boolean;
  wfLoading: boolean;
  onChange: (next: BacktestRequest) => void;
  onRunBacktest: () => void;
  onRunWalkForward: () => void;
}

const STRATEGIES: { value: StrategyName; label: string }[] = [
  { value: "dual_ema_atr", label: "Dual EMA + ATR" },
  { value: "bollinger_zscore", label: "Bollinger Z-Score" },
  { value: "donchian_breakout", label: "Donchian Breakout" },
  { value: "statistical_pairs", label: "Statistical Pairs (OLS)" },
];

export function StrategyConfigSidebar({
  datasets,
  config,
  loading,
  wfLoading,
  onChange,
  onRunBacktest,
  onRunWalkForward,
}: StrategyConfigSidebarProps) {
  const update = <K extends keyof BacktestRequest>(
    key: K,
    value: BacktestRequest[K],
  ) => {
    onChange({ ...config, [key]: value });
  };

  return (
    <aside className="flex w-72 shrink-0 flex-col gap-4 overflow-y-auto border-r border-slate-800 bg-[#0D131F] p-4">
      <section className="space-y-2.5">
        <h2 className="text-[11px] font-semibold tracking-wider text-slate-400 uppercase">
          Data & Strategy
        </h2>

        <label className="block space-y-1">
          <span className="text-xs text-slate-400">Primary Dataset</span>
          <select
            value={config.dataset_id}
            onChange={(e) => update("dataset_id", e.target.value)}
            className="w-full rounded border border-slate-700 bg-[#111827] px-2.5 py-1.5 text-xs text-slate-100 focus:border-cyan-500 focus:outline-none"
          >
            {datasets.map((d) => (
              <option key={d.id} value={d.id}>
                {d.symbol} ({d.timeframe}) · {d.bar_count.toLocaleString()} bars
              </option>
            ))}
          </select>
        </label>

        <label className="block space-y-1">
          <span className="text-xs text-slate-400">Strategy</span>
          <select
            value={config.strategy}
            onChange={(e) => update("strategy", e.target.value as StrategyName)}
            className="w-full rounded border border-slate-700 bg-[#111827] px-2.5 py-1.5 text-xs text-slate-100 focus:border-cyan-500 focus:outline-none"
          >
            {STRATEGIES.map((s) => (
              <option key={s.value} value={s.value}>
                {s.label}
              </option>
            ))}
          </select>
        </label>

        {config.strategy === "statistical_pairs" && (
          <label className="block space-y-1">
            <span className="text-xs text-slate-400">Pair Leg B</span>
            <select
              value={config.pair_dataset_id ?? ""}
              onChange={(e) => update("pair_dataset_id", e.target.value)}
              className="w-full rounded border border-slate-700 bg-[#111827] px-2.5 py-1.5 text-xs text-slate-100 focus:border-cyan-500 focus:outline-none"
            >
              {datasets.map((d) => (
                <option key={d.id} value={d.id}>
                  {d.symbol} ({d.timeframe})
                </option>
              ))}
            </select>
          </label>
        )}
      </section>

      <section className="space-y-2.5 border-t border-slate-800 pt-3">
        <h2 className="text-[11px] font-semibold tracking-wider text-slate-400 uppercase">
          Parameters
        </h2>

        {config.strategy === "dual_ema_atr" && (
          <div className="grid grid-cols-2 gap-2">
            <NumberField
              label="Fast EMA"
              value={config.fast_period}
              min={2}
              max={200}
              onChange={(v) => update("fast_period", v)}
            />
            <NumberField
              label="Slow EMA"
              value={config.slow_period}
              min={3}
              max={500}
              onChange={(v) => update("slow_period", v)}
            />
            <NumberField
              label="ATR Period"
              value={config.atr_period}
              min={2}
              max={100}
              onChange={(v) => update("atr_period", v)}
            />
            <NumberField
              label="ATR Mult"
              value={config.atr_multiplier}
              step={0.1}
              min={0.5}
              max={6}
              onChange={(v) => update("atr_multiplier", v)}
            />
          </div>
        )}

        {config.strategy !== "dual_ema_atr" && (
          <div className="grid grid-cols-2 gap-2">
            <NumberField
              label="Window"
              value={config.window}
              min={3}
              max={200}
              onChange={(v) => update("window", v)}
            />
            <NumberField
              label="Base Qty"
              value={config.base_quantity}
              min={1}
              max={10000}
              onChange={(v) => update("base_quantity", v)}
            />
            {(config.strategy === "bollinger_zscore" ||
              config.strategy === "statistical_pairs") && (
              <>
                <NumberField
                  label="Entry Z"
                  value={config.entry_z}
                  step={0.1}
                  min={0.5}
                  max={5}
                  onChange={(v) => update("entry_z", v)}
                />
                <NumberField
                  label="Exit Z"
                  value={config.exit_z}
                  step={0.05}
                  min={0}
                  max={3}
                  onChange={(v) => update("exit_z", v)}
                />
              </>
            )}
            {config.strategy === "donchian_breakout" && (
              <NumberField
                label="ATR Mult"
                value={config.atr_multiplier}
                step={0.1}
                min={0.5}
                max={6}
                onChange={(v) => update("atr_multiplier", v)}
              />
            )}
          </div>
        )}
      </section>

      <section className="space-y-2.5 border-t border-slate-800 pt-3">
        <h2 className="text-[11px] font-semibold tracking-wider text-slate-400 uppercase">
          Execution Friction
        </h2>
        <div className="grid grid-cols-2 gap-2">
          <NumberField
            label="Capital ($)"
            value={config.initial_capital}
            step={10000}
            min={1000}
            onChange={(v) => update("initial_capital", v)}
          />
          <NumberField
            label="Slippage (bps)"
            value={config.slippage_bps}
            step={0.5}
            min={0}
            onChange={(v) => update("slippage_bps", v)}
          />
          <NumberField
            label="Fee (bps)"
            value={config.fee_bps}
            step={0.5}
            min={0}
            onChange={(v) => update("fee_bps", v)}
          />
          <NumberField
            label="Impact η"
            value={config.impact_eta}
            step={0.05}
            min={0}
            onChange={(v) => update("impact_eta", v)}
          />
        </div>
      </section>

      <section className="space-y-2.5 border-t border-slate-800 pt-3">
        <h2 className="text-[11px] font-semibold tracking-wider text-slate-400 uppercase">
          Risk Controls
        </h2>
        <div className="grid grid-cols-2 gap-2">
          <NumberField
            label="Max Leverage"
            value={config.max_leverage}
            step={0.25}
            min={0.5}
            max={10}
            onChange={(v) => update("max_leverage", v)}
          />
          <NumberField
            label="Max DD Limit"
            value={config.max_drawdown_limit}
            step={0.05}
            min={0.05}
            max={1}
            onChange={(v) => update("max_drawdown_limit", v)}
          />
        </div>
        <label className="flex cursor-pointer items-center gap-2 text-xs text-slate-300">
          <input
            type="checkbox"
            checked={config.allow_shorting}
            onChange={(e) => update("allow_shorting", e.target.checked)}
            className="h-3.5 w-3.5 rounded border-slate-700 bg-[#111827] accent-emerald-500"
          />
          <span>Allow Short Selling</span>
        </label>
      </section>

      <div className="mt-auto space-y-2 border-t border-slate-800 pt-4">
        <button
          type="button"
          disabled={loading}
          onClick={onRunBacktest}
          className="flex w-full items-center justify-center gap-2 rounded bg-emerald-600 px-3 py-2 text-xs font-semibold text-white transition hover:bg-emerald-500 disabled:opacity-50"
        >
          {loading ? (
            <RefreshCw className="h-3.5 w-3.5 animate-spin" />
          ) : (
            <Play className="h-3.5 w-3.5" />
          )}
          <span>{loading ? "Simulating..." : "Run Backtest"}</span>
        </button>

        <button
          type="button"
          disabled={wfLoading || config.strategy === "statistical_pairs"}
          onClick={onRunWalkForward}
          className="flex w-full items-center justify-center gap-2 rounded border border-cyan-500/40 bg-cyan-500/10 px-3 py-2 text-xs font-semibold text-cyan-300 transition hover:bg-cyan-500/20 disabled:opacity-40"
        >
          {wfLoading ? (
            <RefreshCw className="h-3.5 w-3.5 animate-spin" />
          ) : (
            <GitCompare className="h-3.5 w-3.5" />
          )}
          <span>{wfLoading ? "Optimizing..." : "Run Walk-Forward"}</span>
        </button>
      </div>
    </aside>
  );
}

interface NumberFieldProps {
  label: string;
  value: number;
  min?: number;
  max?: number;
  step?: number;
  onChange: (value: number) => void;
}

function NumberField({
  label,
  value,
  min,
  max,
  step = 1,
  onChange,
}: NumberFieldProps) {
  return (
    <label className="block space-y-1">
      <span className="text-[11px] text-slate-400">{label}</span>
      <input
        type="number"
        value={value}
        min={min}
        max={max}
        step={step}
        onChange={(e) => {
          const parsed = Number(e.target.value);
          if (Number.isFinite(parsed)) {
            onChange(parsed);
          }
        }}
        className="w-full rounded border border-slate-700 bg-[#111827] px-2 py-1 text-xs text-slate-100 tabular-nums focus:border-cyan-500 focus:outline-none"
      />
    </label>
  );
}
