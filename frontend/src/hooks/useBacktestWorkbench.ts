import { useCallback, useEffect, useRef, useState } from "react";

import { apiClient, getStoredToken, setStoredToken } from "../api/client";
import type {
  BacktestRequest,
  BacktestResponse,
  BarDTO,
  DatasetResponse,
  HealthResponse,
  RunSummaryDTO,
  UserDTO,
  WalkForwardRequest,
  WalkForwardResponse,
  WalkForwardStrategyName,
} from "../api/types";

export const DEFAULT_CONFIG: BacktestRequest = {
  dataset_id: "SPY_1d",
  pair_dataset_id: "QQQ_1d",
  strategy: "dual_ema_atr",
  initial_capital: 100_000,
  slippage_bps: 1.0,
  impact_eta: 0.1,
  participation_rate: 0.1,
  fee_bps: 1.0,
  min_fee: 0.0,
  max_leverage: 2.0,
  max_drawdown_limit: 0.25,
  risk_per_trade: 0.01,
  bars_per_year: 252,
  annual_risk_free_rate: 0.0,
  allow_shorting: true,
  fast_period: 10,
  slow_period: 30,
  atr_period: 14,
  window: 20,
  entry_z: 2.0,
  exit_z: 0.25,
  atr_multiplier: 2.0,
  base_quantity: 25,
  monte_carlo_sims: 1000,
  monte_carlo_seed: 42,
  max_points: 2000,
};

export function useBacktestWorkbench() {
  const [health, setHealth] = useState<HealthResponse | null>(null);
  const [datasets, setDatasets] = useState<DatasetResponse[]>([]);
  const [config, setConfig] = useState<BacktestRequest>(DEFAULT_CONFIG);
  const [bars, setBars] = useState<BarDTO[]>([]);
  const [backtest, setBacktest] = useState<BacktestResponse | null>(null);
  const [walkForward, setWalkForward] = useState<WalkForwardResponse | null>(null);
  const [runs, setRuns] = useState<RunSummaryDTO[]>([]);
  const [user, setUser] = useState<UserDTO | null>(null);
  const [loading, setLoading] = useState(false);
  const [wfLoading, setWfLoading] = useState(false);
  const [error, setError] = useState<string | null>(null);
  const autoRanRef = useRef(false);
  const abortRef = useRef<AbortController | null>(null);

  const refreshRuns = useCallback(async () => {
    if (!getStoredToken()) {
      setRuns([]);
      return;
    }
    try {
      const list = await apiClient.getRuns(50);
      setRuns(list);
    } catch {
      // Non-fatal background refresh.
    }
  }, []);

  const logout = useCallback(() => {
    setStoredToken(null);
    setUser(null);
    setRuns([]);
  }, []);

  const handleAuthenticated = useCallback(
    (nextUser: UserDTO) => {
      setUser(nextUser);
      void refreshRuns();
    },
    [refreshRuns],
  );

  const runBacktest = useCallback(
    async (override?: BacktestRequest) => {
      const req = override ?? config;
      abortRef.current?.abort();
      const controller = new AbortController();
      abortRef.current = controller;

      setLoading(true);
      setError(null);
      try {
        const [result, datasetBars] = await Promise.all([
          apiClient.runBacktest(req, controller.signal),
          apiClient.getDatasetBars(req.dataset_id, req.max_points, controller.signal),
        ]);
        setBacktest(result);
        setBars(datasetBars);
        void refreshRuns();
      } catch (err) {
        if ((err as Error).name !== "AbortError") {
          setError(err instanceof Error ? err.message : "Failed to run backtest");
        }
      } finally {
        setLoading(false);
      }
    },
    [config, refreshRuns],
  );

  const runWalkForward = useCallback(async () => {
    if (config.strategy === "statistical_pairs") {
      setError("Walk-forward optimization currently supports single-asset strategies.");
      return;
    }

    setWfLoading(true);
    setError(null);
    try {
      const req: WalkForwardRequest = {
        dataset_id: config.dataset_id,
        strategy: config.strategy as WalkForwardStrategyName,
        is_bars: 252,
        oos_bars: 63,
        step_bars: 63,
        anchored: false,
        num_threads: 0,
        fast_periods: [5, 10, 15],
        slow_periods: [25, 40, 60],
        windows: [15, 20, 30],
        entry_zs: [1.5, 2.0, 2.5],
        initial_capital: config.initial_capital,
        slippage_bps: config.slippage_bps,
        impact_eta: config.impact_eta,
        participation_rate: config.participation_rate,
        fee_bps: config.fee_bps,
        bars_per_year: config.bars_per_year,
        max_points: config.max_points,
      };
      const result = await apiClient.runWalkForward(req);
      setWalkForward(result);
      void refreshRuns();
    } catch (err) {
      setError(err instanceof Error ? err.message : "Failed to run walk-forward analysis");
    } finally {
      setWfLoading(false);
    }
  }, [config, refreshRuns]);

  const deleteRun = useCallback(
    async (runId: string) => {
      try {
        await apiClient.deleteRun(runId);
        await refreshRuns();
      } catch (err) {
        setError(err instanceof Error ? err.message : "Failed to delete run");
      }
    },
    [refreshRuns],
  );

  const reloadRun = useCallback(
    async (runId: string) => {
      try {
        const detail = await apiClient.getRunDetail(runId);
        if (detail.run_type === "backtest") {
          const restored = { ...DEFAULT_CONFIG, ...detail.config } as BacktestRequest;
          setConfig(restored);
          await runBacktest(restored);
        }
      } catch (err) {
        setError(err instanceof Error ? err.message : "Failed to reload run");
      }
    },
    [runBacktest],
  );

  useEffect(() => {
    const controller = new AbortController();
    async function bootstrap() {
      try {
        const [h, ds] = await Promise.all([
          apiClient.getHealth(controller.signal),
          apiClient.getDatasets(controller.signal),
        ]);
        setHealth(h);
        setDatasets(ds);

        if (getStoredToken()) {
          try {
            const me = await apiClient.getMe(controller.signal);
            setUser(me);
            const history = await apiClient.getRuns(50, controller.signal);
            setRuns(history);
          } catch {
            setStoredToken(null);
            setUser(null);
          }
        }

        if (!autoRanRef.current && ds.length > 0) {
          autoRanRef.current = true;
          const defaultDs = ds.find((d) => d.id === "SPY_1d")?.id ?? ds[0].id;
          const pairDs =
            ds.find((d) => d.id === "QQQ_1d")?.id ?? ds.find((d) => d.id !== defaultDs)?.id ?? defaultDs;
          const initialReq: BacktestRequest = {
            ...DEFAULT_CONFIG,
            dataset_id: defaultDs,
            pair_dataset_id: pairDs,
          };
          setConfig(initialReq);
          await runBacktest(initialReq);
        }
      } catch (err) {
        if ((err as Error).name !== "AbortError") {
          setError(err instanceof Error ? err.message : "Backend unreachable on /api/health");
        }
      }
    }
    void bootstrap();
    return () => controller.abort();
  }, [runBacktest]);

  return {
    health,
    datasets,
    config,
    setConfig,
    bars,
    backtest,
    walkForward,
    runs,
    user,
    loading,
    wfLoading,
    error,
    setError,
    runBacktest,
    runWalkForward,
    deleteRun,
    reloadRun,
    logout,
    handleAuthenticated,
  };
}
