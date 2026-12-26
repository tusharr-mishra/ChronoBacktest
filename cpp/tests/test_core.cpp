// Core unit tests for ChronoBacktest primitives:
// RingBuffer, fixed-capacity EventQueue, O(1) indicators, and CsvDataFeed.

#include <algorithm>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <numeric>
#include <random>
#include <vector>

#include "chrono/data_feed.hpp"
#include "chrono/events.hpp"
#include "chrono/indicators.hpp"
#include "chrono/ring_buffer.hpp"
#include "chrono/types.hpp"

namespace {

double brute_mean(const std::vector<double>& data, std::size_t end, std::size_t period) {
  const std::size_t start = end + 1 - period;
  double sum = 0.0;
  for (std::size_t i = start; i <= end; ++i) {
    sum += data[i];
  }
  return sum / static_cast<double>(period);
}

double brute_variance(const std::vector<double>& data,
                      std::size_t end,
                      std::size_t period,
                      bool sample) {
  const double mean = brute_mean(data, end, period);
  const std::size_t start = end + 1 - period;
  double s = 0.0;
  for (std::size_t i = start; i <= end; ++i) {
    const double d = data[i] - mean;
    s += d * d;
  }
  return s / static_cast<double>(sample ? (period - 1) : period);
}

}  // namespace

// -----------------------------------------------------------------------------
// RingBuffer & EventQueue
// -----------------------------------------------------------------------------

TEST_CASE("Static RingBuffer preserves causal lag ordering across wrap-around", "[ring_buffer]") {
  chrono::RingBuffer<int, 3> buf;
  REQUIRE(buf.empty());
  REQUIRE(buf.capacity() == 3);

  buf.push(10);
  buf.push(20);
  REQUIRE(buf.size() == 2);
  REQUIRE(buf[0] == 20);
  REQUIRE(buf[1] == 10);
  REQUIRE(buf.oldest() == 10);

  buf.push(30);
  REQUIRE(buf.full());
  REQUIRE(buf[0] == 30);
  REQUIRE(buf[1] == 20);
  REQUIRE(buf[2] == 10);

  buf.push(40);
  REQUIRE(buf.size() == 3);
  REQUIRE(buf[0] == 40);
  REQUIRE(buf[1] == 30);
  REQUIRE(buf[2] == 20);
  REQUIRE(buf.oldest() == 20);
}

TEST_CASE("Dynamic RingBuffer rejects zero capacity and matches wrap-around semantics",
          "[ring_buffer]") {
  REQUIRE_THROWS_AS(chrono::RingBuffer<double>(0), std::invalid_argument);

  chrono::RingBuffer<double> buf(4);
  for (int i = 1; i <= 10; ++i) {
    buf.push(static_cast<double>(i));
  }
  REQUIRE(buf.full());
  REQUIRE(buf.size() == 4);
  REQUIRE(buf[0] == 10.0);
  REQUIRE(buf[1] == 9.0);
  REQUIRE(buf[2] == 8.0);
  REQUIRE(buf[3] == 7.0);
  REQUIRE(buf.oldest() == 7.0);
}

TEST_CASE("EventQueue maintains FIFO ordering and respects capacity", "[events]") {
  chrono::EventQueue<2> q;
  REQUIRE(q.empty());

  chrono::MarketEvent m1{};
  m1.bar.timestamp = 1;
  chrono::OrderEvent o1{};
  o1.timestamp = 2;
  o1.order_id = 42;

  REQUIRE(q.push(m1));
  REQUIRE(q.push(o1));
  REQUIRE(q.full());
  REQUIRE_FALSE(q.push(m1));

  const auto e1 = q.pop();
  REQUIRE(std::holds_alternative<chrono::MarketEvent>(e1));
  REQUIRE(std::get<chrono::MarketEvent>(e1).bar.timestamp == 1);

  const auto e2 = q.pop();
  REQUIRE(std::holds_alternative<chrono::OrderEvent>(e2));
  REQUIRE(std::get<chrono::OrderEvent>(e2).order_id == 42);
  REQUIRE(q.empty());
}

// -----------------------------------------------------------------------------
// O(1) Streaming Indicators
// -----------------------------------------------------------------------------

TEST_CASE("SMA and RollingStats match brute-force references within 1e-9", "[indicators]") {
  std::mt19937_64 rng(20261226);
  std::normal_distribution<double> dist(100.0, 2.5);

  constexpr std::size_t kPeriod = 20;
  constexpr std::size_t kCount = 500;
  std::vector<double> series(kCount);
  for (auto& x : series) {
    x = dist(rng);
  }

  chrono::SMA sma(kPeriod);
  chrono::RollingStats stats(kPeriod);

  for (std::size_t i = 0; i < kCount; ++i) {
    const double s = sma.update(series[i]);
    stats.update(series[i]);
    if (i + 1 >= kPeriod) {
      REQUIRE(sma.ready());
      REQUIRE(stats.ready());
      const double ref_mean = brute_mean(series, i, kPeriod);
      const double ref_var = brute_variance(series, i, kPeriod, false);
      const double ref_svar = brute_variance(series, i, kPeriod, true);
      REQUIRE(s == Catch::Approx(ref_mean).margin(1e-9));
      REQUIRE(stats.mean() == Catch::Approx(ref_mean).margin(1e-9));
      REQUIRE(stats.variance(false) == Catch::Approx(ref_var).margin(1e-9));
      REQUIRE(stats.variance(true) == Catch::Approx(ref_svar).margin(1e-9));
      REQUIRE(stats.stddev(true) == Catch::Approx(std::sqrt(ref_svar)).margin(1e-9));
    }
  }
}

TEST_CASE("EMA matches textbook seeded recursion within 1e-9", "[indicators]") {
  constexpr std::size_t kPeriod = 10;
  const double alpha = 2.0 / (static_cast<double>(kPeriod) + 1.0);
  std::vector<double> prices;
  for (int i = 0; i < 60; ++i) {
    prices.push_back(50.0 + std::sin(static_cast<double>(i) * 0.3) * 5.0 + 0.1 * i);
  }

  chrono::EMA ema(kPeriod);
  double ref = 0.0;
  for (std::size_t i = 0; i < prices.size(); ++i) {
    const double val = ema.update(prices[i]);
    if (i + 1 < kPeriod) {
      ref = std::accumulate(prices.begin(), prices.begin() + static_cast<std::ptrdiff_t>(i + 1),
                            0.0) /
            static_cast<double>(i + 1);
    } else if (i + 1 == kPeriod) {
      ref = brute_mean(prices, i, kPeriod);
    } else {
      ref = alpha * prices[i] + (1.0 - alpha) * ref;
    }
    REQUIRE(val == Catch::Approx(ref).margin(1e-9));
  }
}

TEST_CASE("DonchianChannel matches brute-force rolling extrema", "[indicators]") {
  std::mt19937_64 rng(42);
  std::uniform_real_distribution<double> base(90.0, 110.0);
  std::uniform_real_distribution<double> spread(0.1, 3.0);

  constexpr std::size_t kPeriod = 15;
  std::vector<double> highs;
  std::vector<double> lows;
  chrono::DonchianChannel dc(kPeriod);

  for (std::size_t i = 0; i < 200; ++i) {
    const double mid = base(rng);
    const double h = mid + spread(rng);
    const double l = mid - spread(rng);
    highs.push_back(h);
    lows.push_back(l);
    dc.update(h, l);

    if (i + 1 >= kPeriod) {
      const auto start = static_cast<std::ptrdiff_t>(i + 1 - kPeriod);
      const auto end = static_cast<std::ptrdiff_t>(i + 1);
      const double ref_hi = *std::max_element(highs.begin() + start, highs.begin() + end);
      const double ref_lo = *std::min_element(lows.begin() + start, lows.begin() + end);
      REQUIRE(dc.upper() == Catch::Approx(ref_hi).margin(1e-12));
      REQUIRE(dc.lower() == Catch::Approx(ref_lo).margin(1e-12));
      REQUIRE(dc.mid() == Catch::Approx(0.5 * (ref_hi + ref_lo)).margin(1e-12));
    }
  }
}

TEST_CASE("ATR and RSI produce bounded causal values", "[indicators]") {
  chrono::ATR atr(5);
  chrono::RSI rsi(5);

  for (int i = 0; i < 25; ++i) {
    chrono::Bar bar{};
    bar.timestamp = i;
    bar.open = 100.0 + i;
    bar.high = bar.open + 2.0;
    bar.low = bar.open - 1.0;
    bar.close = bar.open + 1.0;
    atr.update(bar);
    rsi.update(bar.close);
  }
  REQUIRE(atr.ready());
  REQUIRE(atr.value() == Catch::Approx(3.0).margin(1e-9));
  REQUIRE(rsi.ready());
  REQUIRE(rsi.value() == Catch::Approx(100.0).margin(1e-9));
}

// -----------------------------------------------------------------------------
// Chronological CsvDataFeed
// -----------------------------------------------------------------------------

TEST_CASE("CsvDataFeed merges multi-symbol streams in strict chronological order", "[data_feed]") {
  chrono::CsvDataFeed feed;

  std::vector<chrono::Bar> sym0{
      {.timestamp = 100, .open = 10, .high = 11, .low = 9, .close = 10.5, .volume = 100},
      {.timestamp = 300, .open = 11, .high = 12, .low = 10, .close = 11.5, .volume = 100},
      {.timestamp = 500, .open = 12, .high = 13, .low = 11, .close = 12.5, .volume = 100},
  };
  std::vector<chrono::Bar> sym1{
      {.timestamp = 100, .open = 20, .high = 21, .low = 19, .close = 20.5, .volume = 200},
      {.timestamp = 200, .open = 21, .high = 22, .low = 20, .close = 21.5, .volume = 200},
      {.timestamp = 400, .open = 22, .high = 23, .low = 21, .close = 22.5, .volume = 200},
  };

  feed.add_symbol_bars(0, sym0);
  feed.add_symbol_bars(1, sym1);

  const auto merged = feed.load_all();
  REQUIRE(merged.size() == 6);
  REQUIRE(merged[0].timestamp == 100);
  REQUIRE(merged[0].symbol_id == 0);
  REQUIRE(merged[1].timestamp == 100);
  REQUIRE(merged[1].symbol_id == 1);
  REQUIRE(merged[2].timestamp == 200);
  REQUIRE(merged[2].symbol_id == 1);
  REQUIRE(merged[3].timestamp == 300);
  REQUIRE(merged[3].symbol_id == 0);
  REQUIRE(merged[4].timestamp == 400);
  REQUIRE(merged[4].symbol_id == 1);
  REQUIRE(merged[5].timestamp == 500);
  REQUIRE(merged[5].symbol_id == 0);
}

TEST_CASE("CsvDataFeed rejects duplicate and out-of-order timestamps per symbol", "[data_feed]") {
  chrono::CsvDataFeed feed;

  std::vector<chrono::Bar> duplicate{
      {.timestamp = 100, .open = 1, .high = 1, .low = 1, .close = 1, .volume = 10},
      {.timestamp = 100, .open = 1, .high = 1, .low = 1, .close = 1, .volume = 10},
  };
  REQUIRE_THROWS_AS(feed.add_symbol_bars(0, duplicate), std::invalid_argument);

  std::vector<chrono::Bar> reversed{
      {.timestamp = 200, .open = 1, .high = 1, .low = 1, .close = 1, .volume = 10},
      {.timestamp = 100, .open = 1, .high = 1, .low = 1, .close = 1, .volume = 10},
  };
  REQUIRE_THROWS_AS(feed.add_symbol_bars(0, reversed), std::invalid_argument);
}
