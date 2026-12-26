#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstring>
#include <memory>
#include <random>
#include <vector>

#include "chrono/engine.hpp"
#include "chrono/strategy.hpp"

namespace {

bool bitwise_equal(double a, double b) noexcept {
  uint64_t ua = 0;
  uint64_t ub = 0;
  std::memcpy(&ua, &a, sizeof(double));
  std::memcpy(&ub, &b, sizeof(double));
  return ua == ub;
}

std::vector<chrono::Bar> generate_single_symbol_bars(std::size_t count, uint64_t seed) {
  std::mt19937_64 rng(seed);
  std::normal_distribution<double> ret(0.0, 0.02);
  std::uniform_real_distribution<double> vol_dist(5'000.0, 50'000.0);

  std::vector<chrono::Bar> bars;
  bars.reserve(count);
  double price = 100.0;
  for (std::size_t i = 0; i < count; ++i) {
    const double open = price;
    const double close = std::max(5.0, open * (1.0 + ret(rng)));
    bars.push_back(chrono::Bar{
        .timestamp = static_cast<chrono::Timestamp>(i + 1) * 60'000'000'000LL,
        .open = open,
        .high = std::max(open, close) * 1.008,
        .low = std::min(open, close) * 0.992,
        .close = close,
        .volume = vol_dist(rng),
        .symbol_id = 0,
    });
    price = close;
  }
  return bars;
}

std::vector<chrono::Bar> generate_pair_bars(std::size_t steps, uint64_t seed) {
  std::mt19937_64 rng(seed);
  std::normal_distribution<double> common(0.0, 0.015);
  std::normal_distribution<double> idio(0.0, 0.01);

  std::vector<chrono::Bar> bars;
  bars.reserve(steps * 2);
  double pa = 100.0;
  double pb = 100.0;

  for (std::size_t i = 0; i < steps; ++i) {
    const double c = common(rng);
    const double na = std::max(5.0, pa * (1.0 + c + idio(rng)));
    const double nb = std::max(5.0, pb * (1.0 + c + idio(rng)));
    const auto ts = static_cast<chrono::Timestamp>(i + 1) * 60'000'000'000LL;

    bars.push_back(chrono::Bar{.timestamp = ts,
                               .open = pa,
                               .high = std::max(pa, na) * 1.005,
                               .low = std::min(pa, na) * 0.995,
                               .close = na,
                               .volume = 25'000.0,
                               .symbol_id = 0});
    bars.push_back(chrono::Bar{.timestamp = ts,
                               .open = pb,
                               .high = std::max(pb, nb) * 1.005,
                               .low = std::min(pb, nb) * 0.995,
                               .close = nb,
                               .volume = 25'000.0,
                               .symbol_id = 1});
    pa = na;
    pb = nb;
  }
  return bars;
}

void assert_causal_prefix_identical(const chrono::BacktestResult& base,
                                    const chrono::BacktestResult& altered,
                                    chrono::Timestamp cutoff_ts) {
  // Equity curve prefix up to cutoff_ts must match bit-for-bit.
  std::size_t base_eq_idx = 0;
  std::size_t alt_eq_idx = 0;
  while (base_eq_idx < base.equity_curve.size() &&
         base.equity_curve[base_eq_idx].timestamp <= cutoff_ts) {
    REQUIRE(alt_eq_idx < altered.equity_curve.size());
    REQUIRE(altered.equity_curve[alt_eq_idx].timestamp == base.equity_curve[base_eq_idx].timestamp);
    REQUIRE(bitwise_equal(altered.equity_curve[alt_eq_idx].equity,
                          base.equity_curve[base_eq_idx].equity));
    REQUIRE(bitwise_equal(altered.equity_curve[alt_eq_idx].cash,
                          base.equity_curve[base_eq_idx].cash));
    ++base_eq_idx;
    ++alt_eq_idx;
  }

  // Fills up to cutoff_ts must match bit-for-bit.
  std::size_t base_fill_idx = 0;
  std::size_t alt_fill_idx = 0;
  while (base_fill_idx < base.fills.size() && base.fills[base_fill_idx].timestamp <= cutoff_ts) {
    REQUIRE(alt_fill_idx < altered.fills.size());
    const auto& bf = base.fills[base_fill_idx];
    const auto& af = altered.fills[alt_fill_idx];
    REQUIRE(af.timestamp == bf.timestamp);
    REQUIRE(af.symbol_id == bf.symbol_id);
    REQUIRE(af.side == bf.side);
    REQUIRE(bitwise_equal(af.price, bf.price));
    REQUIRE(bitwise_equal(af.quantity, bf.quantity));
    REQUIRE(bitwise_equal(af.fee, bf.fee));
    ++base_fill_idx;
    ++alt_fill_idx;
  }
  REQUIRE((alt_fill_idx == altered.fills.size() || altered.fills[alt_fill_idx].timestamp > cutoff_ts));
}

}  // namespace

TEST_CASE("100-seed lookahead fuzz invariant holds across all 4 strategies", "[lookahead]") {
  chrono::BacktestConfig cfg{};
  cfg.initial_cash = 100'000.0;
  cfg.lookback_capacity = 64;

  chrono::StrategyParams params{};
  params.fast_period = 5;
  params.slow_period = 15;
  params.atr_period = 10;
  params.window = 15;
  params.entry_z = 1.5;
  params.exit_z = 0.25;
  params.base_quantity = 20.0;

  const auto single_bars = generate_single_symbol_bars(240, 20260101);
  const auto pair_bars = generate_pair_bars(160, 20260202);

  std::mt19937_64 fuzz_rng(99999);
  std::uniform_int_distribution<std::size_t> single_cut(40, 200);
  std::uniform_int_distribution<std::size_t> pair_cut(40, 140);

  auto run_strategy = [&](const std::vector<chrono::Bar>& bars, int kind) {
    chrono::Engine engine(cfg);
    switch (kind) {
      case 0: {
        chrono::DualEmaAtrStrategy s(params);
        return engine.run(bars, s);
      }
      case 1: {
        chrono::BollingerZScoreStrategy s(params);
        return engine.run(bars, s);
      }
      case 2: {
        chrono::DonchianBreakoutStrategy s(params);
        return engine.run(bars, s);
      }
      default: {
        chrono::StatisticalPairsStrategy s(params);
        return engine.run(bars, s);
      }
    }
  };

  for (int kind = 0; kind < 4; ++kind) {
    const auto& base_bars = (kind == 3) ? pair_bars : single_bars;
    const auto base_res = run_strategy(base_bars, kind);

    for (int seed = 0; seed < 25; ++seed) {
      // 25 seeds x 4 strategies = 100 total lookahead fuzz trials.
      const std::size_t cut_idx = (kind == 3) ? (pair_cut(fuzz_rng) * 2 - 1) : single_cut(fuzz_rng);
      const chrono::Timestamp cutoff_ts = base_bars[cut_idx].timestamp;

      // 1) Mutate future bars (10x spike on even seeds, 90% crash on odd seeds).
      std::vector<chrono::Bar> mutated = base_bars;
      const double shock = (seed % 2 == 0) ? 10.0 : 0.1;
      for (std::size_t i = 0; i < mutated.size(); ++i) {
        if (mutated[i].timestamp > cutoff_ts) {
          mutated[i].open *= shock;
          mutated[i].high *= shock;
          mutated[i].low *= shock;
          mutated[i].close *= shock;
          mutated[i].volume *= shock;
        }
      }
      const auto mut_res = run_strategy(mutated, kind);
      assert_causal_prefix_identical(base_res, mut_res, cutoff_ts);

      // 2) Truncation equivalence: bars[0..T] vs full bars[0..N].
      std::vector<chrono::Bar> truncated;
      for (const auto& b : base_bars) {
        if (b.timestamp <= cutoff_ts) {
          truncated.push_back(b);
        }
      }
      const auto trunc_res = run_strategy(truncated, kind);
      assert_causal_prefix_identical(base_res, trunc_res, cutoff_ts);
    }
  }
}
