#include <benchmark/benchmark.h>

#include <cmath>
#include <memory>
#include <random>
#include <vector>

#include "chrono/engine.hpp"
#include "chrono/strategy.hpp"

namespace {

std::vector<chrono::Bar> make_bars(std::size_t count) {
  std::mt19937_64 rng(1337);
  std::normal_distribution<double> ret(0.0001, 0.01);
  std::vector<chrono::Bar> bars;
  bars.reserve(count);
  double price = 100.0;
  for (std::size_t i = 0; i < count; ++i) {
    const double open = price;
    const double close = std::max(5.0, open * (1.0 + ret(rng)));
    bars.push_back(chrono::Bar{
        .timestamp = static_cast<chrono::Timestamp>(i + 1) * 60'000'000'000LL,
        .open = open,
        .high = std::max(open, close) * 1.003,
        .low = std::min(open, close) * 0.997,
        .close = close,
        .volume = 50'000.0,
        .symbol_id = 0,
    });
    price = close;
  }
  return bars;
}

void BM_SingleThreadEngine(benchmark::State& state) {
  const auto count = static_cast<std::size_t>(state.range(0));
  const auto bars = make_bars(count);
  chrono::BacktestConfig cfg{};
  cfg.lookback_capacity = 64;
  chrono::StrategyParams params{};
  params.fast_period = 10;
  params.slow_period = 30;
  params.atr_period = 14;

  for (auto _ : state) {
    chrono::Engine engine(cfg);
    chrono::DualEmaAtrStrategy strat(params);
    auto res = engine.run(bars, strat);
    benchmark::DoNotOptimize(res.metrics.final_equity);
  }

  state.SetItemsProcessed(static_cast<int64_t>(state.iterations()) * static_cast<int64_t>(count));
}

BENCHMARK(BM_SingleThreadEngine)->Arg(100'000)->Arg(1'000'000)->Unit(benchmark::kMillisecond);

void BM_WalkForwardParallel(benchmark::State& state) {
  const auto bars = make_bars(100'000);
  std::vector<chrono::StrategyParams> grid;
  for (std::size_t fast : {5u, 10u, 15u, 20u}) {
    for (std::size_t slow : {30u, 45u, 60u, 90u}) {
      chrono::StrategyParams p{};
      p.fast_period = fast;
      p.slow_period = slow;
      p.atr_period = 14;
      grid.push_back(p);
    }
  }

  chrono::WalkForwardConfig cfg{};
  cfg.is_bars = 40'000;
  cfg.oos_bars = 10'000;
  cfg.step_bars = 10'000;
  cfg.num_threads = 0;

  auto factory = [](const chrono::StrategyParams& p) {
    return std::make_unique<chrono::DualEmaAtrStrategy>(p);
  };

  for (auto _ : state) {
    chrono::WalkForwardRunner runner(cfg);
    auto res = runner.run(bars, grid, factory);
    benchmark::DoNotOptimize(res.walk_forward_efficiency);
  }

  const int64_t total_bars_processed =
      static_cast<int64_t>(state.iterations()) * static_cast<int64_t>(grid.size()) * 40'000 * 6;
  state.SetItemsProcessed(total_bars_processed);
}

BENCHMARK(BM_WalkForwardParallel)->Unit(benchmark::kMillisecond);

}  // namespace
