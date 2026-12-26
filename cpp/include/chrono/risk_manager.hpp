#pragma once

#include <cstdint>

#include "chrono/events.hpp"
#include "chrono/types.hpp"

namespace chrono {

class Portfolio;

struct RiskDecision {
  bool approved{false};
  double adjusted_quantity{0.0};
  const char* reason{"ok"};
};

// Pre-trade risk gate enforcing cash/margin sufficiency, leverage caps,
// ATR volatility sizing, and a max-drawdown kill switch.
class RiskManager {
 public:
  explicit RiskManager(const BacktestConfig& config);

  [[nodiscard]] RiskDecision validate(const OrderEvent& order,
                                      const Portfolio& portfolio,
                                      double mark_price,
                                      double current_drawdown) const noexcept;

  [[nodiscard]] double size_by_atr(double equity,
                                   double atr,
                                   double atr_multiplier = 2.0) const noexcept;

  [[nodiscard]] bool kill_switch_tripped() const noexcept { return kill_switch_tripped_; }
  void reset() noexcept { kill_switch_tripped_ = false; }

 private:
  double max_leverage_{2.0};
  double max_drawdown_limit_{0.25};
  double risk_per_trade_{0.01};
  double fee_frac_{0.0};
  bool allow_shorting_{true};
  mutable bool kill_switch_tripped_{false};
};

}  // namespace chrono
