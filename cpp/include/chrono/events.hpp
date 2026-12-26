#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <variant>

#include "chrono/types.hpp"

namespace chrono {

struct MarketEvent {
  Bar bar;
};

struct SignalEvent {
  Timestamp timestamp{0};
  double target_strength{0.0};  // Signed conviction in [-1, 1] or target units depending on strategy
  double volatility{0.0};
  SymbolId symbol_id{0};
  Side side{Side::Buy};
  uint8_t reserved[3]{0, 0, 0};
};

// 48-byte flat layout avoids tail padding inside the event variant.
struct OrderEvent {
  Timestamp timestamp{0};
  OrderId order_id{0};
  double quantity{0.0};
  double limit_price{0.0};
  double stop_price{0.0};
  SymbolId symbol_id{0};
  Side side{Side::Buy};
  OrderType type{OrderType::Market};
  TimeInForce tif{TimeInForce::GTC};
  uint8_t reserved{0};
};
static_assert(sizeof(OrderEvent) == 48, "OrderEvent layout regressed beyond 48 bytes");

// 64-byte single-cache-line layout for hot execution loop dispatch.
struct FillEvent {
  Timestamp timestamp{0};
  OrderId order_id{0};
  double quantity{0.0};
  double fill_price{0.0};
  double fee{0.0};
  double slippage{0.0};
  double remaining_qty{0.0};
  SymbolId symbol_id{0};
  Side side{Side::Buy};
  uint8_t is_partial{0};
  uint16_t reserved{0};
};
static_assert(sizeof(FillEvent) == 64, "FillEvent layout regressed beyond 64 bytes");

using Event = std::variant<MarketEvent, SignalEvent, OrderEvent, FillEvent>;

// Zero-allocation fixed-capacity FIFO queue used inside the hot simulation loop.
template <std::size_t Capacity>
class EventQueue {
 public:
  static_assert(Capacity > 0, "EventQueue capacity must be positive");

  [[nodiscard]] bool empty() const noexcept { return count_ == 0; }
  [[nodiscard]] bool full() const noexcept { return count_ == Capacity; }
  [[nodiscard]] std::size_t size() const noexcept { return count_; }
  [[nodiscard]] static constexpr std::size_t capacity() noexcept { return Capacity; }

  bool push(const Event& event) noexcept {
    if (full()) {
      return false;
    }
    buffer_[tail_] = event;
    tail_ = (tail_ + 1) % Capacity;
    ++count_;
    return true;
  }

  [[nodiscard]] Event pop() noexcept {
    assert(!empty());
    Event event = buffer_[head_];
    head_ = (head_ + 1) % Capacity;
    --count_;
    return event;
  }

  [[nodiscard]] const Event& front() const noexcept {
    assert(!empty());
    return buffer_[head_];
  }

  void clear() noexcept {
    head_ = 0;
    tail_ = 0;
    count_ = 0;
  }

 private:
  std::array<Event, Capacity> buffer_{};
  std::size_t head_{0};
  std::size_t tail_{0};
  std::size_t count_{0};
};

}  // namespace chrono
