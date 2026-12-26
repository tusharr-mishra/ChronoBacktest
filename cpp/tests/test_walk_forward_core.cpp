#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <memory>
#include <random>
#include <vector>

#include "chrono/engine.hpp"
#include "chrono/strategy.hpp"

namespace {

std::vector<chrono::Bar> make_synthetic_bars(std::size_t count, uint64_t seed) {
  std::mt19937_64 rng(seed);
  std::normal_distribution<double> ret(0.0003, 0.015);
  std::vector<chrono::Bar> bars;
  bars.reserve(count);
  double price = 100.0;
  for (std::size_t i = 0; i < count; ++i) {
    const double open = price;
    const double close = std::max(5.0, open * (1.0 + ret(rng)));
    bars.push_back(chrono::Bar{
        .timestamp = static_cast<chrono::Timestamp>(i + 1) * 86'400'000'000'000LL,
        .open = open,
        .high = std::max(open, close) * 1.005,
        .low = std::min(open, close) * 0.995,
        .close = close,
        .volume = 100'000.0,
        .symbol_id = 0,
    });
    price = close;
  }
  return bars;
}

}  // namespace

TEST_CASE("WalkForwardRunner enforces zero IS/OOS overlap and deterministic multi-threaded results",
          "[walk_forward]") {
  const auto bars = make_synthetic_bars(600, 4242);

  std::vector<chrono::StrategyParams> grid;
  for (std::size_t fast : {5u, 10u, 15u}) {
    for (std::size_t slow : {20u, 30u, 45u}) {
      chrono::StrategyParams p{};
      p.fast_period = fast;
      p.slow_period = slow;
      p.atr_period = 14;
      grid.push_back(p);
    }
  }

  auto factory = [](const chrono::StrategyParams& p) {
    return std::make_unique<chrono::DualEmaAtrStrategy>(p);
  };

  chrono::WalkForwardConfig cfg1{};
  cfg1.is_bars = 200;
  cfg1.oos_bars = 80;
  cfg1.step_bars = 80;
  cfg1.num_threads = 1;

  chrono::WalkForwardConfig cfg4 = cfg1;
  cfg4.num_threads = 4;

  const auto res1 = chrono::WalkForwardRunner(cfg1).run(bars, grid, factory);
  const auto res4 = chrono::WalkForwardRunner(cfg4).run(bars, grid, factory);

  REQUIRE(res1.folds.size() >= 3);
  REQUIRE(res1.folds.size() == res4.folds.size());
  REQUIRE(res1.stitched_oos_equity.size() == res4.stitched_oos_equity.size());

  for (std::size_t i = 0; i < res1.folds.size(); ++i) {
    // Zero IS/OOS overlap within every fold.
    REQUIRE(res1.folds[i].is_end == res1.folds[i].oos_start);
    REQUIRE(res1.folds[i].is_start < res1.folds[i].is_end);
    REQUIRE(res1.folds[i].oos_start < res1.folds[i].oos_end);

    // Non-overlapping OOS windows across consecutive folds.
    if (i > 0) {
      REQUIRE(res1.folds[i - 1].oos_end <= res1.folds[i].oos_start);
    }

    // Exact determinism between 1 thread and 4 threads.
    REQUIRE(res1.folds[i].best_params.fast_period == res4.folds[i].best_params.fast_period);
    REQUIRE(res1.folds[i].best_params.slow_period == res4.folds[i].best_params.slow_period);
    REQUIRE(res1.folds[i].oos_metrics.final_equity ==
            Catch::Approx(res4.folds[i].oos_metrics.final_equity).margin(1e-9));
  }

  REQUIRE(res1.walk_forward_efficiency ==
          Catch::Approx(res4.walk_forward_efficiency).margin(1e-12));
  REQUIRE(res1.mean_sharpe_decay == Catch::Approx(res4.mean_sharpe_decay).margin(1e-12));
}
