#pragma once

#include <cstdint>
#include <string>

namespace chrono {

using Timestamp = int64_t;  // Unix epoch nanoseconds
using SymbolId = uint32_t;
using OrderId = uint64_t;

enum class Side : int8_t {
  Buy = 1,
  Sell = -1,
};

enum class OrderType : uint8_t {
  Market = 0,
  Limit = 1,
  Stop = 2,
};

enum class TimeInForce : uint8_t {
  IOC = 0,  // Immediate-or-Cancel: unfilled remainder is dropped on the execution bar
  GTC = 1,  // Good-Til-Cancelled: unfilled remainder carries forward to subsequent bars
};

enum class IntraBarTieBreak : uint8_t {
  Pessimistic = 0,  // When stop and target both trigger inside the same bar, fill stop first
  Optimistic = 1,   // When stop and target both trigger inside the same bar, fill target first
};

// Fields ordered largest-to-smallest alignment to keep Bar at 56 bytes (no hidden padding).
struct Bar {
  Timestamp timestamp{0};
  double open{0.0};
  double high{0.0};
  double low{0.0};
  double close{0.0};
  double volume{0.0};
  SymbolId symbol_id{0};
  uint32_t reserved{0};
};
static_assert(sizeof(Bar) == 56, "Bar layout regressed beyond 56 bytes");

struct Order {
  OrderId id{0};
  Timestamp created_at{0};
  double quantity{0.0};
  double limit_price{0.0};
  double stop_price{0.0};
  SymbolId symbol_id{0};
  Side side{Side::Buy};
  OrderType type{OrderType::Market};
  TimeInForce tif{TimeInForce::GTC};
  uint8_t reserved{0};
};

struct Fill {
  OrderId order_id{0};
  Timestamp timestamp{0};
  double quantity{0.0};
  double price{0.0};
  double fee{0.0};
  double slippage{0.0};
  SymbolId symbol_id{0};
  Side side{Side::Buy};
  uint8_t reserved[3]{0, 0, 0};
};

struct Trade {
  Timestamp entry_time{0};
  Timestamp exit_time{0};
  double entry_price{0.0};
  double exit_price{0.0};
  double quantity{0.0};
  double pnl{0.0};
  double fees{0.0};
  SymbolId symbol_id{0};
  Side side{Side::Buy};
  uint8_t reserved[3]{0, 0, 0};
};

struct BacktestConfig {
  double initial_cash{100'000.0};
  double slippage_bps{1.0};
  double impact_eta{0.1};
  double participation_rate{0.10};
  double fee_bps{1.0};
  double min_fee{0.0};
  double max_leverage{2.0};
  double max_drawdown_limit{0.25};
  double risk_per_trade{0.01};
  double bars_per_year{252.0};
  double annual_risk_free_rate{0.0};
  uint32_t lookback_capacity{256};
  bool allow_shorting{true};
  IntraBarTieBreak intra_bar_tie_break{IntraBarTieBreak::Pessimistic};
};

struct EquityPoint {
  Timestamp timestamp{0};
  double equity{0.0};
  double cash{0.0};
  double drawdown{0.0};
};

struct SymbolMeta {
  SymbolId id{0};
  std::string ticker;
};

}  // namespace chrono
