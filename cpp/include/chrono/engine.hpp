#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <span>
#include <vector>

#include "chrono/events.hpp"
#include "chrono/execution_sim.hpp"
#include "chrono/metrics.hpp"
#include "chrono/portfolio.hpp"
#include "chrono/risk_manager.hpp"
#include "chrono/ring_buffer.hpp"
#include "chrono/strategy.hpp"
#include "chrono/types.hpp"

namespace chrono {

struct BacktestResult {
  Portfolio portfolio;
  PerformanceMetrics metrics;
  std::vector<Fill> fills;
  std::vector<Trade> trades;
  std::vector<EquityPoint> equity_curve;
  std::size_t ambiguous_bar_count{0};
};

// Two-phase deterministic event-driven backtest engine.
// Phase A (bar t): evaluates resting/pending orders created at <= t-1.
// Phase B (bar t): marks portfolio to market at close, invokes strategy, validates risk,
//                  and queues any new OrderEvents strictly for execution on >= t+1.
class Engine {
 public:
  explicit Engine(const BacktestConfig& config = {});

  [[nodiscard]] BacktestResult run(std::span<const Bar> bars, IStrategy& strategy);

 private:
  BacktestConfig config_;
  ExecutionSimulator execution_sim_;
  RiskManager risk_manager_;
};

struct WalkForwardConfig {
  std::size_t is_bars{252};
  std::size_t oos_bars{63};
  std::size_t step_bars{63};
  bool anchored{false};
  std::size_t num_threads{0};  // 0 = std::thread::hardware_concurrency()
  BacktestConfig backtest_config{};
};

struct WalkForwardFold {
  std::size_t fold_index{0};
  std::size_t is_start{0};
  std::size_t is_end{0};   // exclusive
  std::size_t oos_start{0};
  std::size_t oos_end{0};  // exclusive
  StrategyParams best_params{};
  PerformanceMetrics is_metrics{};
  PerformanceMetrics oos_metrics{};
  double sharpe_decay{0.0};  // is_sharpe - oos_sharpe
};

struct WalkForwardResult {
  std::vector<WalkForwardFold> folds;
  std::vector<EquityPoint> stitched_oos_equity;
  PerformanceMetrics oos_aggregate_metrics{};
  double walk_forward_efficiency{0.0};  // mean(OOS return) / mean(IS return)
  double mean_sharpe_decay{0.0};
};

using StrategyFactory = std::function<std::unique_ptr<IStrategy>(const StrategyParams&)>;

class WalkForwardRunner {
 public:
  explicit WalkForwardRunner(const WalkForwardConfig& config = {});

  [[nodiscard]] WalkForwardResult run(std::span<const Bar> bars,
                                      std::span<const StrategyParams> param_grid,
                                      const StrategyFactory& factory) const;

 private:
  WalkForwardConfig config_;
};

}  // namespace chrono
