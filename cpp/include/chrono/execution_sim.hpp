#pragma once

#include <cstdint>
#include <optional>

#include "chrono/events.hpp"
#include "chrono/types.hpp"

namespace chrono {

struct ExecutionResult {
  std::optional<FillEvent> fill;
  bool keep_resting{false};
  double remaining_qty{0.0};
  bool triggered_at_open{false};
};

// Simulates next-bar fills with gap-aware Limit/Stop triggers, causal volume participation
// caps, tiered commission, and square-root market impact.
class ExecutionSimulator {
 public:
  explicit ExecutionSimulator(const BacktestConfig& config);

  // ref_volume must be a strictly causal volume estimate from bars <= t-1 so that
  // closing prints on bar t cannot retroactively resize or reprice opening fills.
  [[nodiscard]] ExecutionResult try_fill(const OrderEvent& order,
                                         const Bar& bar,
                                         double bar_volatility,
                                         double ref_volume) const noexcept;

  [[nodiscard]] double compute_fill_price(double ref_price,
                                          Side side,
                                          double fill_qty,
                                          double bar_volume,
                                          double volatility) const noexcept;

  [[nodiscard]] double compute_fee(double notional) const noexcept;

 private:
  double slippage_frac_{0.0};
  double impact_eta_{0.0};
  double participation_rate_{1.0};
  double fee_frac_{0.0};
  double min_fee_{0.0};
};

}  // namespace chrono
