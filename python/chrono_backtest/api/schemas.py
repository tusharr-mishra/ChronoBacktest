"""Strict Pydantic v2 request/response schemas for the ChronoBacktest API."""

from __future__ import annotations

from typing import Any, Literal

from pydantic import BaseModel, ConfigDict, Field, model_validator

StrategyName = Literal[
    "dual_ema_atr",
    "bollinger_zscore",
    "donchian_breakout",
    "statistical_pairs",
]


class HealthResponse(BaseModel):
    model_config = ConfigDict(strict=True)

    status: str
    engine_version: str
    compiler: str
    cpp_standard: int
    hardware_threads: int


class DatasetResponse(BaseModel):
    model_config = ConfigDict(strict=True)

    id: str
    symbol: str
    timeframe: str
    bar_count: int
    start_date: str
    end_date: str
    size_bytes: int
    is_sample: bool


class BarDTO(BaseModel):
    timestamp: int
    open: float
    high: float
    low: float
    close: float
    volume: float


class FetchDatasetRequest(BaseModel):
    model_config = ConfigDict(strict=True)

    source: Literal["yfinance", "binance"] = "yfinance"
    symbol: str = Field(..., min_length=1, max_length=24)
    interval: str = Field(default="1d", min_length=1, max_length=8)
    period: str = Field(default="5y", min_length=1, max_length=12)
    year: int = Field(default=2025, ge=2017, le=2030)
    month: int = Field(default=1, ge=1, le=12)


class BacktestRequest(BaseModel):
    model_config = ConfigDict(strict=False)

    dataset_id: str = Field(..., min_length=1)
    pair_dataset_id: str | None = None
    strategy: StrategyName = "dual_ema_atr"
    initial_capital: float = Field(default=100_000.0, gt=0.0)
    slippage_bps: float = Field(default=1.0, ge=0.0, le=500.0)
    impact_eta: float = Field(default=0.1, ge=0.0, le=10.0)
    participation_rate: float = Field(default=0.10, gt=0.0, le=1.0)
    fee_bps: float = Field(default=1.0, ge=0.0, le=500.0)
    min_fee: float = Field(default=0.0, ge=0.0)
    max_leverage: float = Field(default=2.0, gt=0.0, le=20.0)
    max_drawdown_limit: float = Field(default=0.25, gt=0.0, le=1.0)
    risk_per_trade: float = Field(default=0.01, gt=0.0, le=0.5)
    bars_per_year: float = Field(default=252.0, gt=0.0)
    annual_risk_free_rate: float = Field(default=0.0, ge=-0.1, le=0.5)
    allow_shorting: bool = True

    fast_period: int = Field(default=10, ge=2, le=500)
    slow_period: int = Field(default=30, ge=3, le=1000)
    atr_period: int = Field(default=14, ge=2, le=200)
    window: int = Field(default=20, ge=3, le=500)
    entry_z: float = Field(default=2.0, gt=0.0, le=10.0)
    exit_z: float = Field(default=0.25, ge=0.0, le=5.0)
    atr_multiplier: float = Field(default=2.0, gt=0.0, le=10.0)
    base_quantity: float = Field(default=10.0, gt=0.0)

    monte_carlo_sims: int = Field(default=1000, ge=100, le=5000)
    monte_carlo_seed: int | None = 42
    max_points: int = Field(default=2000, ge=50, le=10000)

    @model_validator(mode="after")
    def validate_params(self) -> BacktestRequest:
        if self.fast_period >= self.slow_period:
            raise ValueError("fast_period must be strictly less than slow_period")
        if self.strategy == "statistical_pairs" and not self.pair_dataset_id:
            raise ValueError("pair_dataset_id is required when strategy='statistical_pairs'")
        return self


class MetricsDTO(BaseModel):
    total_return: float
    cagr: float
    sharpe: float
    sortino: float
    max_drawdown: float
    calmar: float
    profit_factor: float
    win_rate: float
    var_95: float
    turnover: float
    final_equity: float
    total_trades: int
    total_fills: int


class DSRDTO(BaseModel):
    dsr: float
    expected_max_sr: float
    skewness: float
    excess_kurtosis: float
    overfit_risk: Literal["LOW", "MODERATE", "HIGH"]


class MonteCarloDTO(BaseModel):
    p05: list[float]
    p25: list[float]
    p50: list[float]
    p75: list[float]
    p95: list[float]
    prob_dd_gt_20: float
    terminal_equity_ci_95: tuple[float, float]
    max_drawdown_ci_95: tuple[float, float]
    n_simulations: int


class EquityPointDTO(BaseModel):
    timestamp: int
    equity: float
    cash: float
    drawdown: float


class TradeDTO(BaseModel):
    entry_time: int
    exit_time: int
    entry_price: float
    exit_price: float
    quantity: float
    pnl: float
    fees: float
    symbol_id: int
    side: Literal["BUY", "SELL"]


class BacktestResponse(BaseModel):
    run_id: str
    created_at: str
    dataset_id: str
    strategy: str
    engine_execution_ms: float
    bar_count: int
    metrics: MetricsDTO
    dsr: DSRDTO
    monte_carlo: MonteCarloDTO
    equity_curve: list[EquityPointDTO]
    trades: list[TradeDTO]


class WalkForwardRequest(BaseModel):
    model_config = ConfigDict(strict=False)

    dataset_id: str = Field(..., min_length=1)
    strategy: Literal["dual_ema_atr", "bollinger_zscore", "donchian_breakout"] = "dual_ema_atr"
    is_bars: int = Field(default=252, ge=30)
    oos_bars: int = Field(default=63, ge=15)
    step_bars: int = Field(default=63, ge=15)
    anchored: bool = False
    num_threads: int = Field(default=0, ge=0, le=64)

    fast_periods: list[int] = Field(default_factory=lambda: [5, 10, 15])
    slow_periods: list[int] = Field(default_factory=lambda: [25, 40, 60])
    windows: list[int] = Field(default_factory=lambda: [15, 20, 30])
    entry_zs: list[float] = Field(default_factory=lambda: [1.5, 2.0, 2.5])

    initial_capital: float = Field(default=100_000.0, gt=0.0)
    slippage_bps: float = Field(default=1.0, ge=0.0, le=500.0)
    impact_eta: float = Field(default=0.1, ge=0.0, le=10.0)
    participation_rate: float = Field(default=0.10, gt=0.0, le=1.0)
    fee_bps: float = Field(default=1.0, ge=0.0, le=500.0)
    bars_per_year: float = Field(default=252.0, gt=0.0)
    max_points: int = Field(default=2000, ge=50, le=10000)


class WalkForwardFoldDTO(BaseModel):
    fold_index: int
    is_start: int
    is_end: int
    oos_start: int
    oos_end: int
    best_params: dict[str, Any]
    is_sharpe: float
    oos_sharpe: float
    is_return: float
    oos_return: float
    sharpe_decay: float


class WalkForwardResponse(BaseModel):
    run_id: str
    created_at: str
    dataset_id: str
    strategy: str
    engine_execution_ms: float
    trials_tested: int
    walk_forward_efficiency: float
    mean_sharpe_decay: float
    oos_metrics: MetricsDTO
    dsr: DSRDTO
    folds: list[WalkForwardFoldDTO]
    stitched_oos_equity: list[EquityPointDTO]


class RunSummaryDTO(BaseModel):
    run_id: str
    run_type: str
    dataset_id: str
    strategy: str
    engine_execution_ms: float
    created_at: str
    metrics: dict[str, Any]


class RunDetailDTO(RunSummaryDTO):
    config: dict[str, Any]
    payload: dict[str, Any]
