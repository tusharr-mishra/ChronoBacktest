"""FastAPI route handlers for datasets, backtests, walk-forward, and run history."""

from __future__ import annotations

import math
import time
from typing import Any

import numpy as np
from fastapi import APIRouter, Depends, HTTPException, Request

from chrono_backtest import (
    BacktestConfig,
    PerformanceMetrics,
    Side,
    StrategyParams,
    WalkForwardConfig,
    engine_info,
    load_bars_csv,
    run_backtest_arrays,
    run_pairs_backtest,
    run_walk_forward_arrays,
)
from chrono_backtest.api.auth import (
    AuthenticatedUser,
    get_current_user,
    get_optional_user,
)
from chrono_backtest.api.schemas import (
    DSRDTO,
    BacktestRequest,
    BacktestResponse,
    BarDTO,
    DatasetResponse,
    EquityPointDTO,
    FetchDatasetRequest,
    HealthResponse,
    MetricsDTO,
    MonteCarloDTO,
    RunDetailDTO,
    RunSummaryDTO,
    TradeDTO,
    WalkForwardFoldDTO,
    WalkForwardRequest,
    WalkForwardResponse,
)
from chrono_backtest.api.storage import RunStorage
from chrono_backtest.data_loader import (
    download_binance_vision_csv,
    download_yfinance_csv,
    list_available_datasets,
    load_ohlcv_csv,
    resolve_dataset_path,
)
from chrono_backtest.stats import (
    compute_deflated_sharpe_ratio,
    compute_returns_from_equity,
    lttb_downsample_indices,
    run_monte_carlo_bootstrap,
)

router = APIRouter(prefix="/api", tags=["chronobacktest"])


def _get_storage(request: Request) -> RunStorage:
    storage: RunStorage = request.app.state.storage
    return storage


def _metrics_to_dto(m: PerformanceMetrics) -> MetricsDTO:
    return MetricsDTO(
        total_return=m.total_return,
        cagr=m.cagr,
        sharpe=m.sharpe,
        sortino=m.sortino,
        max_drawdown=m.max_drawdown,
        calmar=m.calmar,
        profit_factor=m.profit_factor,
        win_rate=m.win_rate,
        var_95=m.var_95,
        turnover=m.turnover,
        final_equity=m.final_equity,
        total_trades=m.total_trades,
        total_fills=m.total_fills,
    )


def _downsample_curve(
    points: list[Any],
    max_points: int,
    pinned_timestamps: set[int] | None = None,
) -> list[EquityPointDTO]:
    if not points:
        return []
    ts = [int(p.timestamp) for p in points]
    eq = [float(p.equity) for p in points]
    indices = lttb_downsample_indices(ts, eq, max_points, pinned_timestamps)
    return [
        EquityPointDTO(
            timestamp=int(points[i].timestamp),
            equity=float(points[i].equity),
            cash=float(points[i].cash),
            drawdown=float(points[i].drawdown),
        )
        for i in indices
    ]


def _build_param_grid(req: WalkForwardRequest) -> list[StrategyParams]:
    grid: list[StrategyParams] = []
    if req.strategy == "dual_ema_atr":
        for fast in req.fast_periods:
            for slow in req.slow_periods:
                if fast < slow:
                    p = StrategyParams()
                    p.fast_period = fast
                    p.slow_period = slow
                    p.atr_period = 14
                    grid.append(p)
    else:
        for window in req.windows:
            for z in req.entry_zs:
                p = StrategyParams()
                p.window = window
                p.entry_z = z
                p.exit_z = 0.25
                p.atr_period = 14
                grid.append(p)
    return grid


@router.get("/health", response_model=HealthResponse)
def health() -> HealthResponse:
    info = engine_info()
    return HealthResponse(
        status="ok",
        engine_version=str(info["version"]),
        compiler=str(info["compiler"]),
        cpp_standard=int(info["cpp_standard"]),
        hardware_threads=int(info["hardware_threads"]),
    )


@router.get("/datasets", response_model=list[DatasetResponse])
def get_datasets() -> list[DatasetResponse]:
    datasets = list_available_datasets()
    return [
        DatasetResponse(
            id=d.id,
            symbol=d.symbol,
            timeframe=d.timeframe,
            bar_count=d.bar_count,
            start_date=d.start_date,
            end_date=d.end_date,
            size_bytes=d.size_bytes,
            is_sample=d.is_sample,
        )
        for d in datasets
    ]


@router.get("/datasets/{dataset_id}/bars", response_model=list[BarDTO])
def get_dataset_bars(dataset_id: str, max_points: int = 2000) -> list[BarDTO]:
    try:
        path = resolve_dataset_path(dataset_id)
    except FileNotFoundError as exc:
        raise HTTPException(status_code=404, detail=str(exc)) from exc

    arrays = load_ohlcv_csv(path)
    indices = lttb_downsample_indices(
        arrays.timestamps,
        arrays.close,
        max(50, min(int(max_points), 10_000)),
    )
    return [
        BarDTO(
            timestamp=int(arrays.timestamps[i]),
            open=float(arrays.open[i]),
            high=float(arrays.high[i]),
            low=float(arrays.low[i]),
            close=float(arrays.close[i]),
            volume=float(arrays.volume[i]),
        )
        for i in indices
    ]


@router.post("/datasets/fetch", response_model=DatasetResponse)
def fetch_dataset(req: FetchDatasetRequest) -> DatasetResponse:
    try:
        if req.source == "yfinance":
            out_path = download_yfinance_csv(req.symbol, interval=req.interval, period=req.period)
        else:
            out_path = download_binance_vision_csv(
                req.symbol,
                interval=req.interval,
                year=req.year,
                month=req.month,
            )
    except Exception as exc:
        raise HTTPException(status_code=502, detail=str(exc)) from exc

    stem = out_path.stem
    for d in list_available_datasets():
        if d.id == stem:
            return DatasetResponse(
                id=d.id,
                symbol=d.symbol,
                timeframe=d.timeframe,
                bar_count=d.bar_count,
                start_date=d.start_date,
                end_date=d.end_date,
                size_bytes=d.size_bytes,
                is_sample=d.is_sample,
            )
    raise HTTPException(status_code=500, detail="Downloaded dataset failed validation")


@router.post("/backtest", response_model=BacktestResponse)
def execute_backtest(
    req: BacktestRequest,
    request: Request,
    user: AuthenticatedUser | None = Depends(get_optional_user),  # noqa: B008
) -> BacktestResponse:
    try:
        path_a = resolve_dataset_path(req.dataset_id)
    except FileNotFoundError as exc:
        raise HTTPException(status_code=404, detail=str(exc)) from exc

    cfg = BacktestConfig()
    cfg.initial_cash = req.initial_capital
    cfg.slippage_bps = req.slippage_bps
    cfg.impact_eta = req.impact_eta
    cfg.participation_rate = req.participation_rate
    cfg.fee_bps = req.fee_bps
    cfg.min_fee = req.min_fee
    cfg.max_leverage = req.max_leverage
    cfg.max_drawdown_limit = req.max_drawdown_limit
    cfg.risk_per_trade = req.risk_per_trade
    cfg.bars_per_year = req.bars_per_year
    cfg.annual_risk_free_rate = req.annual_risk_free_rate
    cfg.allow_shorting = req.allow_shorting

    params = StrategyParams()
    params.fast_period = req.fast_period
    params.slow_period = req.slow_period
    params.atr_period = req.atr_period
    params.window = req.window
    params.entry_z = req.entry_z
    params.exit_z = req.exit_z
    params.atr_multiplier = req.atr_multiplier
    params.risk_per_trade = req.risk_per_trade
    params.base_quantity = req.base_quantity
    params.symbol_a = 0
    params.symbol_b = 1

    if req.strategy == "statistical_pairs":
        assert req.pair_dataset_id is not None
        try:
            path_b = resolve_dataset_path(req.pair_dataset_id)
        except FileNotFoundError as exc:
            raise HTTPException(status_code=404, detail=str(exc)) from exc
        bars_a = load_bars_csv(0, str(path_a))
        bars_b = load_bars_csv(1, str(path_b))
        bar_count = len(bars_a) + len(bars_b)
        t0 = time.perf_counter()
        result = run_pairs_backtest(bars_a, bars_b, cfg, params)
        engine_ms = (time.perf_counter() - t0) * 1000.0
    else:
        arrays = load_ohlcv_csv(path_a)
        bar_count = len(arrays)
        t0 = time.perf_counter()
        result = run_backtest_arrays(
            arrays.timestamps,
            arrays.open,
            arrays.high,
            arrays.low,
            arrays.close,
            arrays.volume,
            cfg,
            req.strategy,
            params,
            0,
        )
        engine_ms = (time.perf_counter() - t0) * 1000.0

    raw_eq = [float(p.equity) for p in result.equity_curve]
    returns = compute_returns_from_equity(raw_eq)
    dsr_res = compute_deflated_sharpe_ratio(returns, num_trials=1, trial_sr_variance=0.0)
    trade_pnls = [float(t.pnl) for t in result.trades]
    mc_res = run_monte_carlo_bootstrap(
        trade_pnls,
        initial_capital=req.initial_capital,
        n_simulations=req.monte_carlo_sims,
        seed=req.monte_carlo_seed,
    )

    pinned_ts = {int(t.entry_time) for t in result.trades} | {
        int(t.exit_time) for t in result.trades
    }
    curve_dto = _downsample_curve(result.equity_curve, req.max_points, pinned_ts)
    trades_dto = [
        TradeDTO(
            entry_time=int(t.entry_time),
            exit_time=int(t.exit_time),
            entry_price=float(t.entry_price),
            exit_price=float(t.exit_price),
            quantity=float(t.quantity),
            pnl=float(t.pnl),
            fees=float(t.fees),
            symbol_id=int(t.symbol_id),
            side="BUY" if t.side == Side.Buy else "SELL",
        )
        for t in result.trades
    ]
    metrics_dto = _metrics_to_dto(result.metrics)
    dsr_dto = DSRDTO(
        dsr=dsr_res.dsr,
        expected_max_sr=dsr_res.expected_max_sr,
        skewness=dsr_res.skewness,
        excess_kurtosis=dsr_res.excess_kurtosis,
        overfit_risk=dsr_res.overfit_risk,
    )
    mc_dto = MonteCarloDTO(
        p05=mc_res.p05,
        p25=mc_res.p25,
        p50=mc_res.p50,
        p75=mc_res.p75,
        p95=mc_res.p95,
        prob_dd_gt_20=mc_res.prob_dd_gt_20,
        terminal_equity_ci_95=mc_res.terminal_equity_ci_95,
        max_drawdown_ci_95=mc_res.max_drawdown_ci_95,
        n_simulations=mc_res.n_simulations,
    )

    storage = _get_storage(request)
    run_id, created_at = storage.save_run(
        run_type="backtest",
        dataset_id=req.dataset_id,
        strategy=req.strategy,
        engine_execution_ms=engine_ms,
        config=req.model_dump(),
        metrics=metrics_dto.model_dump(),
        payload={"dsr": dsr_dto.model_dump(), "monte_carlo": mc_dto.model_dump()},
        user_id=user.user_id if user is not None else None,
    )

    return BacktestResponse(
        run_id=run_id,
        created_at=created_at,
        dataset_id=req.dataset_id,
        strategy=req.strategy,
        engine_execution_ms=engine_ms,
        bar_count=bar_count,
        metrics=metrics_dto,
        dsr=dsr_dto,
        monte_carlo=mc_dto,
        equity_curve=curve_dto,
        trades=trades_dto,
    )


@router.post("/walk-forward", response_model=WalkForwardResponse)
def execute_walk_forward(
    req: WalkForwardRequest,
    request: Request,
    user: AuthenticatedUser | None = Depends(get_optional_user),  # noqa: B008
) -> WalkForwardResponse:
    try:
        path = resolve_dataset_path(req.dataset_id)
    except FileNotFoundError as exc:
        raise HTTPException(status_code=404, detail=str(exc)) from exc

    param_grid = _build_param_grid(req)
    if not param_grid:
        raise HTTPException(status_code=422, detail="Parameter grid is empty (check fast < slow)")

    arrays = load_ohlcv_csv(path)
    if len(arrays) < req.is_bars + req.oos_bars:
        raise HTTPException(
            status_code=422,
            detail=f"Dataset has {len(arrays)} bars, fewer than is_bars + oos_bars",
        )

    bt_cfg = BacktestConfig()
    bt_cfg.initial_cash = req.initial_capital
    bt_cfg.slippage_bps = req.slippage_bps
    bt_cfg.impact_eta = req.impact_eta
    bt_cfg.participation_rate = req.participation_rate
    bt_cfg.fee_bps = req.fee_bps
    bt_cfg.bars_per_year = req.bars_per_year

    wf_cfg = WalkForwardConfig()
    wf_cfg.is_bars = req.is_bars
    wf_cfg.oos_bars = req.oos_bars
    wf_cfg.step_bars = req.step_bars
    wf_cfg.anchored = req.anchored
    wf_cfg.num_threads = req.num_threads
    wf_cfg.backtest_config = bt_cfg

    t0 = time.perf_counter()
    wf_res = run_walk_forward_arrays(
        arrays.timestamps,
        arrays.open,
        arrays.high,
        arrays.low,
        arrays.close,
        arrays.volume,
        wf_cfg,
        req.strategy,
        param_grid,
        0,
    )
    engine_ms = (time.perf_counter() - t0) * 1000.0

    # Trial-adjusted DSR across M = len(param_grid) * len(folds) tested combinations.
    total_trials = max(1, len(param_grid) * len(wf_res.folds))
    is_sharpes_per_bar = [
        float(f.is_metrics.sharpe) / math.sqrt(max(req.bars_per_year, 1.0)) for f in wf_res.folds
    ]
    sr_var = float(np.var(is_sharpes_per_bar, ddof=1)) if len(is_sharpes_per_bar) >= 2 else 0.0
    oos_returns = compute_returns_from_equity([float(p.equity) for p in wf_res.stitched_oos_equity])
    dsr_res = compute_deflated_sharpe_ratio(
        oos_returns,
        num_trials=total_trials,
        trial_sr_variance=sr_var,
    )

    folds_dto = [
        WalkForwardFoldDTO(
            fold_index=int(f.fold_index),
            is_start=int(f.is_start),
            is_end=int(f.is_end),
            oos_start=int(f.oos_start),
            oos_end=int(f.oos_end),
            best_params={
                "fast_period": int(f.best_params.fast_period),
                "slow_period": int(f.best_params.slow_period),
                "window": int(f.best_params.window),
                "entry_z": float(f.best_params.entry_z),
            },
            is_sharpe=float(f.is_metrics.sharpe),
            oos_sharpe=float(f.oos_metrics.sharpe),
            is_return=float(f.is_metrics.total_return),
            oos_return=float(f.oos_metrics.total_return),
            sharpe_decay=float(f.sharpe_decay),
        )
        for f in wf_res.folds
    ]
    oos_metrics_dto = _metrics_to_dto(wf_res.oos_aggregate_metrics)
    dsr_dto = DSRDTO(
        dsr=dsr_res.dsr,
        expected_max_sr=dsr_res.expected_max_sr,
        skewness=dsr_res.skewness,
        excess_kurtosis=dsr_res.excess_kurtosis,
        overfit_risk=dsr_res.overfit_risk,
    )
    curve_dto = _downsample_curve(wf_res.stitched_oos_equity, req.max_points)

    storage = _get_storage(request)
    run_id, created_at = storage.save_run(
        run_type="walk_forward",
        dataset_id=req.dataset_id,
        strategy=req.strategy,
        engine_execution_ms=engine_ms,
        config=req.model_dump(),
        metrics=oos_metrics_dto.model_dump(),
        payload={
            "dsr": dsr_dto.model_dump(),
            "walk_forward_efficiency": float(wf_res.walk_forward_efficiency),
            "mean_sharpe_decay": float(wf_res.mean_sharpe_decay),
            "trials_tested": total_trials,
            "folds": [f.model_dump() for f in folds_dto],
        },
        user_id=user.user_id if user is not None else None,
    )

    return WalkForwardResponse(
        run_id=run_id,
        created_at=created_at,
        dataset_id=req.dataset_id,
        strategy=req.strategy,
        engine_execution_ms=engine_ms,
        trials_tested=total_trials,
        walk_forward_efficiency=float(wf_res.walk_forward_efficiency),
        mean_sharpe_decay=float(wf_res.mean_sharpe_decay),
        oos_metrics=oos_metrics_dto,
        dsr=dsr_dto,
        folds=folds_dto,
        stitched_oos_equity=curve_dto,
    )


@router.get("/runs", response_model=list[RunSummaryDTO])
def list_runs(
    request: Request,
    limit: int = 50,
    user: AuthenticatedUser = Depends(get_current_user),  # noqa: B008
) -> list[RunSummaryDTO]:
    storage = _get_storage(request)
    return [RunSummaryDTO(**row) for row in storage.list_runs(user_id=user.user_id, limit=limit)]


@router.get("/runs/{run_id}", response_model=RunDetailDTO)
def get_run(
    run_id: str,
    request: Request,
    user: AuthenticatedUser = Depends(get_current_user),  # noqa: B008
) -> RunDetailDTO:
    storage = _get_storage(request)
    row = storage.get_run(run_id, user_id=user.user_id)
    if row is None:
        raise HTTPException(status_code=404, detail=f"Run '{run_id}' not found")
    return RunDetailDTO(**row)


@router.delete("/runs/{run_id}")
def delete_run(
    run_id: str,
    request: Request,
    user: AuthenticatedUser = Depends(get_current_user),  # noqa: B008
) -> dict[str, Any]:
    storage = _get_storage(request)
    if not storage.delete_run(run_id, user_id=user.user_id):
        raise HTTPException(status_code=404, detail=f"Run '{run_id}' not found")
    return {"deleted": True, "run_id": run_id}
