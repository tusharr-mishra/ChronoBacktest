"""Pure-Python reference mirror of the C++20 two-phase engine for equivalence tests."""

from __future__ import annotations

import math
from dataclasses import dataclass, field


@dataclass(slots=True)
class PyFill:
    order_id: int
    timestamp: int
    quantity: float
    price: float
    fee: float
    side: int


@dataclass(slots=True)
class PyEquityPoint:
    timestamp: int
    equity: float
    cash: float
    drawdown: float


@dataclass(slots=True)
class PyOrder:
    order_id: int
    symbol_id: int
    side: int
    quantity: float
    tif: int = 1  # 1 = GTC, 0 = IOC


@dataclass(slots=True)
class PyBacktestResult:
    final_equity: float
    total_return: float
    fills: list[PyFill] = field(default_factory=list)
    equity_curve: list[PyEquityPoint] = field(default_factory=list)


class _EMA:
    def __init__(self, period: int) -> None:
        self.period = period
        self.alpha = 2.0 / (period + 1.0)
        self.count = 0
        self.seed_sum = 0.0
        self.value = 0.0

    @property
    def ready(self) -> bool:
        return self.count >= self.period

    def update(self, val: float) -> float:
        self.count += 1
        if self.count < self.period:
            self.seed_sum += val
            self.value = self.seed_sum / self.count
        elif self.count == self.period:
            self.seed_sum += val
            self.value = self.seed_sum / self.period
        else:
            self.value = self.alpha * val + (1.0 - self.alpha) * self.value
        return self.value


class _ATR:
    def __init__(self, period: int) -> None:
        self.period = period
        self.count = 0
        self.prev_close = 0.0
        self.has_prev = False
        self.tr_sum = 0.0
        self.value = 0.0

    @property
    def ready(self) -> bool:
        return self.count >= self.period

    def update(self, high: float, low: float, close: float) -> float:
        tr = high - low
        if self.has_prev:
            tr = max(tr, abs(high - self.prev_close), abs(low - self.prev_close))
        self.prev_close = close
        self.has_prev = True
        self.count += 1
        if self.count <= self.period:
            self.tr_sum += tr
            self.value = self.tr_sum / self.count
        else:
            self.value = ((self.value * (self.period - 1)) + tr) / self.period
        return self.value


def run_python_baseline_dual_ema(
    timestamps: list[int],
    opens: list[float],
    highs: list[float],
    lows: list[float],
    closes: list[float],
    volumes: list[float],
    initial_cash: float = 100_000.0,
    slippage_bps: float = 1.0,
    impact_eta: float = 0.1,
    participation_rate: float = 0.10,
    fee_bps: float = 1.0,
    min_fee: float = 0.0,
    max_leverage: float = 2.0,
    max_drawdown_limit: float = 0.25,
    risk_per_trade: float = 0.01,
    allow_shorting: bool = True,
    fast_period: int = 10,
    slow_period: int = 30,
    atr_period: int = 14,
    atr_multiplier: float = 2.0,
    base_quantity: float = 10.0,
) -> PyBacktestResult:
    """Run a faithful single-symbol pure-Python DualEmaAtr backtest."""
    slip_frac = slippage_bps * 1e-4
    fee_frac = fee_bps * 1e-4

    cash = initial_cash
    equity = initial_cash
    peak_equity = initial_cash
    current_dd = 0.0
    pos_qty = 0.0
    last_price = 0.0
    kill_switch = False

    fast_ema = _EMA(fast_period)
    slow_ema = _EMA(slow_period)
    strat_atr = _ATR(atr_period)
    vol_atr = _ATR(14)

    prev_bullish = False
    has_prev_state = False
    prev_volume = 0.0
    resting: list[PyOrder] = []
    fills: list[PyFill] = []
    curve: list[PyEquityPoint] = []
    next_order_id = 1

    for i in range(len(timestamps)):
        ts = timestamps[i]
        op = opens[i]
        hi = highs[i]
        lo = lows[i]
        cl = closes[i]
        vol = volumes[i]

        # Phase A: evaluate pending orders created at <= t-1 using causal prior-bar volume.
        rel_vol = (vol_atr.value / op) if (vol_atr.ready and op > 1e-12) else 0.0
        next_resting: list[PyOrder] = []
        for order in resting:
            max_fill = max(0.0, participation_rate * prev_volume)
            if max_fill <= 0.0:
                if order.tif == 1:
                    next_resting.append(order)
                continue
            fill_qty = min(order.quantity, max_fill)
            remaining = order.quantity - fill_qty
            safe_vol = max(prev_volume, 1.0)
            impact = impact_eta * max(rel_vol, 0.0) * math.sqrt(abs(fill_qty) / safe_vol)
            fill_price = max(op * (1.0 + order.side * (slip_frac + impact)), 1e-8)
            fee = max(min_fee, abs(fill_qty * fill_price) * fee_frac)

            cash -= order.side * fill_qty * fill_price + fee
            pos_qty += order.side * fill_qty
            last_price = fill_price
            fills.append(PyFill(order.order_id, ts, fill_qty, fill_price, fee, order.side))

            equity = cash + pos_qty * last_price
            if equity > peak_equity:
                peak_equity = equity
            current_dd = max(0.0, (peak_equity - equity) / peak_equity) if peak_equity > 0 else 0.0

            if order.tif == 1 and remaining > 1e-12:
                order.quantity = remaining
                next_resting.append(order)
        resting = next_resting

        # Phase B: mark to market at close, update indicators, run strategy.
        last_price = cl
        equity = cash + pos_qty * last_price
        if equity > peak_equity:
            peak_equity = equity
        current_dd = max(0.0, (peak_equity - equity) / peak_equity) if peak_equity > 0 else 0.0
        curve.append(PyEquityPoint(ts, equity, cash, current_dd))

        vol_atr.update(hi, lo, cl)
        prev_volume = vol
        fast = fast_ema.update(cl)
        slow = slow_ema.update(cl)
        atr_val = strat_atr.update(hi, lo, cl)

        if not (fast_ema.ready and slow_ema.ready and strat_atr.ready):
            continue

        bullish = fast > slow
        if not has_prev_state:
            prev_bullish = bullish
            has_prev_state = True
            continue

        emitted: list[tuple[int, float]] = []
        if bullish != prev_bullish:
            if atr_val <= 1e-12 or atr_multiplier <= 1e-12 or equity <= 0.0:
                target_qty = base_quantity
            else:
                raw = (equity * risk_per_trade) / (atr_val * atr_multiplier)
                max_q = (equity * 0.95) / max(cl, 1e-8)
                target_qty = min(max(raw, 1.0), max(1.0, max_q))

            if bullish:
                if pos_qty < 0.0:
                    emitted.append((1, abs(pos_qty) + target_qty))
                elif pos_qty == 0.0:
                    emitted.append((1, target_qty))
            else:
                if pos_qty > 0.0:
                    emitted.append((-1, pos_qty + target_qty))
                elif pos_qty == 0.0:
                    emitted.append((-1, target_qty))
        prev_bullish = bullish

        for side, qty in emitted:
            if current_dd >= max_drawdown_limit:
                kill_switch = True
            new_qty = pos_qty + side * qty
            reduces = abs(new_qty) < abs(pos_qty)
            if kill_switch and not reduces:
                continue
            if not allow_shorting and new_qty < -1e-12:
                continue
            if not reduces:
                if equity <= 0.0:
                    continue
                if side == 1 and max_leverage <= 1.0 + 1e-12:
                    est = qty * cl * (1.0 + fee_frac)
                    if est > cash + 1e-9:
                        continue
                if abs(new_qty) * cl > equity * max_leverage + 1e-9:
                    continue
            resting.append(PyOrder(next_order_id, 0, side, qty, 1))
            next_order_id += 1

    total_ret = (equity - initial_cash) / initial_cash if initial_cash > 0.0 else 0.0
    return PyBacktestResult(
        final_equity=equity,
        total_return=total_ret,
        fills=fills,
        equity_curve=curve,
    )
