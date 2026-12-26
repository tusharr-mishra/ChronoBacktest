#include "chrono/metrics.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace chrono {

PerformanceMetrics compute_metrics(std::span<const EquityPoint> equity_curve,
                                   std::span<const Trade> trades,
                                   double initial_cash,
                                   double total_turnover,
                                   std::size_t total_fills,
                                   double bars_per_year,
                                   double annual_risk_free_rate) {
  PerformanceMetrics m{};
  m.total_trades = trades.size();
  m.total_fills = total_fills;
  m.final_equity = equity_curve.empty() ? initial_cash : equity_curve.back().equity;

  if (initial_cash > 0.0) {
    m.total_return = (m.final_equity - initial_cash) / initial_cash;
    m.turnover = total_turnover / initial_cash;
  }

  // Trade statistics
  if (!trades.empty()) {
    double gross_profit = 0.0;
    double gross_loss = 0.0;
    std::size_t wins = 0;
    for (const auto& t : trades) {
      if (t.pnl > 0.0) {
        gross_profit += t.pnl;
        ++wins;
      } else if (t.pnl < 0.0) {
        gross_loss += std::abs(t.pnl);
      }
    }
    m.win_rate = static_cast<double>(wins) / static_cast<double>(trades.size());
    m.profit_factor = (gross_loss > 1e-12) ? (gross_profit / gross_loss)
                                           : (gross_profit > 0.0 ? 1e9 : 0.0);
  }

  if (equity_curve.size() < 2) {
    return m;
  }

  // Single-pass Welford stats for returns, downside deviation, and MDD.
  const std::size_t num_returns = equity_curve.size() - 1;
  const double rf_per_bar = annual_risk_free_rate / std::max(bars_per_year, 1.0);

  double mean = 0.0;
  double m2 = 0.0;
  double downside_sq_sum = 0.0;
  double peak = equity_curve.front().equity;
  double max_dd = 0.0;

  std::vector<double> returns;
  returns.reserve(num_returns);

  for (std::size_t i = 1; i < equity_curve.size(); ++i) {
    const double prev_eq = equity_curve[i - 1].equity;
    const double curr_eq = equity_curve[i].equity;
    const double ret = (prev_eq > 1e-12) ? ((curr_eq - prev_eq) / prev_eq) : 0.0;
    returns.push_back(ret);

    const double excess = ret - rf_per_bar;
    const double n = static_cast<double>(i);
    const double delta = excess - mean;
    mean += delta / n;
    m2 += delta * (excess - mean);

    if (excess < 0.0) {
      downside_sq_sum += excess * excess;
    }

    if (curr_eq > peak) {
      peak = curr_eq;
    }
    if (peak > 1e-12) {
      const double dd = (peak - curr_eq) / peak;
      if (dd > max_dd) {
        max_dd = dd;
      }
    }
  }

  m.max_drawdown = max_dd;

  const double years = static_cast<double>(num_returns) / std::max(bars_per_year, 1.0);
  if (years > 1e-9 && initial_cash > 0.0 && m.final_equity > 0.0) {
    m.cagr = std::pow(m.final_equity / initial_cash, 1.0 / years) - 1.0;
  }

  const double ann_factor = std::sqrt(std::max(bars_per_year, 1.0));
  if (num_returns >= 2) {
    const double std_dev = std::sqrt(std::max(0.0, m2 / static_cast<double>(num_returns - 1)));
    if (std_dev > 1e-12) {
      m.sharpe = (mean / std_dev) * ann_factor;
    }
    const double downside_dev = std::sqrt(downside_sq_sum / static_cast<double>(num_returns));
    if (downside_dev > 1e-12) {
      m.sortino = (mean / downside_dev) * ann_factor;
    }
  }

  if (m.max_drawdown > 1e-12) {
    m.calmar = m.cagr / m.max_drawdown;
  }

  // Historical VaR(95%) reported as a positive loss magnitude.
  const std::size_t var_idx =
      std::min(static_cast<std::size_t>(std::floor(0.05 * static_cast<double>(returns.size()))),
               returns.size() - 1);
  std::nth_element(returns.begin(),
                   returns.begin() + static_cast<std::ptrdiff_t>(var_idx),
                   returns.end());
  m.var_95 = std::max(0.0, -returns[var_idx]);

  return m;
}

}  // namespace chrono
