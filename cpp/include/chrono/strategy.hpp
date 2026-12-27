#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "chrono/events.hpp"
#include "chrono/indicators.hpp"
#include "chrono/ring_buffer.hpp"
#include "chrono/types.hpp"

namespace chrono {

// Strictly causal read-only view exposed to strategies at bar t.
// Strategies cannot access future bars or the full market vector.
class CausalContext {
 public:
  CausalContext(const Bar& current_bar,
                const RingBuffer<Bar>& history,
                double current_position_qty,
                double equity,
                double cash,
                double current_drawdown) noexcept
      : current_bar_(current_bar),
        history_(history),
        position_qty_(current_position_qty),
        equity_(equity),
        cash_(cash),
        current_drawdown_(current_drawdown) {}

  [[nodiscard]] const Bar& bar() const noexcept { return current_bar_; }
  [[nodiscard]] const RingBuffer<Bar>& history() const noexcept { return history_; }
  [[nodiscard]] double position_qty() const noexcept { return position_qty_; }
  [[nodiscard]] double equity() const noexcept { return equity_; }
  [[nodiscard]] double cash() const noexcept { return cash_; }
  [[nodiscard]] double current_drawdown() const noexcept { return current_drawdown_; }

  // Emits a causal order intent that the engine queues strictly for >= t+1.
  void submit_order(OrderType type,
                    Side side,
                    double quantity,
                    double limit_price = 0.0,
                    double stop_price = 0.0,
                    TimeInForce tif = TimeInForce::GTC) {
    if (quantity <= 0.0) {
      return;
    }
    OrderEvent order{};
    order.timestamp = current_bar_.timestamp;
    order.symbol_id = current_bar_.symbol_id;
    order.side = side;
    order.type = type;
    order.tif = tif;
    order.quantity = quantity;
    order.limit_price = limit_price;
    order.stop_price = stop_price;
    pending_orders_.push_back(order);
  }

  void submit_market(Side side, double quantity, TimeInForce tif = TimeInForce::GTC) {
    submit_order(OrderType::Market, side, quantity, 0.0, 0.0, tif);
  }

  void submit_limit(Side side,
                    double quantity,
                    double limit_price,
                    TimeInForce tif = TimeInForce::GTC) {
    submit_order(OrderType::Limit, side, quantity, limit_price, 0.0, tif);
  }

  void submit_stop(Side side,
                   double quantity,
                   double stop_price,
                   TimeInForce tif = TimeInForce::GTC) {
    submit_order(OrderType::Stop, side, quantity, 0.0, stop_price, tif);
  }

  [[nodiscard]] const std::vector<OrderEvent>& pending_orders() const noexcept {
    return pending_orders_;
  }

  void clear_pending() noexcept { pending_orders_.clear(); }

 private:
  const Bar& current_bar_;
  const RingBuffer<Bar>& history_;
  double position_qty_{0.0};
  double equity_{0.0};
  double cash_{0.0};
  double current_drawdown_{0.0};
  std::vector<OrderEvent> pending_orders_;
};

using BarView = CausalContext;

class IStrategy {
 public:
  virtual ~IStrategy() = default;
  virtual void on_bar(CausalContext& ctx) = 0;
  virtual void reset() = 0;
  [[nodiscard]] virtual std::string name() const = 0;
};

struct StrategyParams {
  std::size_t fast_period{10};
  std::size_t slow_period{30};
  std::size_t atr_period{14};
  std::size_t window{20};
  double entry_z{2.0};
  double exit_z{0.25};
  double atr_multiplier{2.0};
  double risk_per_trade{0.01};
  double base_quantity{10.0};
  SymbolId symbol_a{0};
  SymbolId symbol_b{1};
};

// 1. Dual EMA crossover with ATR volatility-scaled position sizing.
class DualEmaAtrStrategy final : public IStrategy {
 public:
  explicit DualEmaAtrStrategy(const StrategyParams& params = {});
  void on_bar(CausalContext& ctx) override;
  void reset() override;
  [[nodiscard]] std::string name() const override { return "DualEmaAtr"; }

 private:
  StrategyParams params_;
  EMA fast_ema_;
  EMA slow_ema_;
  ATR atr_;
  bool prev_bullish_{false};
  bool has_prev_state_{false};
};

// 2. Bollinger / Welford Z-score mean reversion.
class BollingerZScoreStrategy final : public IStrategy {
 public:
  explicit BollingerZScoreStrategy(const StrategyParams& params = {});
  void on_bar(CausalContext& ctx) override;
  void reset() override;
  [[nodiscard]] std::string name() const override { return "BollingerZScore"; }

 private:
  StrategyParams params_;
  RollingStats stats_;
};

// 3. N-bar Donchian channel breakout with ATR trailing stop.
class DonchianBreakoutStrategy final : public IStrategy {
 public:
  explicit DonchianBreakoutStrategy(const StrategyParams& params = {});
  void on_bar(CausalContext& ctx) override;
  void reset() override;
  [[nodiscard]] std::string name() const override { return "DonchianBreakout"; }

 private:
  StrategyParams params_;
  DonchianChannel channel_;
  ATR atr_;
  double trailing_stop_{0.0};
  bool has_prev_channel_{false};
  double prev_upper_{0.0};
  double prev_lower_{0.0};
};

// 4. Multi-symbol statistical pairs strategy using rolling OLS hedge ratio
//    and causal forward-fill on asynchronous timestamps.
class StatisticalPairsStrategy final : public IStrategy {
 public:
  explicit StatisticalPairsStrategy(const StrategyParams& params = {});
  void on_bar(CausalContext& ctx) override;
  void reset() override;
  [[nodiscard]] std::string name() const override { return "StatisticalPairs"; }

 private:
  StrategyParams params_;
  RingBuffer<double> prices_a_;
  RingBuffer<double> prices_b_;
  RollingStats spread_stats_;
  double last_a_{0.0};
  double last_b_{0.0};
  bool has_a_{false};
  bool has_b_{false};
  int regime_{0};  // -1 short spread, 0 flat, +1 long spread
};

}  // namespace chrono
