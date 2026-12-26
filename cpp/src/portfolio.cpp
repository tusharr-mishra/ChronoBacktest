#include "chrono/portfolio.hpp"

#include <algorithm>
#include <cmath>

namespace chrono {

Portfolio::Portfolio(double initial_cash, std::size_t num_symbols)
    : initial_cash_(initial_cash),
      cash_(initial_cash),
      equity_(initial_cash),
      peak_equity_(initial_cash),
      positions_(std::max<std::size_t>(num_symbols, 1)) {}

void Portfolio::ensure_symbol(SymbolId symbol_id) {
  if (symbol_id >= positions_.size()) {
    positions_.resize(static_cast<std::size_t>(symbol_id) + 1);
  }
}

void Portfolio::reserve_history(std::size_t bar_count) {
  equity_curve_.reserve(bar_count);
}

void Portfolio::reset(double initial_cash) {
  initial_cash_ = initial_cash;
  cash_ = initial_cash;
  equity_ = initial_cash;
  peak_equity_ = initial_cash;
  current_drawdown_ = 0.0;
  total_realized_pnl_ = 0.0;
  total_fees_ = 0.0;
  total_turnover_ = 0.0;
  for (auto& pos : positions_) {
    pos = Position{};
  }
  fills_.clear();
  trades_.clear();
  equity_curve_.clear();
}

void Portfolio::apply_fill(const FillEvent& fill) {
  ensure_symbol(fill.symbol_id);
  Position& pos = positions_[fill.symbol_id];

  const double sign = static_cast<double>(static_cast<int8_t>(fill.side));
  const double signed_qty = sign * fill.quantity;
  const double notional = fill.quantity * fill.fill_price;

  // Cash always moves by -signed_qty * fill_price - fee.
  cash_ -= (signed_qty * fill.fill_price) + fill.fee;
  total_fees_ += fill.fee;
  total_turnover_ += notional;
  pos.total_fees += fill.fee;
  pos.last_price = fill.fill_price;

  const double old_qty = pos.quantity;
  if (std::abs(old_qty) < 1e-12) {
    pos.quantity = signed_qty;
    pos.avg_entry_price = fill.fill_price;
    pos.entry_time = fill.timestamp;
  } else if ((old_qty > 0.0 && signed_qty > 0.0) || (old_qty < 0.0 && signed_qty < 0.0)) {
    const double new_abs = std::abs(old_qty) + fill.quantity;
    pos.avg_entry_price =
        (std::abs(old_qty) * pos.avg_entry_price + fill.quantity * fill.fill_price) / new_abs;
    pos.quantity = old_qty + signed_qty;
  } else {
    // Closing or reversing an existing position realizes PnL on the closed quantity.
    const double closed_qty = std::min(std::abs(old_qty), fill.quantity);
    const double old_sign = (old_qty > 0.0) ? 1.0 : -1.0;
    const double realized = closed_qty * (fill.fill_price - pos.avg_entry_price) * old_sign;
    pos.realized_pnl += realized;
    total_realized_pnl_ += realized;

    Trade trade{};
    trade.entry_time = pos.entry_time;
    trade.exit_time = fill.timestamp;
    trade.entry_price = pos.avg_entry_price;
    trade.exit_price = fill.fill_price;
    trade.quantity = closed_qty;
    trade.pnl = realized - fill.fee;
    trade.fees = fill.fee;
    trade.symbol_id = fill.symbol_id;
    trade.side = (old_qty > 0.0) ? Side::Buy : Side::Sell;
    trades_.push_back(trade);

    const double remaining_signed = old_qty + signed_qty;
    if (std::abs(remaining_signed) < 1e-12) {
      pos.quantity = 0.0;
      pos.avg_entry_price = 0.0;
      pos.entry_time = 0;
    } else if ((remaining_signed > 0.0) != (old_qty > 0.0)) {
      pos.quantity = remaining_signed;
      pos.avg_entry_price = fill.fill_price;
      pos.entry_time = fill.timestamp;
    } else {
      pos.quantity = remaining_signed;
    }
  }

  pos.unrealized_pnl = (pos.quantity == 0.0)
                           ? 0.0
                           : pos.quantity * (pos.last_price - pos.avg_entry_price);

  Fill record{};
  record.order_id = fill.order_id;
  record.timestamp = fill.timestamp;
  record.quantity = fill.quantity;
  record.price = fill.fill_price;
  record.fee = fill.fee;
  record.slippage = fill.slippage;
  record.symbol_id = fill.symbol_id;
  record.side = fill.side;
  fills_.push_back(record);

  recompute_equity();
}

void Portfolio::mark_to_market(const Bar& bar, bool record_curve) {
  ensure_symbol(bar.symbol_id);
  Position& pos = positions_[bar.symbol_id];
  pos.last_price = bar.close;
  pos.unrealized_pnl =
      (std::abs(pos.quantity) < 1e-12) ? 0.0 : pos.quantity * (bar.close - pos.avg_entry_price);

  recompute_equity();

  if (record_curve) {
    equity_curve_.push_back(EquityPoint{
        .timestamp = bar.timestamp,
        .equity = equity_,
        .cash = cash_,
        .drawdown = current_drawdown_,
    });
  }
}

void Portfolio::recompute_equity() noexcept {
  double mv = 0.0;
  for (const auto& pos : positions_) {
    mv += pos.quantity * pos.last_price;
  }
  equity_ = cash_ + mv;
  if (equity_ > peak_equity_) {
    peak_equity_ = equity_;
  }
  current_drawdown_ =
      (peak_equity_ > 0.0) ? std::max(0.0, (peak_equity_ - equity_) / peak_equity_) : 0.0;
}

double Portfolio::total_unrealized_pnl() const noexcept {
  double sum = 0.0;
  for (const auto& pos : positions_) {
    sum += pos.unrealized_pnl;
  }
  return sum;
}

double Portfolio::gross_exposure() const noexcept {
  double sum = 0.0;
  for (const auto& pos : positions_) {
    sum += std::abs(pos.quantity * pos.last_price);
  }
  return sum;
}

double Portfolio::market_value() const noexcept {
  double sum = 0.0;
  for (const auto& pos : positions_) {
    sum += pos.quantity * pos.last_price;
  }
  return sum;
}

const Position& Portfolio::position(SymbolId symbol_id) const noexcept {
  static const Position kEmpty{};
  if (symbol_id >= positions_.size()) {
    return kEmpty;
  }
  return positions_[symbol_id];
}

double Portfolio::position_qty(SymbolId symbol_id) const noexcept {
  if (symbol_id >= positions_.size()) {
    return 0.0;
  }
  return positions_[symbol_id].quantity;
}

}  // namespace chrono
