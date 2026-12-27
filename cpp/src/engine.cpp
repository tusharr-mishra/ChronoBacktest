#include "chrono/engine.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <thread>
#include <unordered_map>

namespace chrono {

Engine::Engine(const BacktestConfig& config)
    : config_(config), execution_sim_(config), risk_manager_(config) {}

BacktestResult Engine::run(std::span<const Bar> bars, IStrategy& strategy) {
  strategy.reset();
  risk_manager_.reset();

  Portfolio portfolio(config_.initial_cash);
  portfolio.reserve_history(bars.size());

  const std::size_t lookback = std::max<std::size_t>(config_.lookback_capacity, 1);
  std::vector<RingBuffer<Bar>> histories;
  std::vector<ATR> vol_estimators;
  std::vector<double> prior_volumes;
  std::vector<OrderEvent> resting_orders;
  std::vector<OrderEvent> next_resting_orders;
  std::vector<ExecutionResult> pending_execs;
  resting_orders.reserve(64);
  next_resting_orders.reserve(64);
  pending_execs.reserve(64);

  auto ensure_symbol_state = [&](SymbolId sym) {
    portfolio.ensure_symbol(sym);
    while (histories.size() <= sym) {
      histories.emplace_back(lookback);
      vol_estimators.emplace_back(14);
      prior_volumes.push_back(0.0);
    }
  };

  OrderId next_order_id = 1;
  std::size_t ambiguous_bar_count = 0;

  for (std::size_t i = 0; i < bars.size(); ++i) {
    const Bar& bar = bars[i];
    ensure_symbol_state(bar.symbol_id);

    // Phase A: evaluate pending orders created strictly on bars <= t-1.
    const double rel_vol =
        (vol_estimators[bar.symbol_id].ready() && bar.open > 1e-12)
            ? (vol_estimators[bar.symbol_id].value() / bar.open)
            : 0.0;
    const double causal_volume = prior_volumes[bar.symbol_id];

    // Fast path for the common single-order / market-order case; only run bracket
    // ambiguity resolution when both a Stop and a Limit order trigger on this bar.
    bool buy_stop_hit = false;
    bool buy_limit_hit = false;
    bool buy_stop_at_open = false;
    bool buy_limit_at_open = false;
    bool sell_stop_hit = false;
    bool sell_limit_hit = false;
    bool sell_stop_at_open = false;
    bool sell_limit_at_open = false;

    pending_execs.clear();
    for (const OrderEvent& pending : resting_orders) {
      if (pending.symbol_id != bar.symbol_id) {
        pending_execs.push_back({});
        continue;
      }
      const ExecutionResult exec =
          execution_sim_.try_fill(pending, bar, rel_vol, causal_volume);
      if (exec.fill.has_value()) {
        if (pending.side == Side::Buy) {
          if (pending.type == OrderType::Stop) {
            buy_stop_hit = true;
            buy_stop_at_open |= exec.triggered_at_open;
          } else if (pending.type == OrderType::Limit) {
            buy_limit_hit = true;
            buy_limit_at_open |= exec.triggered_at_open;
          }
        } else {
          if (pending.type == OrderType::Stop) {
            sell_stop_hit = true;
            sell_stop_at_open |= exec.triggered_at_open;
          } else if (pending.type == OrderType::Limit) {
            sell_limit_hit = true;
            sell_limit_at_open |= exec.triggered_at_open;
          }
        }
      }
      pending_execs.push_back(exec);
    }

    const bool buy_both = buy_stop_hit && buy_limit_hit;
    const bool sell_both = sell_stop_hit && sell_limit_hit;
    const bool buy_gap_resolved = buy_both && (buy_stop_at_open != buy_limit_at_open);
    const bool sell_gap_resolved = sell_both && (sell_stop_at_open != sell_limit_at_open);
    const bool buy_ambiguous = buy_both && !buy_gap_resolved;
    const bool sell_ambiguous = sell_both && !sell_gap_resolved;
    if (buy_ambiguous || sell_ambiguous) {
      ++ambiguous_bar_count;
    }

    next_resting_orders.clear();
    for (std::size_t idx = 0; idx < resting_orders.size(); ++idx) {
      OrderEvent& pending = resting_orders[idx];
      if (pending.symbol_id != bar.symbol_id) {
        next_resting_orders.push_back(pending);
        continue;
      }

      const bool is_oco_side =
          (pending.side == Side::Buy && buy_both) ||
          (pending.side == Side::Sell && sell_both);
      if (is_oco_side &&
          (pending.type == OrderType::Stop || pending.type == OrderType::Limit)) {
        const bool gap_resolved =
            (pending.side == Side::Buy) ? buy_gap_resolved : sell_gap_resolved;
        bool suppress = false;
        if (gap_resolved) {
          // Order of events is known from bar open: keep the gap-triggered leg and cancel the other.
          const bool stop_first =
              (pending.side == Side::Buy) ? buy_stop_at_open : sell_stop_at_open;
          suppress = stop_first ? (pending.type == OrderType::Limit)
                                : (pending.type == OrderType::Stop);
        } else {
          // OCO bracket tie-break: Pessimistic fills Stop first; Optimistic fills Limit first.
          suppress =
              (config_.intra_bar_tie_break == IntraBarTieBreak::Pessimistic)
                  ? (pending.type == OrderType::Limit)
                  : (pending.type == OrderType::Stop);
        }
        if (suppress) {
          continue;
        }
      }

      const ExecutionResult& exec = pending_execs[idx];
      if (exec.fill.has_value()) {
        portfolio.apply_fill(*exec.fill);
      }
      if (exec.keep_resting && exec.remaining_qty > 1e-12) {
        pending.quantity = exec.remaining_qty;
        next_resting_orders.push_back(pending);
      }
    }
    resting_orders.swap(next_resting_orders);

    // Phase B: mark portfolio to market at close, update causal history, run strategy.
    portfolio.mark_to_market(bar, true);
    histories[bar.symbol_id].push(bar);
    vol_estimators[bar.symbol_id].update(bar);
    prior_volumes[bar.symbol_id] = bar.volume;

    CausalContext ctx(bar,
                      histories[bar.symbol_id],
                      portfolio.position_qty(bar.symbol_id),
                      portfolio.equity(),
                      portfolio.cash(),
                      portfolio.current_drawdown());
    strategy.on_bar(ctx);

    // Risk-validate and queue newly emitted orders strictly for >= t+1.
    for (OrderEvent order : ctx.pending_orders()) {
      const RiskDecision decision = risk_manager_.validate(
          order, portfolio, bar.close, portfolio.current_drawdown());
      if (decision.approved && decision.adjusted_quantity > 0.0) {
        order.order_id = next_order_id++;
        order.quantity = decision.adjusted_quantity;
        resting_orders.push_back(order);
      }
    }
  }

  const PerformanceMetrics metrics = compute_metrics(
      portfolio.equity_curve(),
      portfolio.trades(),
      config_.initial_cash,
      portfolio.total_turnover(),
      portfolio.fills().size(),
      config_.bars_per_year,
      config_.annual_risk_free_rate);

  BacktestResult result{
      .portfolio = std::move(portfolio),
      .metrics = metrics,
      .fills = {},
      .trades = {},
      .equity_curve = {},
      .ambiguous_bar_count = ambiguous_bar_count,
  };
  result.fills = result.portfolio.fills();
  result.trades = result.portfolio.trades();
  result.equity_curve = result.portfolio.equity_curve();
  return result;
}

WalkForwardRunner::WalkForwardRunner(const WalkForwardConfig& config) : config_(config) {}

WalkForwardResult WalkForwardRunner::run(std::span<const Bar> bars,
                                         std::span<const StrategyParams> param_grid,
                                         const StrategyFactory& factory) const {
  WalkForwardResult wf_result{};
  if (bars.empty() || param_grid.empty() || config_.is_bars == 0 || config_.oos_bars == 0 ||
      config_.step_bars == 0) {
    return wf_result;
  }

  const std::size_t n_bars = bars.size();
  std::size_t fold_start = 0;
  std::size_t fold_idx = 0;

  while (fold_start + config_.is_bars + config_.oos_bars <= n_bars) {
    const std::size_t is_start = config_.anchored ? 0 : fold_start;
    const std::size_t is_end = fold_start + config_.is_bars;
    const std::size_t oos_start = is_end;
    const std::size_t oos_end = oos_start + config_.oos_bars;

    const std::span<const Bar> is_slice = bars.subspan(is_start, is_end - is_start);
    const std::span<const Bar> oos_slice = bars.subspan(oos_start, oos_end - oos_start);

    // Parallel lock-free IS grid search: each worker owns an isolated Engine & strategy.
    std::vector<PerformanceMetrics> grid_metrics(param_grid.size());
    const std::size_t hw = std::thread::hardware_concurrency();
    const std::size_t thread_count = std::min<std::size_t>(
        param_grid.size(),
        config_.num_threads > 0 ? config_.num_threads : std::max<std::size_t>(hw, 1));

    if (thread_count <= 1) {
      for (std::size_t p = 0; p < param_grid.size(); ++p) {
        Engine engine(config_.backtest_config);
        auto strat = factory(param_grid[p]);
        grid_metrics[p] = engine.run(is_slice, *strat).metrics;
      }
    } else {
      std::atomic<std::size_t> next_param{0};
      std::vector<std::jthread> workers;
      workers.reserve(thread_count);
      for (std::size_t t = 0; t < thread_count; ++t) {
        workers.emplace_back([&]() {
          while (true) {
            const std::size_t p = next_param.fetch_add(1, std::memory_order_relaxed);
            if (p >= param_grid.size()) {
              break;
            }
            Engine engine(config_.backtest_config);
            auto strat = factory(param_grid[p]);
            grid_metrics[p] = engine.run(is_slice, *strat).metrics;
          }
        });
      }
    }

    // Deterministic tie-break: strictly higher Sharpe, else lower index.
    std::size_t best_idx = 0;
    for (std::size_t p = 1; p < param_grid.size(); ++p) {
      if (grid_metrics[p].sharpe > grid_metrics[best_idx].sharpe) {
        best_idx = p;
      }
    }

    // Untouched OOS evaluation using the winning IS parameters.
    Engine oos_engine(config_.backtest_config);
    auto oos_strat = factory(param_grid[best_idx]);
    const BacktestResult oos_res = oos_engine.run(oos_slice, *oos_strat);

    WalkForwardFold fold{};
    fold.fold_index = fold_idx++;
    fold.is_start = is_start;
    fold.is_end = is_end;
    fold.oos_start = oos_start;
    fold.oos_end = oos_end;
    fold.best_params = param_grid[best_idx];
    fold.is_metrics = grid_metrics[best_idx];
    fold.oos_metrics = oos_res.metrics;
    fold.sharpe_decay = fold.is_metrics.sharpe - fold.oos_metrics.sharpe;
    wf_result.folds.push_back(fold);

    // Stitch OOS equity multiplicatively onto the running curve.
    const double base_eq = wf_result.stitched_oos_equity.empty()
                               ? config_.backtest_config.initial_cash
                               : wf_result.stitched_oos_equity.back().equity;
    const double scale =
        (config_.backtest_config.initial_cash > 1e-12)
            ? (base_eq / config_.backtest_config.initial_cash)
            : 1.0;

    for (const auto& pt : oos_res.equity_curve) {
      wf_result.stitched_oos_equity.push_back(EquityPoint{
          .timestamp = pt.timestamp,
          .equity = pt.equity * scale,
          .cash = pt.cash * scale,
          .drawdown = pt.drawdown,
      });
    }

    fold_start += config_.step_bars;
  }

  if (!wf_result.folds.empty()) {
    double sum_is_ret = 0.0;
    double sum_oos_ret = 0.0;
    double sum_decay = 0.0;
    for (const auto& f : wf_result.folds) {
      sum_is_ret += f.is_metrics.total_return;
      sum_oos_ret += f.oos_metrics.total_return;
      sum_decay += f.sharpe_decay;
    }
    const double denom = static_cast<double>(wf_result.folds.size());
    const double mean_is = sum_is_ret / denom;
    const double mean_oos = sum_oos_ret / denom;
    wf_result.walk_forward_efficiency = (std::abs(mean_is) > 1e-12) ? (mean_oos / mean_is) : 0.0;
    wf_result.mean_sharpe_decay = sum_decay / denom;
    wf_result.oos_aggregate_metrics = compute_metrics(
        wf_result.stitched_oos_equity,
        {},
        config_.backtest_config.initial_cash,
        0.0,
        0,
        config_.backtest_config.bars_per_year,
        config_.backtest_config.annual_risk_free_rate);
  }

  return wf_result;
}

}  // namespace chrono
