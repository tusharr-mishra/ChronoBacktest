#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "chrono/engine.hpp"
#include "chrono/execution_sim.hpp"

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

}  // namespace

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
  const auto lim_res = sim.try_fill(buy_limit, gap_down, 0.0);
  REQUIRE(lim_res.fill.has_value());
  REQUIRE(lim_res.fill->fill_price == Catch::Approx(95.0).margin(1e-12));

  chrono::OrderEvent sell_stop{};
  sell_stop.order_id = 2;
  sell_stop.symbol_id = 0;
  sell_stop.side = chrono::Side::Sell;
  sell_stop.type = chrono::OrderType::Stop;
  sell_stop.quantity = 10.0;
  sell_stop.stop_price = 100.0;

  const auto stop_res = sim.try_fill(sell_stop, gap_down, 0.0);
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

  const auto gtc_res = sim.try_fill(gtc, bar, 0.0);
  REQUIRE(gtc_res.fill.has_value());
  REQUIRE(gtc_res.fill->quantity == Catch::Approx(10.0).margin(1e-12));
  REQUIRE(gtc_res.keep_resting);
  REQUIRE(gtc_res.remaining_qty == Catch::Approx(15.0).margin(1e-12));

  chrono::OrderEvent ioc = gtc;
  ioc.tif = chrono::TimeInForce::IOC;
  const auto ioc_res = sim.try_fill(ioc, bar, 0.0);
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
