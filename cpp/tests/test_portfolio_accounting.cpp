#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <random>
#include <vector>

#include "chrono/engine.hpp"
#include "chrono/portfolio.hpp"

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

  // After all positions are closed, equity must equal initial cash + realized PnL - total fees.
  REQUIRE(portfolio.position_qty(0) == Catch::Approx(0.0).margin(1e-12));
  const double expected_final = kInitialCash + portfolio.total_realized_pnl() - portfolio.total_fees();
  REQUIRE(std::abs(portfolio.equity() - expected_final) < 1e-6);
  REQUIRE(portfolio.total_fees() == Catch::Approx(10.0).margin(1e-12));
}

TEST_CASE("Engine preserves cash + market_value == equity across DualEmaAtr run", "[portfolio]") {
  std::mt19937_64 rng(777);
  std::normal_distribution<double> ret(0.0005, 0.015);
  double price = 150.0;

  std::vector<chrono::Bar> bars;
  bars.reserve(500);
  for (int i = 0; i < 500; ++i) {
    const double open = price;
    const double close = std::max(5.0, open * (1.0 + ret(rng)));
    bars.push_back(chrono::Bar{
        .timestamp = i * 86'400'000'000'000LL,
        .open = open,
        .high = std::max(open, close) * 1.005,
        .low = std::min(open, close) * 0.995,
        .close = close,
        .volume = 50'000.0,
        .symbol_id = 0,
    });
    price = close;
  }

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
