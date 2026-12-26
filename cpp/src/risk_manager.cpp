#include "chrono/risk_manager.hpp"

#include <algorithm>
#include <cmath>

#include "chrono/portfolio.hpp"

namespace chrono {

RiskManager::RiskManager(const BacktestConfig& config)
    : max_leverage_(config.max_leverage),
      max_drawdown_limit_(config.max_drawdown_limit),
      risk_per_trade_(config.risk_per_trade),
      fee_frac_(config.fee_bps * 1e-4),
      allow_shorting_(config.allow_shorting) {}

double RiskManager::size_by_atr(double equity, double atr, double atr_multiplier) const noexcept {
  if (equity <= 0.0 || atr <= 1e-12 || atr_multiplier <= 1e-12) {
    return 0.0;
  }
  const double dollar_risk = equity * risk_per_trade_;
  return dollar_risk / (atr * atr_multiplier);
}

RiskDecision RiskManager::validate(const OrderEvent& order,
                                   const Portfolio& portfolio,
                                   double mark_price,
                                   double current_drawdown) const noexcept {
  if (order.quantity <= 0.0 || mark_price <= 0.0) {
    return {false, 0.0, "invalid_order"};
  }

  if (current_drawdown >= max_drawdown_limit_) {
    kill_switch_tripped_ = true;
  }

  const double current_qty = portfolio.position_qty(order.symbol_id);
  const double signed_delta =
      static_cast<double>(static_cast<int8_t>(order.side)) * order.quantity;
  const double new_qty = current_qty + signed_delta;

  // Risk-reducing orders remain allowed even after the drawdown kill switch trips.
  const bool reduces_exposure = std::abs(new_qty) < std::abs(current_qty);
  if (kill_switch_tripped_ && !reduces_exposure) {
    return {false, 0.0, "drawdown_kill_switch"};
  }

  if (!allow_shorting_ && new_qty < -1e-12) {
    return {false, 0.0, "shorting_disabled"};
  }

  if (reduces_exposure) {
    return {true, order.quantity, "ok"};
  }

  const double equity = portfolio.equity();
  if (equity <= 0.0) {
    return {false, 0.0, "insufficient_equity"};
  }

  // Cash check for spot-like unlevered buys when max_leverage <= 1.0.
  const double est_notional = order.quantity * mark_price;
  const double est_fee = est_notional * fee_frac_;
  if (order.side == Side::Buy && max_leverage_ <= 1.0 + 1e-12) {
    if (est_notional + est_fee > portfolio.cash() + 1e-9) {
      return {false, 0.0, "insufficient_cash"};
    }
  }

  // Leverage cap across the entire portfolio.
  const double current_gross = portfolio.gross_exposure();
  const double old_sym_abs = std::abs(current_qty) * mark_price;
  const double new_sym_abs = std::abs(new_qty) * mark_price;
  const double projected_gross = current_gross - old_sym_abs + new_sym_abs;
  const double max_gross = equity * max_leverage_;

  if (projected_gross > max_gross + 1e-9) {
    return {false, 0.0, "max_leverage_exceeded"};
  }

  return {true, order.quantity, "ok"};
}

}  // namespace chrono
