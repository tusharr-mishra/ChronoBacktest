from enum import Enum
from typing import Any

import numpy as np
from numpy.typing import NDArray

class Side(Enum):
    Buy: Side
    Sell: Side

class OrderType(Enum):
    Market: OrderType
    Limit: OrderType
    Stop: OrderType

class TimeInForce(Enum):
    IOC: TimeInForce
    GTC: TimeInForce

class IntraBarTieBreak(Enum):
    Pessimistic: IntraBarTieBreak
    Optimistic: IntraBarTieBreak

class Bar:
    timestamp: int
    open: float
    high: float
    low: float
    close: float
    volume: float
    symbol_id: int
    def __init__(self) -> None: ...

class Fill:
    @property
    def order_id(self) -> int: ...
    @property
    def timestamp(self) -> int: ...
    @property
    def quantity(self) -> float: ...
    @property
    def price(self) -> float: ...
    @property
    def fee(self) -> float: ...
    @property
    def slippage(self) -> float: ...
    @property
    def symbol_id(self) -> int: ...
    @property
    def side(self) -> Side: ...

class Trade:
    @property
    def entry_time(self) -> int: ...
    @property
    def exit_time(self) -> int: ...
    @property
    def entry_price(self) -> float: ...
    @property
    def exit_price(self) -> float: ...
    @property
    def quantity(self) -> float: ...
    @property
    def pnl(self) -> float: ...
    @property
    def fees(self) -> float: ...
    @property
    def symbol_id(self) -> int: ...
    @property
    def side(self) -> Side: ...

class EquityPoint:
    @property
    def timestamp(self) -> int: ...
    @property
    def equity(self) -> float: ...
    @property
    def cash(self) -> float: ...
    @property
    def drawdown(self) -> float: ...

class BacktestConfig:
    initial_cash: float
    slippage_bps: float
    impact_eta: float
    participation_rate: float
    fee_bps: float
    min_fee: float
    max_leverage: float
    max_drawdown_limit: float
    risk_per_trade: float
    bars_per_year: float
    annual_risk_free_rate: float
    lookback_capacity: int
    allow_shorting: bool
    intra_bar_tie_break: IntraBarTieBreak
    def __init__(self) -> None: ...

class StrategyParams:
    fast_period: int
    slow_period: int
    atr_period: int
    window: int
    entry_z: float
    exit_z: float
    atr_multiplier: float
    risk_per_trade: float
    base_quantity: float
    symbol_a: int
    symbol_b: int
    def __init__(self) -> None: ...

class PerformanceMetrics:
    @property
    def total_return(self) -> float: ...
    @property
    def cagr(self) -> float: ...
    @property
    def sharpe(self) -> float: ...
    @property
    def sortino(self) -> float: ...
    @property
    def max_drawdown(self) -> float: ...
    @property
    def calmar(self) -> float: ...
    @property
    def profit_factor(self) -> float: ...
    @property
    def win_rate(self) -> float: ...
    @property
    def var_95(self) -> float: ...
    @property
    def turnover(self) -> float: ...
    @property
    def final_equity(self) -> float: ...
    @property
    def total_trades(self) -> int: ...
    @property
    def total_fills(self) -> int: ...

class BacktestResult:
    @property
    def metrics(self) -> PerformanceMetrics: ...
    @property
    def fills(self) -> list[Fill]: ...
    @property
    def trades(self) -> list[Trade]: ...
    @property
    def equity_curve(self) -> list[EquityPoint]: ...
    @property
    def ambiguous_bar_count(self) -> int: ...

class WalkForwardConfig:
    is_bars: int
    oos_bars: int
    step_bars: int
    anchored: bool
    num_threads: int
    backtest_config: BacktestConfig
    def __init__(self) -> None: ...

class WalkForwardFoldResult:
    @property
    def fold_index(self) -> int: ...
    @property
    def is_start(self) -> int: ...
    @property
    def is_end(self) -> int: ...
    @property
    def oos_start(self) -> int: ...
    @property
    def oos_end(self) -> int: ...
    @property
    def best_params(self) -> StrategyParams: ...
    @property
    def is_metrics(self) -> PerformanceMetrics: ...
    @property
    def oos_metrics(self) -> PerformanceMetrics: ...
    @property
    def sharpe_decay(self) -> float: ...

WalkForwardFold = WalkForwardFoldResult

class WalkForwardResult:
    @property
    def folds(self) -> list[WalkForwardFoldResult]: ...
    @property
    def stitched_oos_equity(self) -> list[EquityPoint]: ...
    @property
    def oos_aggregate_metrics(self) -> PerformanceMetrics: ...
    @property
    def walk_forward_efficiency(self) -> float: ...
    @property
    def mean_sharpe_decay(self) -> float: ...

def engine_info() -> dict[str, Any]: ...
def load_bars_csv(symbol_id: int, csv_path: str) -> list[Bar]: ...
def make_bars_from_arrays(
    timestamps: NDArray[np.int64],
    open: NDArray[np.float64],
    high: NDArray[np.float64],
    low: NDArray[np.float64],
    close: NDArray[np.float64],
    volume: NDArray[np.float64],
    symbol_id: int = 0,
) -> list[Bar]: ...
def run_backtest(
    bars: list[Bar],
    config: BacktestConfig = ...,
    strategy_name: str = "dual_ema_atr",
    params: StrategyParams = ...,
) -> BacktestResult: ...
def run_backtest_arrays(
    timestamps: NDArray[np.int64],
    open: NDArray[np.float64],
    high: NDArray[np.float64],
    low: NDArray[np.float64],
    close: NDArray[np.float64],
    volume: NDArray[np.float64],
    config: BacktestConfig = ...,
    strategy_name: str = "dual_ema_atr",
    params: StrategyParams = ...,
    symbol_id: int = 0,
) -> BacktestResult: ...
def run_pairs_backtest(
    bars_a: list[Bar],
    bars_b: list[Bar],
    config: BacktestConfig = ...,
    params: StrategyParams = ...,
) -> BacktestResult: ...
def run_walk_forward(
    bars: list[Bar],
    wf_config: WalkForwardConfig = ...,
    strategy_name: str = "dual_ema_atr",
    param_grid: list[StrategyParams] = ...,
) -> WalkForwardResult: ...
def run_walk_forward_arrays(
    timestamps: NDArray[np.int64],
    open: NDArray[np.float64],
    high: NDArray[np.float64],
    low: NDArray[np.float64],
    close: NDArray[np.float64],
    volume: NDArray[np.float64],
    wf_config: WalkForwardConfig = ...,
    strategy_name: str = "dual_ema_atr",
    param_grid: list[StrategyParams] = ...,
    symbol_id: int = 0,
) -> WalkForwardResult: ...
