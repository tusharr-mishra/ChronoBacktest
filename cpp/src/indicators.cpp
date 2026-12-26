#include "chrono/indicators.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace chrono {

namespace {

void require_positive_period(std::size_t period, const char* name) {
  if (period == 0) {
    throw std::invalid_argument(std::string(name) + " period must be positive");
  }
}

}  // namespace

SMA::SMA(std::size_t period) : period_(period), window_(period) {
  require_positive_period(period, "SMA");
}

double SMA::update(double value) noexcept {
  if (window_.full()) {
    sum_ -= window_.oldest();
  }
  window_.push(value);
  sum_ += value;
  mean_ = sum_ / static_cast<double>(window_.size());
  return mean_;
}

void SMA::reset() noexcept {
  window_.clear();
  sum_ = 0.0;
  mean_ = 0.0;
}

EMA::EMA(std::size_t period)
    : period_(period), alpha_(2.0 / (static_cast<double>(period) + 1.0)) {
  require_positive_period(period, "EMA");
}

double EMA::update(double value) noexcept {
  ++count_;
  if (count_ < period_) {
    seed_sum_ += value;
    ema_ = seed_sum_ / static_cast<double>(count_);
    return ema_;
  }
  if (count_ == period_) {
    seed_sum_ += value;
    ema_ = seed_sum_ / static_cast<double>(period_);
    return ema_;
  }
  ema_ = alpha_ * value + (1.0 - alpha_) * ema_;
  return ema_;
}

void EMA::reset() noexcept {
  count_ = 0;
  seed_sum_ = 0.0;
  ema_ = 0.0;
}

ATR::ATR(std::size_t period) : period_(period) {
  require_positive_period(period, "ATR");
}

double ATR::update(const Bar& bar) noexcept {
  double tr = bar.high - bar.low;
  if (has_prev_close_) {
    const double hc = std::abs(bar.high - prev_close_);
    const double lc = std::abs(bar.low - prev_close_);
    tr = std::max({tr, hc, lc});
  }
  prev_close_ = bar.close;
  has_prev_close_ = true;

  ++count_;
  if (count_ <= period_) {
    tr_sum_ += tr;
    atr_ = tr_sum_ / static_cast<double>(count_);
    return atr_;
  }

  // Wilder's smoothing keeps ATR causal and O(1).
  atr_ = ((atr_ * static_cast<double>(period_ - 1)) + tr) / static_cast<double>(period_);
  return atr_;
}

void ATR::reset() noexcept {
  count_ = 0;
  prev_close_ = 0.0;
  has_prev_close_ = false;
  tr_sum_ = 0.0;
  atr_ = 0.0;
}

RollingStats::RollingStats(std::size_t period) : period_(period), window_(period) {
  require_positive_period(period, "RollingStats");
}

void RollingStats::update(double value) noexcept {
  if (!window_.full()) {
    // Standard Welford online update during warmup.
    window_.push(value);
    const double n = static_cast<double>(window_.size());
    const double delta = value - mean_;
    mean_ += delta / n;
    const double delta2 = value - mean_;
    m2_ += delta * delta2;
    return;
  }

  const double old_value = window_.oldest();
  window_.push(value);

  // Sliding Welford update avoids sum-of-squares cancellation on large offsets.
  const double n = static_cast<double>(period_);
  const double old_mean = mean_;
  const double new_mean = old_mean + (value - old_value) / n;
  m2_ += (value - old_value) * ((value - new_mean) + (old_value - old_mean));
  mean_ = new_mean;

  // Guard against floating-point drift over millions of bars.
  ++updates_since_recompute_;
  if (m2_ < 0.0 || updates_since_recompute_ >= 4096) {
    recompute_exact();
  }
}

void RollingStats::recompute_exact() noexcept {
  const std::size_t n = window_.size();
  if (n == 0) {
    mean_ = 0.0;
    m2_ = 0.0;
    updates_since_recompute_ = 0;
    return;
  }
  double m = 0.0;
  double s = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    const double x = window_[i];
    const double delta = x - m;
    m += delta / static_cast<double>(i + 1);
    s += delta * (x - m);
  }
  mean_ = m;
  m2_ = std::max(0.0, s);
  updates_since_recompute_ = 0;
}

double RollingStats::variance(bool sample) const noexcept {
  const std::size_t n = window_.size();
  if (n == 0 || (sample && n < 2)) {
    return 0.0;
  }
  const double denom = static_cast<double>(sample ? (n - 1) : n);
  return std::max(0.0, m2_ / denom);
}

double RollingStats::stddev(bool sample) const noexcept {
  return std::sqrt(variance(sample));
}

void RollingStats::reset() noexcept {
  window_.clear();
  mean_ = 0.0;
  m2_ = 0.0;
  updates_since_recompute_ = 0;
}

RSI::RSI(std::size_t period) : period_(period) {
  require_positive_period(period, "RSI");
}

double RSI::update(double close) noexcept {
  if (!has_prev_) {
    prev_close_ = close;
    has_prev_ = true;
    return rsi_;
  }

  const double change = close - prev_close_;
  prev_close_ = close;
  const double gain = std::max(change, 0.0);
  const double loss = std::max(-change, 0.0);

  ++count_;
  if (count_ < period_) {
    gain_sum_ += gain;
    loss_sum_ += loss;
    return rsi_;
  }

  if (count_ == period_) {
    gain_sum_ += gain;
    loss_sum_ += loss;
    avg_gain_ = gain_sum_ / static_cast<double>(period_);
    avg_loss_ = loss_sum_ / static_cast<double>(period_);
  } else {
    const double p = static_cast<double>(period_);
    avg_gain_ = ((avg_gain_ * (p - 1.0)) + gain) / p;
    avg_loss_ = ((avg_loss_ * (p - 1.0)) + loss) / p;
  }

  if (avg_loss_ <= 1e-15) {
    rsi_ = (avg_gain_ <= 1e-15) ? 50.0 : 100.0;
  } else {
    const double rs = avg_gain_ / avg_loss_;
    rsi_ = 100.0 - (100.0 / (1.0 + rs));
  }
  return rsi_;
}

void RSI::reset() noexcept {
  count_ = 0;
  prev_close_ = 0.0;
  has_prev_ = false;
  gain_sum_ = 0.0;
  loss_sum_ = 0.0;
  avg_gain_ = 0.0;
  avg_loss_ = 0.0;
  rsi_ = 50.0;
}

DonchianChannel::DonchianChannel(std::size_t period) : period_(period) {
  require_positive_period(period, "DonchianChannel");
}

void DonchianChannel::update(double high, double low) {
  const std::size_t current_idx = index_++;
  if (count_ < period_) {
    ++count_;
  }

  while (!max_deque_.empty() && max_deque_.back().value <= high) {
    max_deque_.pop_back();
  }
  max_deque_.push_back(Entry{current_idx, high});

  while (!min_deque_.empty() && min_deque_.back().value >= low) {
    min_deque_.pop_back();
  }
  min_deque_.push_back(Entry{current_idx, low});

  const std::size_t min_valid = (current_idx >= period_) ? (current_idx - period_ + 1) : 0;
  while (!max_deque_.empty() && max_deque_.front().index < min_valid) {
    max_deque_.pop_front();
  }
  while (!min_deque_.empty() && min_deque_.front().index < min_valid) {
    min_deque_.pop_front();
  }
}

double DonchianChannel::upper() const noexcept {
  return max_deque_.empty() ? 0.0 : max_deque_.front().value;
}

double DonchianChannel::lower() const noexcept {
  return min_deque_.empty() ? 0.0 : min_deque_.front().value;
}

double DonchianChannel::mid() const noexcept {
  return 0.5 * (upper() + lower());
}

void DonchianChannel::reset() noexcept {
  index_ = 0;
  count_ = 0;
  max_deque_.clear();
  min_deque_.clear();
}

}  // namespace chrono
