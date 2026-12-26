export type StrategyName =
  | "dual_ema_atr"
  | "bollinger_zscore"
  | "donchian_breakout"
  | "statistical_pairs";

export type WalkForwardStrategyName = Exclude<StrategyName, "statistical_pairs">;
export type OverfitRisk = "LOW" | "MODERATE" | "HIGH";

export interface HealthResponse {
  status: string;
  engine_version: string;
  compiler: string;
  cpp_standard: number;
  hardware_threads: number;
}

export interface DatasetResponse {
  id: string;
  symbol: string;
  timeframe: string;
  bar_count: number;
  start_date: string;
  end_date: string;
  size_bytes: number;
  is_sample: boolean;
}

export interface BarDTO {
  timestamp: number;
  open: number;
  high: number;
  low: number;
  close: number;
  volume: number;
}

export interface BacktestRequest {
  dataset_id: string;
  pair_dataset_id?: string | null;
  strategy: StrategyName;
  initial_capital: number;
  slippage_bps: number;
  impact_eta: number;
  participation_rate: number;
  fee_bps: number;
  min_fee: number;
  max_leverage: number;
  max_drawdown_limit: number;
  risk_per_trade: number;
  bars_per_year: number;
  annual_risk_free_rate: number;
  allow_shorting: boolean;
  fast_period: number;
  slow_period: number;
  atr_period: number;
  window: number;
  entry_z: number;
  exit_z: number;
  atr_multiplier: number;
  base_quantity: number;
  monte_carlo_sims: number;
  monte_carlo_seed: number | null;
  max_points: number;
}

export interface MetricsDTO {
  total_return: number;
  cagr: number;
  sharpe: number;
  sortino: number;
  max_drawdown: number;
  calmar: number;
  profit_factor: number;
  win_rate: number;
  var_95: number;
  turnover: number;
  final_equity: number;
  total_trades: number;
  total_fills: number;
}

export interface DSRDTO {
  dsr: number;
  expected_max_sr: number;
  skewness: number;
  excess_kurtosis: number;
  overfit_risk: OverfitRisk;
}

export interface MonteCarloDTO {
  p05: number[];
  p25: number[];
  p50: number[];
  p75: number[];
  p95: number[];
  prob_dd_gt_20: number;
  terminal_equity_ci_95: [number, number];
  max_drawdown_ci_95: [number, number];
  n_simulations: number;
}

export interface EquityPointDTO {
  timestamp: number;
  equity: number;
  cash: number;
  drawdown: number;
}

export interface TradeDTO {
  entry_time: number;
  exit_time: number;
  entry_price: number;
  exit_price: number;
  quantity: number;
  pnl: number;
  fees: number;
  symbol_id: number;
  side: "BUY" | "SELL";
}

export interface BacktestResponse {
  run_id: string;
  created_at: string;
  dataset_id: string;
  strategy: string;
  engine_execution_ms: number;
  bar_count: number;
  metrics: MetricsDTO;
  dsr: DSRDTO;
  monte_carlo: MonteCarloDTO;
  equity_curve: EquityPointDTO[];
  trades: TradeDTO[];
}

export interface WalkForwardRequest {
  dataset_id: string;
  strategy: WalkForwardStrategyName;
  is_bars: number;
  oos_bars: number;
  step_bars: number;
  anchored: boolean;
  num_threads: number;
  fast_periods: number[];
  slow_periods: number[];
  windows: number[];
  entry_zs: number[];
  initial_capital: number;
  slippage_bps: number;
  impact_eta: number;
  participation_rate: number;
  fee_bps: number;
  bars_per_year: number;
  max_points: number;
}

export interface WalkForwardFoldDTO {
  fold_index: number;
  is_start: number;
  is_end: number;
  oos_start: number;
  oos_end: number;
  best_params: Record<string, number>;
  is_sharpe: number;
  oos_sharpe: number;
  is_return: number;
  oos_return: number;
  sharpe_decay: number;
}

export interface WalkForwardResponse {
  run_id: string;
  created_at: string;
  dataset_id: string;
  strategy: string;
  engine_execution_ms: number;
  trials_tested: number;
  walk_forward_efficiency: number;
  mean_sharpe_decay: number;
  oos_metrics: MetricsDTO;
  dsr: DSRDTO;
  folds: WalkForwardFoldDTO[];
  stitched_oos_equity: EquityPointDTO[];
}

export interface RunSummaryDTO {
  run_id: string;
  run_type: string;
  dataset_id: string;
  strategy: string;
  engine_execution_ms: number;
  created_at: string;
  metrics: Record<string, number>;
}

export interface RunDetailDTO extends RunSummaryDTO {
  config: Record<string, unknown>;
  payload: Record<string, unknown>;
}

export interface UserDTO {
  user_id: string;
  email: string;
  role: string;
}

export interface TokenResponse {
  access_token: string;
  token_type: string;
  user: UserDTO;
}
