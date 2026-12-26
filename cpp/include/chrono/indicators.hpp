#pragma once

#include <cstddef>
#include <deque>
#include <vector>

#include "chrono/ring_buffer.hpp"
#include "chrono/types.hpp"

namespace chrono {

class SMA {
 public:
  explicit SMA(std::size_t period);

  double update(double value) noexcept;
  void reset() noexcept;

  [[nodiscard]] bool ready() const noexcept { return window_.size() == period_; }
  [[nodiscard]] double value() const noexcept { return mean_; }
  [[nodiscard]] std::size_t period() const noexcept { return period_; }

 private:
  std::size_t period_{0};
  RingBuffer<double> window_;
  double sum_{0.0};
  double mean_{0.0};
};

class EMA {
 public:
  explicit EMA(std::size_t period);

  double update(double value) noexcept;
  void reset() noexcept;

  [[nodiscard]] bool ready() const noexcept { return count_ >= period_; }
  [[nodiscard]] double value() const noexcept { return ema_; }
  [[nodiscard]] std::size_t period() const noexcept { return period_; }

 private:
  std::size_t period_{0};
  double alpha_{0.0};
  std::size_t count_{0};
  double seed_sum_{0.0};
  double ema_{0.0};
};

class ATR {
 public:
  explicit ATR(std::size_t period);

  double update(const Bar& bar) noexcept;
  void reset() noexcept;

  [[nodiscard]] bool ready() const noexcept { return count_ >= period_; }
  [[nodiscard]] double value() const noexcept { return atr_; }
  [[nodiscard]] std::size_t period() const noexcept { return period_; }

 private:
  std::size_t period_{0};
  std::size_t count_{0};
  double prev_close_{0.0};
  bool has_prev_close_{false};
  double tr_sum_{0.0};
  double atr_{0.0};
};

// Sliding-window variance/std using Welford's online update with periodic exact
// recomputation safeguards against catastrophic cancellation on eviction.
class RollingStats {
 public:
  explicit RollingStats(std::size_t period);

  void update(double value) noexcept;
  void reset() noexcept;

  [[nodiscard]] bool ready() const noexcept { return window_.size() == period_; }
  [[nodiscard]] double mean() const noexcept { return mean_; }
  [[nodiscard]] double variance(bool sample = false) const noexcept;
  [[nodiscard]] double stddev(bool sample = false) const noexcept;
  [[nodiscard]] std::size_t period() const noexcept { return period_; }

 private:
  void recompute_exact() noexcept;

  std::size_t period_{0};
  RingBuffer<double> window_;
  double mean_{0.0};
  double m2_{0.0};
  std::size_t updates_since_recompute_{0};
};

class RSI {
 public:
  explicit RSI(std::size_t period);

  double update(double close) noexcept;
  void reset() noexcept;

  [[nodiscard]] bool ready() const noexcept { return count_ >= period_; }
  [[nodiscard]] double value() const noexcept { return rsi_; }
  [[nodiscard]] std::size_t period() const noexcept { return period_; }

 private:
  std::size_t period_{0};
  std::size_t count_{0};
  double prev_close_{0.0};
  bool has_prev_{false};
  double gain_sum_{0.0};
  double loss_sum_{0.0};
  double avg_gain_{0.0};
  double avg_loss_{0.0};
  double rsi_{50.0};
};

// Monotonic-deque Donchian channel gives amortized O(1) rolling high/low.
class DonchianChannel {
 public:
  explicit DonchianChannel(std::size_t period);

  void update(double high, double low);
  void reset() noexcept;

  [[nodiscard]] bool ready() const noexcept { return count_ >= period_; }
  [[nodiscard]] double upper() const noexcept;
  [[nodiscard]] double lower() const noexcept;
  [[nodiscard]] double mid() const noexcept;
  [[nodiscard]] std::size_t period() const noexcept { return period_; }

 private:
  struct Entry {
    std::size_t index{0};
    double value{0.0};
  };

  std::size_t period_{0};
  std::size_t index_{0};
  std::size_t count_{0};
  std::deque<Entry> max_deque_;
  std::deque<Entry> min_deque_;
};

}  // namespace chrono
