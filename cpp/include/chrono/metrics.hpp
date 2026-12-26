#pragma once

#include <cstddef>
#include <span>

#include "chrono/types.hpp"

namespace chrono {

struct PerformanceMetrics {
  double total_return{0.0};
  double cagr{0.0};
  double sharpe{0.0};
  double sortino{0.0};
  double max_drawdown{0.0};
  double calmar{0.0};
  double profit_factor{0.0};
  double win_rate{0.0};
  double var_95{0.0};
  double turnover{0.0};
  double final_equity{0.0};
  std::size_t total_trades{0};
  std::size_t total_fills{0};
};

// Single-pass O(N) performance & risk metrics (VaR sorts returns once in O(N log N)).
[[nodiscard]] PerformanceMetrics compute_metrics(std::span<const EquityPoint> equity_curve,
                                                 std::span<const Trade> trades,
                                                 double initial_cash,
                                                 double total_turnover,
                                                 std::size_t total_fills,
                                                 double bars_per_year = 252.0,
                                                 double annual_risk_free_rate = 0.0);

}  // namespace chrono
