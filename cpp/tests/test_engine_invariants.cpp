// Engine invariant tests for ChronoBacktest:
// execution slippage/fees, portfolio accounting identity, 100-seed zero-lookahead
// fuzzing across all 4 strategies, and deterministic multi-threaded walk-forward.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <cstring>
#include <memory>
#include <random>
#include <vector>

#include "chrono/engine.hpp"
#include "chrono/execution_sim.hpp"
#include "chrono/portfolio.hpp"
#include "chrono/strategy.hpp"

namespace {

class SingleBuyOnBar0Strategy final : public chrono::IStrategy {
 public:
  void on_bar(chrono::CausalContext& ctx) override {
    if (!submitted_) {
      ctx.submit_market(chrono::Side::Buy, 100.0);
      submitted_ = true;
    }
  }
  void reset() override { submitted_ = false; }
  [[nodiscard]] std::string name() const override { return "SingleBuyOnBar0"; }

 private:
  bool submitted_{false};
};

bool bitwise_equal(double a, double b) noexcept {
  uint64_t ua = 0;
  uint64_t ub = 0;
  std::memcpy(&ua, &a, sizeof(double));
  std::memcpy(&ub, &b, sizeof(double));
  return ua == ub;
}

std::vector<chrono::Bar> generate_single_symbol_bars(std::size_t count,
                                                     uint64_t seed,
                                                     double vol_sigma = 0.02) {
  std::mt19937_64 rng(seed);
  std::normal_distribution<double> ret(0.0, vol_sigma);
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
  REQUIRE((alt_fill_idx == altered.fills.size() ||
           altered.fills[alt_fill_idx].timestamp > cutoff_ts));
}

}  // namespace

// -----------------------------------------------------------------------------
// Execution & Slippage
// -----------------------------------------------------------------------------

TEST_CASE("ExecutionSimulator matches exact slippage, sqrt impact, and fee formulas",
          "[execution]") {
  chrono::BacktestConfig cfg{};
  cfg.slippage_bps = 2.0;
  cfg.impact_eta = 0.25;
  cfg.participation_rate = 0.5;
  cfg.fee_bps = 5.0;
  cfg.min_fee = 1.0;

  chrono::ExecutionSimulator sim(cfg);

  const double ref_price = 100.0;
  const double qty = 250.0;
  const double volume = 10'000.0;
  const double vol = 0.02;

  const double expected_buy =
      ref_price * (1.0 + 1.0 * (2.0e-4 + 0.25 * vol * std::sqrt(qty / volume)));
  const double expected_sell =
      ref_price * (1.0 - 1.0 * (2.0e-4 + 0.25 * vol * std::sqrt(qty / volume)));

  REQUIRE(sim.compute_fill_price(ref_price, chrono::Side::Buy, qty, volume, vol) ==
          Catch::Approx(expected_buy).margin(1e-12));
  REQUIRE(sim.compute_fill_price(ref_price, chrono::Side::Sell, qty, volume, vol) ==
          Catch::Approx(expected_sell).margin(1e-12));
  REQUIRE(sim.compute_fee(1000.0) == Catch::Approx(1.0).margin(1e-12));
  REQUIRE(sim.compute_fee(10'000.0) == Catch::Approx(5.0).margin(1e-12));
}

TEST_CASE("Limit and Stop orders respect gap fills at bar open", "[execution]") {
  chrono::BacktestConfig cfg{};
  cfg.slippage_bps = 0.0;
  cfg.impact_eta = 0.0;
  cfg.fee_bps = 0.0;
  cfg.participation_rate = 1.0;

  chrono::ExecutionSimulator sim(cfg);

  chrono::OrderEvent buy_limit{};
  buy_limit.order_id = 1;
  buy_limit.symbol_id = 0;
  buy_limit.side = chrono::Side::Buy;
  buy_limit.type = chrono::OrderType::Limit;
  buy_limit.quantity = 10.0;
  buy_limit.limit_price = 100.0;

  const chrono::Bar gap_down{.timestamp = 1, .open = 95.0, .high = 97.0, .low = 94.0, .close = 96.0, .volume = 100.0};
  const auto lim_res = sim.try_fill(buy_limit, gap_down, 0.0, 100.0);
  REQUIRE(lim_res.fill.has_value());
  REQUIRE(lim_res.fill->fill_price == Catch::Approx(95.0).margin(1e-12));

  chrono::OrderEvent sell_stop{};
  sell_stop.order_id = 2;
  sell_stop.symbol_id = 0;
  sell_stop.side = chrono::Side::Sell;
  sell_stop.type = chrono::OrderType::Stop;
  sell_stop.quantity = 10.0;
  sell_stop.stop_price = 100.0;

  const auto stop_res = sim.try_fill(sell_stop, gap_down, 0.0, 100.0);
  REQUIRE(stop_res.fill.has_value());
  REQUIRE(stop_res.fill->fill_price == Catch::Approx(95.0).margin(1e-12));
}

TEST_CASE("Participation cap splits GTC orders and cancels IOC remainder", "[execution]") {
  chrono::BacktestConfig cfg{};
  cfg.slippage_bps = 0.0;
  cfg.impact_eta = 0.0;
  cfg.fee_bps = 0.0;
  cfg.participation_rate = 0.10;

  chrono::ExecutionSimulator sim(cfg);
  const chrono::Bar bar{.timestamp = 1, .open = 50.0, .high = 51.0, .low = 49.0, .close = 50.0, .volume = 100.0};

  chrono::OrderEvent gtc{};
  gtc.order_id = 1;
  gtc.symbol_id = 0;
  gtc.side = chrono::Side::Buy;
  gtc.type = chrono::OrderType::Market;
  gtc.tif = chrono::TimeInForce::GTC;
  gtc.quantity = 25.0;

  const auto gtc_res = sim.try_fill(gtc, bar, 0.0, 100.0);
  REQUIRE(gtc_res.fill.has_value());
  REQUIRE(gtc_res.fill->quantity == Catch::Approx(10.0).margin(1e-12));
  REQUIRE(gtc_res.keep_resting);
  REQUIRE(gtc_res.remaining_qty == Catch::Approx(15.0).margin(1e-12));

  chrono::OrderEvent ioc = gtc;
  ioc.tif = chrono::TimeInForce::IOC;
  const auto ioc_res = sim.try_fill(ioc, bar, 0.0, 100.0);
  REQUIRE(ioc_res.fill.has_value());
  REQUIRE(ioc_res.fill->quantity == Catch::Approx(10.0).margin(1e-12));
  REQUIRE_FALSE(ioc_res.keep_resting);
  REQUIRE(ioc_res.remaining_qty == Catch::Approx(0.0).margin(1e-12));
}

TEST_CASE("Engine strictly executes bar 0 orders no earlier than bar 1 open", "[execution][causal]") {
  chrono::BacktestConfig cfg{};
  cfg.initial_cash = 100'000.0;
  cfg.slippage_bps = 0.0;
  cfg.impact_eta = 0.0;
  cfg.fee_bps = 0.0;
  cfg.participation_rate = 1.0;

  std::vector<chrono::Bar> bars{
      {.timestamp = 1000, .open = 100.0, .high = 101.0, .low = 99.0, .close = 100.5, .volume = 1000.0},
      {.timestamp = 2000, .open = 105.0, .high = 106.0, .low = 104.0, .close = 105.5, .volume = 1000.0},
      {.timestamp = 3000, .open = 106.0, .high = 107.0, .low = 105.0, .close = 106.5, .volume = 1000.0},
  };

  chrono::Engine engine(cfg);
  SingleBuyOnBar0Strategy strat;
  const auto result = engine.run(bars, strat);

  REQUIRE(result.fills.size() == 1);
  REQUIRE(result.fills[0].timestamp == 2000);
  REQUIRE(result.fills[0].price == Catch::Approx(105.0).margin(1e-12));
}

// -----------------------------------------------------------------------------
// Portfolio Accounting Conservation
// -----------------------------------------------------------------------------

TEST_CASE("Portfolio accounting identity holds at every bar", "[portfolio]") {
  constexpr double kInitialCash = 100'000.0;
  chrono::Portfolio portfolio(kInitialCash, 2);

  std::mt19937_64 rng(123456);
  std::normal_distribution<double> step(0.0, 1.5);
  double p0 = 100.0;

  for (int i = 0; i < 200; ++i) {
    p0 = std::max(10.0, p0 + step(rng));
    chrono::Bar bar{.timestamp = i * 1'000'000'000LL,
                    .open = p0,
                    .high = p0 + 1.0,
                    .low = p0 - 1.0,
                    .close = p0,
                    .volume = 10'000.0,
                    .symbol_id = 0};

    if (i == 10 || i == 40) {
      chrono::FillEvent buy{};
      buy.timestamp = bar.timestamp;
      buy.order_id = static_cast<chrono::OrderId>(i);
      buy.symbol_id = 0;
      buy.side = chrono::Side::Buy;
      buy.quantity = 50.0;
      buy.fill_price = bar.open;
      buy.fee = 2.5;
      portfolio.apply_fill(buy);
    } else if (i == 25 || i == 90) {
      chrono::FillEvent sell{};
      sell.timestamp = bar.timestamp;
      sell.order_id = static_cast<chrono::OrderId>(i);
      sell.symbol_id = 0;
      sell.side = chrono::Side::Sell;
      sell.quantity = 50.0;
      sell.fill_price = bar.open;
      sell.fee = 2.5;
      portfolio.apply_fill(sell);
    }

    portfolio.mark_to_market(bar, true);
    const double reconstructed = portfolio.cash() + portfolio.market_value();
    REQUIRE(std::abs(reconstructed - portfolio.equity()) < 1e-6);
  }

  REQUIRE(portfolio.position_qty(0) == Catch::Approx(0.0).margin(1e-12));
  const double expected_final = kInitialCash + portfolio.total_realized_pnl() - portfolio.total_fees();
  REQUIRE(std::abs(portfolio.equity() - expected_final) < 1e-6);
  REQUIRE(portfolio.total_fees() == Catch::Approx(10.0).margin(1e-12));
}

TEST_CASE("Engine preserves cash + market_value == equity across DualEmaAtr run", "[portfolio]") {
  const auto bars = generate_single_symbol_bars(500, 777, 0.015);
  chrono::BacktestConfig cfg{};
  cfg.initial_cash = 250'000.0;
  chrono::Engine engine(cfg);
  chrono::DualEmaAtrStrategy strat;
  const auto res = engine.run(bars, strat);

  REQUIRE(res.equity_curve.size() == bars.size());
  const double expected = cfg.initial_cash + res.portfolio.total_realized_pnl() +
                          res.portfolio.total_unrealized_pnl() - res.portfolio.total_fees();
  REQUIRE(std::abs(res.portfolio.equity() - expected) < 1e-6);
}

// -----------------------------------------------------------------------------
// 100-Seed Zero-Lookahead Fuzz Invariant
// -----------------------------------------------------------------------------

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
      const std::size_t cut_idx = (kind == 3) ? (pair_cut(fuzz_rng) * 2 - 1) : single_cut(fuzz_rng);
      const chrono::Timestamp cutoff_ts = base_bars[cut_idx].timestamp;

      std::vector<chrono::Bar> mutated = base_bars;
      const double shock = (seed % 2 == 0) ? 10.0 : 0.1;
      for (auto& b : mutated) {
        if (b.timestamp > cutoff_ts) {
          b.open *= shock;
          b.high *= shock;
          b.low *= shock;
          b.close *= shock;
          b.volume *= shock;
        }
      }
      assert_causal_prefix_identical(base_res, run_strategy(mutated, kind), cutoff_ts);

      std::vector<chrono::Bar> truncated;
      for (const auto& b : base_bars) {
        if (b.timestamp <= cutoff_ts) {
          truncated.push_back(b);
        }
      }
      assert_causal_prefix_identical(base_res, run_strategy(truncated, kind), cutoff_ts);
    }
  }
}

// -----------------------------------------------------------------------------
// Walk-Forward Isolation & Multi-Threaded Determinism
// -----------------------------------------------------------------------------

TEST_CASE("WalkForwardRunner enforces zero IS/OOS overlap and deterministic multi-threaded results",
          "[walk_forward]") {
  const auto bars = generate_single_symbol_bars(600, 4242, 0.015);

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
    REQUIRE(res1.folds[i].is_end == res1.folds[i].oos_start);
    REQUIRE(res1.folds[i].is_start < res1.folds[i].is_end);
    REQUIRE(res1.folds[i].oos_start < res1.folds[i].oos_end);
    if (i > 0) {
      REQUIRE(res1.folds[i - 1].oos_end <= res1.folds[i].oos_start);
    }
    REQUIRE(res1.folds[i].best_params.fast_period == res4.folds[i].best_params.fast_period);
    REQUIRE(res1.folds[i].best_params.slow_period == res4.folds[i].best_params.slow_period);
    REQUIRE(res1.folds[i].oos_metrics.final_equity ==
            Catch::Approx(res4.folds[i].oos_metrics.final_equity).margin(1e-9));
  }

  REQUIRE(res1.walk_forward_efficiency ==
          Catch::Approx(res4.walk_forward_efficiency).margin(1e-12));
  REQUIRE(res1.mean_sharpe_decay == Catch::Approx(res4.mean_sharpe_decay).margin(1e-12));
}

// -----------------------------------------------------------------------------
// Intra-Bar Volume Causality & Stop/Target Tie-Break
// -----------------------------------------------------------------------------

TEST_CASE("Closing print volume shock on execution bar cannot resize opening fill",
          "[execution][causal]") {
  chrono::BacktestConfig cfg{};
  cfg.initial_cash = 100'000.0;
  cfg.slippage_bps = 1.0;
  cfg.impact_eta = 0.2;
  cfg.fee_bps = 1.0;
  cfg.participation_rate = 0.10;  // Capped to 10% of prior bar's volume (1000 -> 100 shares)

  std::vector<chrono::Bar> base_bars{
      {.timestamp = 1000, .open = 100.0, .high = 101.0, .low = 99.0, .close = 100.0, .volume = 1000.0},
      {.timestamp = 2000, .open = 100.0, .high = 102.0, .low = 98.0, .close = 101.0, .volume = 100.0},
  };
  // Same open, same order, massive closing print inflating bar[1].volume by 10,000x.
  std::vector<chrono::Bar> shocked_bars = base_bars;
  shocked_bars[1].volume = 1'000'000.0;

  SingleBuyOnBar0Strategy s1;
  SingleBuyOnBar0Strategy s2;
  const auto base_res = chrono::Engine(cfg).run(base_bars, s1);
  const auto shock_res = chrono::Engine(cfg).run(shocked_bars, s2);

  REQUIRE(base_res.fills.size() == 1);
  REQUIRE(shock_res.fills.size() == 1);
  REQUIRE(bitwise_equal(base_res.fills[0].quantity, shock_res.fills[0].quantity));
  REQUIRE(bitwise_equal(base_res.fills[0].price, shock_res.fills[0].price));
  REQUIRE(bitwise_equal(base_res.fills[0].fee, shock_res.fills[0].fee));
  // With prior volume = 1000 and participation_rate = 0.10, all 100 shares fill.
  REQUIRE(base_res.fills[0].quantity == Catch::Approx(100.0).margin(1e-12));
}

namespace {

class BracketOrderStrategy final : public chrono::IStrategy {
 public:
  void on_bar(chrono::CausalContext& ctx) override {
    if (bar_idx_ == 0) {
      ctx.submit_market(chrono::Side::Buy, 10.0);
    } else if (bar_idx_ == 1) {
      // Rest both a stop-loss (95) and take-profit limit (105) for bar 2.
      ctx.submit_stop(chrono::Side::Sell, 10.0, 95.0);
      ctx.submit_limit(chrono::Side::Sell, 10.0, 105.0);
    }
    ++bar_idx_;
  }
  void reset() override { bar_idx_ = 0; }
  [[nodiscard]] std::string name() const override { return "BracketOrder"; }

 private:
  std::size_t bar_idx_{0};
};

}  // namespace

TEST_CASE("Simultaneous stop and target inside same OHLC bar respect IntraBarTieBreak",
          "[execution][ambiguity]") {
  // Bar 2 spans [94, 106], hitting both the sell stop (95) and sell limit (105).
  std::vector<chrono::Bar> bars{
      {.timestamp = 1000, .open = 100.0, .high = 101.0, .low = 99.0, .close = 100.0, .volume = 1000.0},
      {.timestamp = 2000, .open = 100.0, .high = 101.0, .low = 99.0, .close = 100.0, .volume = 1000.0},
      {.timestamp = 3000, .open = 100.0, .high = 106.0, .low = 94.0, .close = 100.0, .volume = 1000.0},
  };

  chrono::BacktestConfig pess_cfg{};
  pess_cfg.initial_cash = 100'000.0;
  pess_cfg.slippage_bps = 0.0;
  pess_cfg.impact_eta = 0.0;
  pess_cfg.fee_bps = 0.0;
  pess_cfg.participation_rate = 1.0;
  pess_cfg.intra_bar_tie_break = chrono::IntraBarTieBreak::Pessimistic;

  chrono::BacktestConfig opt_cfg = pess_cfg;
  opt_cfg.intra_bar_tie_break = chrono::IntraBarTieBreak::Optimistic;

  BracketOrderStrategy s_pess;
  BracketOrderStrategy s_opt;
  const auto pess_res = chrono::Engine(pess_cfg).run(bars, s_pess);
  const auto opt_res = chrono::Engine(opt_cfg).run(bars, s_opt);

  REQUIRE(pess_res.ambiguous_bar_count == 1);
  REQUIRE(opt_res.ambiguous_bar_count == 1);
  REQUIRE(pess_res.fills.size() == 2);
  REQUIRE(opt_res.fills.size() == 2);

  // Pessimistic fills stop at 95; Optimistic fills target at 105.
  REQUIRE(pess_res.fills[1].price == Catch::Approx(95.0).margin(1e-12));
  REQUIRE(opt_res.fills[1].price == Catch::Approx(105.0).margin(1e-12));
  REQUIRE(opt_res.metrics.final_equity > pess_res.metrics.final_equity);
}

TEST_CASE("Bar opening beyond stop resolves at open and is never ambiguous",
          "[execution][ambiguity][gap]") {
  // Bar 2 opens at 93 (below sell stop 95) and later rallies to 106 (above sell limit 105).
  // Order of events is known at the open: stop fills at 93 in BOTH tie-break modes.
  std::vector<chrono::Bar> bars{
      {.timestamp = 1000, .open = 100.0, .high = 101.0, .low = 99.0, .close = 100.0, .volume = 1000.0},
      {.timestamp = 2000, .open = 100.0, .high = 101.0, .low = 99.0, .close = 100.0, .volume = 1000.0},
      {.timestamp = 3000, .open = 93.0, .high = 106.0, .low = 92.0, .close = 104.0, .volume = 1000.0},
  };

  chrono::BacktestConfig pess_cfg{};
  pess_cfg.initial_cash = 100'000.0;
  pess_cfg.slippage_bps = 0.0;
  pess_cfg.impact_eta = 0.0;
  pess_cfg.fee_bps = 0.0;
  pess_cfg.participation_rate = 1.0;
  pess_cfg.intra_bar_tie_break = chrono::IntraBarTieBreak::Pessimistic;

  chrono::BacktestConfig opt_cfg = pess_cfg;
  opt_cfg.intra_bar_tie_break = chrono::IntraBarTieBreak::Optimistic;

  BracketOrderStrategy s_pess;
  BracketOrderStrategy s_opt;
  const auto pess_res = chrono::Engine(pess_cfg).run(bars, s_pess);
  const auto opt_res = chrono::Engine(opt_cfg).run(bars, s_opt);

  REQUIRE(pess_res.ambiguous_bar_count == 0);
  REQUIRE(opt_res.ambiguous_bar_count == 0);
  REQUIRE(pess_res.fills.size() == 2);
  REQUIRE(opt_res.fills.size() == 2);
  REQUIRE(pess_res.fills[1].price == Catch::Approx(93.0).margin(1e-12));
  REQUIRE(opt_res.fills[1].price == Catch::Approx(93.0).margin(1e-12));
  REQUIRE(pess_res.metrics.final_equity ==
          Catch::Approx(opt_res.metrics.final_equity).margin(1e-12));
}

TEST_CASE("Bar opening beyond limit target resolves at open and is never ambiguous",
          "[execution][ambiguity][gap]") {
  // Bar 2 opens at 107 (above sell limit 105) and later drops to 94 (below sell stop 95).
  // Order of events is known at the open: limit fills at 107 in BOTH tie-break modes.
  std::vector<chrono::Bar> bars{
      {.timestamp = 1000, .open = 100.0, .high = 101.0, .low = 99.0, .close = 100.0, .volume = 1000.0},
      {.timestamp = 2000, .open = 100.0, .high = 101.0, .low = 99.0, .close = 100.0, .volume = 1000.0},
      {.timestamp = 3000, .open = 107.0, .high = 108.0, .low = 94.0, .close = 96.0, .volume = 1000.0},
  };

  chrono::BacktestConfig pess_cfg{};
  pess_cfg.initial_cash = 100'000.0;
  pess_cfg.slippage_bps = 0.0;
  pess_cfg.impact_eta = 0.0;
  pess_cfg.fee_bps = 0.0;
  pess_cfg.participation_rate = 1.0;
  pess_cfg.intra_bar_tie_break = chrono::IntraBarTieBreak::Pessimistic;

  chrono::BacktestConfig opt_cfg = pess_cfg;
  opt_cfg.intra_bar_tie_break = chrono::IntraBarTieBreak::Optimistic;

  BracketOrderStrategy s_pess;
  BracketOrderStrategy s_opt;
  const auto pess_res = chrono::Engine(pess_cfg).run(bars, s_pess);
  const auto opt_res = chrono::Engine(opt_cfg).run(bars, s_opt);

  REQUIRE(pess_res.ambiguous_bar_count == 0);
  REQUIRE(opt_res.ambiguous_bar_count == 0);
  REQUIRE(pess_res.fills.size() == 2);
  REQUIRE(opt_res.fills.size() == 2);
  REQUIRE(pess_res.fills[1].price == Catch::Approx(107.0).margin(1e-12));
  REQUIRE(opt_res.fills[1].price == Catch::Approx(107.0).margin(1e-12));
  REQUIRE(pess_res.metrics.final_equity ==
          Catch::Approx(opt_res.metrics.final_equity).margin(1e-12));
}
