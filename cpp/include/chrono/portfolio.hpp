#pragma once

#include <cstddef>
#include <vector>

#include "chrono/events.hpp"
#include "chrono/types.hpp"

namespace chrono {

struct Position {
  double quantity{0.0};
  double avg_entry_price{0.0};
  double last_price{0.0};
  double realized_pnl{0.0};
  double unrealized_pnl{0.0};
  double total_fees{0.0};
  Timestamp entry_time{0};
};

// Contiguous symbol-indexed portfolio accounting engine.
// Invariant: cash + sum(position.quantity * position.last_price) == equity.
class Portfolio {
 public:
  explicit Portfolio(double initial_cash, std::size_t num_symbols = 16);

  void ensure_symbol(SymbolId symbol_id);
  void apply_fill(const FillEvent& fill);
  void mark_to_market(const Bar& bar, bool record_curve = true);
  void reset(double initial_cash);

  [[nodiscard]] double cash() const noexcept { return cash_; }
  [[nodiscard]] double equity() const noexcept { return equity_; }
  [[nodiscard]] double peak_equity() const noexcept { return peak_equity_; }
  [[nodiscard]] double current_drawdown() const noexcept { return current_drawdown_; }
  [[nodiscard]] double total_realized_pnl() const noexcept { return total_realized_pnl_; }
  [[nodiscard]] double total_unrealized_pnl() const noexcept;
  [[nodiscard]] double total_fees() const noexcept { return total_fees_; }
  [[nodiscard]] double total_turnover() const noexcept { return total_turnover_; }
  [[nodiscard]] double gross_exposure() const noexcept;
  [[nodiscard]] double market_value() const noexcept;

  [[nodiscard]] const Position& position(SymbolId symbol_id) const noexcept;
  [[nodiscard]] double position_qty(SymbolId symbol_id) const noexcept;

  [[nodiscard]] const std::vector<Fill>& fills() const noexcept { return fills_; }
  [[nodiscard]] const std::vector<Trade>& trades() const noexcept { return trades_; }
  [[nodiscard]] const std::vector<EquityPoint>& equity_curve() const noexcept {
    return equity_curve_;
  }

  void reserve_history(std::size_t bar_count);

 private:
  void recompute_equity() noexcept;

  double initial_cash_{0.0};
  double cash_{0.0};
  double equity_{0.0};
  double peak_equity_{0.0};
  double current_drawdown_{0.0};
  double total_realized_pnl_{0.0};
  double total_fees_{0.0};
  double total_turnover_{0.0};

  std::vector<Position> positions_;
  std::vector<Fill> fills_;
  std::vector<Trade> trades_;
  std::vector<EquityPoint> equity_curve_;
};

}  // namespace chrono
