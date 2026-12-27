#include "chrono/execution_sim.hpp"

#include <algorithm>
#include <cmath>

namespace chrono {

ExecutionSimulator::ExecutionSimulator(const BacktestConfig& config)
    : slippage_frac_(config.slippage_bps * 1e-4),
      impact_eta_(config.impact_eta),
      participation_rate_(config.participation_rate),
      fee_frac_(config.fee_bps * 1e-4),
      min_fee_(config.min_fee) {}

double ExecutionSimulator::compute_fill_price(double ref_price,
                                              Side side,
                                              double fill_qty,
                                              double bar_volume,
                                              double volatility) const noexcept {
  const double safe_vol = std::max(bar_volume, 1.0);
  const double impact = impact_eta_ * std::max(volatility, 0.0) * std::sqrt(std::abs(fill_qty) / safe_vol);
  const double sign = static_cast<double>(static_cast<int8_t>(side));
  const double raw_price = ref_price * (1.0 + sign * (slippage_frac_ + impact));
  return std::max(raw_price, 1e-8);
}

double ExecutionSimulator::compute_fee(double notional) const noexcept {
  return std::max(min_fee_, std::abs(notional) * fee_frac_);
}

ExecutionResult ExecutionSimulator::try_fill(const OrderEvent& order,
                                             const Bar& bar,
                                             double bar_volatility,
                                             double ref_volume) const noexcept {
  ExecutionResult result{};
  if (order.quantity <= 0.0 || order.symbol_id != bar.symbol_id) {
    result.keep_resting = (order.quantity > 0.0);
    result.remaining_qty = order.quantity;
    return result;
  }

  bool triggered = false;
  bool triggered_at_open = false;
  double ref_price = bar.open;

  switch (order.type) {
    case OrderType::Market:
      triggered = true;
      triggered_at_open = true;
      ref_price = bar.open;
      break;
    case OrderType::Limit:
      if (order.side == Side::Buy) {
        if (bar.open <= order.limit_price) {
          triggered = true;
          triggered_at_open = true;
          ref_price = bar.open;  // Gap-down fills at the favorable open.
        } else if (bar.low <= order.limit_price) {
          triggered = true;
          ref_price = order.limit_price;
        }
      } else {
        if (bar.open >= order.limit_price) {
          triggered = true;
          triggered_at_open = true;
          ref_price = bar.open;  // Gap-up fills at the favorable open.
        } else if (bar.high >= order.limit_price) {
          triggered = true;
          ref_price = order.limit_price;
        }
      }
      break;
    case OrderType::Stop:
      if (order.side == Side::Buy) {
        if (bar.open >= order.stop_price) {
          triggered = true;
          triggered_at_open = true;
          ref_price = bar.open;  // Gap-up stop executes at open.
        } else if (bar.high >= order.stop_price) {
          triggered = true;
          ref_price = order.stop_price;
        }
      } else {
        if (bar.open <= order.stop_price) {
          triggered = true;
          triggered_at_open = true;
          ref_price = bar.open;  // Gap-down stop executes at open.
        } else if (bar.low <= order.stop_price) {
          triggered = true;
          ref_price = order.stop_price;
        }
      }
      break;
  }

  if (!triggered) {
    result.keep_resting = (order.tif == TimeInForce::GTC);
    result.remaining_qty = result.keep_resting ? order.quantity : 0.0;
    return result;
  }

  // Size the participation cap and market impact from causal prior-bar volume
  // so end-of-bar prints cannot leak into opening fills.
  const double causal_vol = std::max(0.0, ref_volume);
  const double max_fill_qty = std::max(0.0, participation_rate_ * causal_vol);
  if (max_fill_qty <= 0.0) {
    result.keep_resting = (order.tif == TimeInForce::GTC);
    result.remaining_qty = result.keep_resting ? order.quantity : 0.0;
    return result;
  }

  const double fill_qty = std::min(order.quantity, max_fill_qty);
  const double remaining = order.quantity - fill_qty;
  const double fill_price =
      compute_fill_price(ref_price, order.side, fill_qty, causal_vol, bar_volatility);
  const double fee = compute_fee(fill_qty * fill_price);

  FillEvent fill{};
  fill.timestamp = bar.timestamp;
  fill.order_id = order.order_id;
  fill.quantity = fill_qty;
  fill.fill_price = fill_price;
  fill.fee = fee;
  fill.slippage = std::abs(fill_price - ref_price) * fill_qty;
  fill.remaining_qty = (order.tif == TimeInForce::GTC) ? remaining : 0.0;
  fill.symbol_id = order.symbol_id;
  fill.side = order.side;
  fill.is_partial = (remaining > 1e-12) ? 1 : 0;

  result.fill = fill;
  result.keep_resting = (order.tif == TimeInForce::GTC && remaining > 1e-12);
  result.remaining_qty = result.keep_resting ? remaining : 0.0;
  result.triggered_at_open = triggered_at_open;
  return result;
}

}  // namespace chrono
