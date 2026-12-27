#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "chrono/data_feed.hpp"
#include "chrono/engine.hpp"
#include "chrono/strategy.hpp"
#include "chrono/types.hpp"

namespace nb = nanobind;
using namespace nb::literals;

namespace {

using Int64Array = nb::ndarray<const int64_t, nb::ndim<1>, nb::c_contig, nb::device::cpu>;
using DoubleArray = nb::ndarray<const double, nb::ndim<1>, nb::c_contig, nb::device::cpu>;

std::unique_ptr<chrono::IStrategy> make_strategy(const std::string& strategy_name,
                                                 const chrono::StrategyParams& params) {
  if (strategy_name == "dual_ema_atr" || strategy_name == "DualEmaAtr") {
    return std::make_unique<chrono::DualEmaAtrStrategy>(params);
  }
  if (strategy_name == "bollinger_zscore" || strategy_name == "BollingerZScore") {
    return std::make_unique<chrono::BollingerZScoreStrategy>(params);
  }
  if (strategy_name == "donchian_breakout" || strategy_name == "DonchianBreakout") {
    return std::make_unique<chrono::DonchianBreakoutStrategy>(params);
  }
  if (strategy_name == "statistical_pairs" || strategy_name == "StatisticalPairs") {
    return std::make_unique<chrono::StatisticalPairsStrategy>(params);
  }
  throw std::invalid_argument("Unknown strategy name: " + strategy_name);
}

std::vector<chrono::Bar> bars_from_arrays_impl(const Int64Array& timestamps,
                                               const DoubleArray& open,
                                               const DoubleArray& high,
                                               const DoubleArray& low,
                                               const DoubleArray& close,
                                               const DoubleArray& volume,
                                               chrono::SymbolId symbol_id) {
  const std::size_t n = timestamps.shape(0);
  if (open.shape(0) != n || high.shape(0) != n || low.shape(0) != n || close.shape(0) != n ||
      volume.shape(0) != n) {
    throw std::invalid_argument("OHLCV arrays must all have the same length");
  }

  const int64_t* ts_ptr = timestamps.data();
  const double* o_ptr = open.data();
  const double* h_ptr = high.data();
  const double* l_ptr = low.data();
  const double* c_ptr = close.data();
  const double* v_ptr = volume.data();

  std::vector<chrono::Bar> bars(n);
  for (std::size_t i = 0; i < n; ++i) {
    if (i > 0 && ts_ptr[i] <= ts_ptr[i - 1]) {
      throw std::invalid_argument("Timestamps must be strictly increasing");
    }
    bars[i] = chrono::Bar{
        .timestamp = ts_ptr[i],
        .open = o_ptr[i],
        .high = h_ptr[i],
        .low = l_ptr[i],
        .close = c_ptr[i],
        .volume = v_ptr[i],
        .symbol_id = symbol_id,
        .reserved = 0,
    };
  }
  return bars;
}

const char* compiler_name() noexcept {
#if defined(_MSC_VER)
  return "MSVC";
#elif defined(__clang__)
  return "Clang";
#elif defined(__GNUC__)
  return "GCC";
#else
  return "Unknown";
#endif
}

}  // namespace

NB_MODULE(_chrono_core, m) {
  m.doc() = "ChronoBacktest C++20 zero-lookahead simulation engine bindings";

  nb::enum_<chrono::Side>(m, "Side")
      .value("Buy", chrono::Side::Buy)
      .value("Sell", chrono::Side::Sell);

  nb::enum_<chrono::OrderType>(m, "OrderType")
      .value("Market", chrono::OrderType::Market)
      .value("Limit", chrono::OrderType::Limit)
      .value("Stop", chrono::OrderType::Stop);

  nb::enum_<chrono::TimeInForce>(m, "TimeInForce")
      .value("IOC", chrono::TimeInForce::IOC)
      .value("GTC", chrono::TimeInForce::GTC);

  nb::enum_<chrono::IntraBarTieBreak>(m, "IntraBarTieBreak")
      .value("Pessimistic", chrono::IntraBarTieBreak::Pessimistic)
      .value("Optimistic", chrono::IntraBarTieBreak::Optimistic);

  nb::class_<chrono::Bar>(m, "Bar")
      .def(nb::init<>())
      .def_rw("timestamp", &chrono::Bar::timestamp)
      .def_rw("open", &chrono::Bar::open)
      .def_rw("high", &chrono::Bar::high)
      .def_rw("low", &chrono::Bar::low)
      .def_rw("close", &chrono::Bar::close)
      .def_rw("volume", &chrono::Bar::volume)
      .def_rw("symbol_id", &chrono::Bar::symbol_id);

  nb::class_<chrono::Fill>(m, "Fill")
      .def(nb::init<>())
      .def_ro("order_id", &chrono::Fill::order_id)
      .def_ro("timestamp", &chrono::Fill::timestamp)
      .def_ro("quantity", &chrono::Fill::quantity)
      .def_ro("price", &chrono::Fill::price)
      .def_ro("fee", &chrono::Fill::fee)
      .def_ro("slippage", &chrono::Fill::slippage)
      .def_ro("symbol_id", &chrono::Fill::symbol_id)
      .def_ro("side", &chrono::Fill::side);

  nb::class_<chrono::Trade>(m, "Trade")
      .def(nb::init<>())
      .def_ro("entry_time", &chrono::Trade::entry_time)
      .def_ro("exit_time", &chrono::Trade::exit_time)
      .def_ro("entry_price", &chrono::Trade::entry_price)
      .def_ro("exit_price", &chrono::Trade::exit_price)
      .def_ro("quantity", &chrono::Trade::quantity)
      .def_ro("pnl", &chrono::Trade::pnl)
      .def_ro("fees", &chrono::Trade::fees)
      .def_ro("symbol_id", &chrono::Trade::symbol_id)
      .def_ro("side", &chrono::Trade::side);

  nb::class_<chrono::EquityPoint>(m, "EquityPoint")
      .def(nb::init<>())
      .def_ro("timestamp", &chrono::EquityPoint::timestamp)
      .def_ro("equity", &chrono::EquityPoint::equity)
      .def_ro("cash", &chrono::EquityPoint::cash)
      .def_ro("drawdown", &chrono::EquityPoint::drawdown);

  nb::class_<chrono::BacktestConfig>(m, "BacktestConfig")
      .def(nb::init<>())
      .def_rw("initial_cash", &chrono::BacktestConfig::initial_cash)
      .def_rw("slippage_bps", &chrono::BacktestConfig::slippage_bps)
      .def_rw("impact_eta", &chrono::BacktestConfig::impact_eta)
      .def_rw("participation_rate", &chrono::BacktestConfig::participation_rate)
      .def_rw("fee_bps", &chrono::BacktestConfig::fee_bps)
      .def_rw("min_fee", &chrono::BacktestConfig::min_fee)
      .def_rw("max_leverage", &chrono::BacktestConfig::max_leverage)
      .def_rw("max_drawdown_limit", &chrono::BacktestConfig::max_drawdown_limit)
      .def_rw("risk_per_trade", &chrono::BacktestConfig::risk_per_trade)
      .def_rw("bars_per_year", &chrono::BacktestConfig::bars_per_year)
      .def_rw("annual_risk_free_rate", &chrono::BacktestConfig::annual_risk_free_rate)
      .def_rw("lookback_capacity", &chrono::BacktestConfig::lookback_capacity)
      .def_rw("allow_shorting", &chrono::BacktestConfig::allow_shorting)
      .def_rw("intra_bar_tie_break", &chrono::BacktestConfig::intra_bar_tie_break);

  nb::class_<chrono::StrategyParams>(m, "StrategyParams")
      .def(nb::init<>())
      .def_rw("fast_period", &chrono::StrategyParams::fast_period)
      .def_rw("slow_period", &chrono::StrategyParams::slow_period)
      .def_rw("atr_period", &chrono::StrategyParams::atr_period)
      .def_rw("window", &chrono::StrategyParams::window)
      .def_rw("entry_z", &chrono::StrategyParams::entry_z)
      .def_rw("exit_z", &chrono::StrategyParams::exit_z)
      .def_rw("atr_multiplier", &chrono::StrategyParams::atr_multiplier)
      .def_rw("risk_per_trade", &chrono::StrategyParams::risk_per_trade)
      .def_rw("base_quantity", &chrono::StrategyParams::base_quantity)
      .def_rw("symbol_a", &chrono::StrategyParams::symbol_a)
      .def_rw("symbol_b", &chrono::StrategyParams::symbol_b);

  nb::class_<chrono::PerformanceMetrics>(m, "PerformanceMetrics")
      .def(nb::init<>())
      .def_ro("total_return", &chrono::PerformanceMetrics::total_return)
      .def_ro("cagr", &chrono::PerformanceMetrics::cagr)
      .def_ro("sharpe", &chrono::PerformanceMetrics::sharpe)
      .def_ro("sortino", &chrono::PerformanceMetrics::sortino)
      .def_ro("max_drawdown", &chrono::PerformanceMetrics::max_drawdown)
      .def_ro("calmar", &chrono::PerformanceMetrics::calmar)
      .def_ro("profit_factor", &chrono::PerformanceMetrics::profit_factor)
      .def_ro("win_rate", &chrono::PerformanceMetrics::win_rate)
      .def_ro("var_95", &chrono::PerformanceMetrics::var_95)
      .def_ro("turnover", &chrono::PerformanceMetrics::turnover)
      .def_ro("final_equity", &chrono::PerformanceMetrics::final_equity)
      .def_ro("total_trades", &chrono::PerformanceMetrics::total_trades)
      .def_ro("total_fills", &chrono::PerformanceMetrics::total_fills);

  nb::class_<chrono::BacktestResult>(m, "BacktestResult")
      .def_ro("metrics", &chrono::BacktestResult::metrics)
      .def_ro("fills", &chrono::BacktestResult::fills)
      .def_ro("trades", &chrono::BacktestResult::trades)
      .def_ro("equity_curve", &chrono::BacktestResult::equity_curve)
      .def_ro("ambiguous_bar_count", &chrono::BacktestResult::ambiguous_bar_count);

  nb::class_<chrono::WalkForwardConfig>(m, "WalkForwardConfig")
      .def(nb::init<>())
      .def_rw("is_bars", &chrono::WalkForwardConfig::is_bars)
      .def_rw("oos_bars", &chrono::WalkForwardConfig::oos_bars)
      .def_rw("step_bars", &chrono::WalkForwardConfig::step_bars)
      .def_rw("anchored", &chrono::WalkForwardConfig::anchored)
      .def_rw("num_threads", &chrono::WalkForwardConfig::num_threads)
      .def_rw("backtest_config", &chrono::WalkForwardConfig::backtest_config);

  auto fold_cls = nb::class_<chrono::WalkForwardFold>(m, "WalkForwardFoldResult")
                      .def_ro("fold_index", &chrono::WalkForwardFold::fold_index)
                      .def_ro("is_start", &chrono::WalkForwardFold::is_start)
                      .def_ro("is_end", &chrono::WalkForwardFold::is_end)
                      .def_ro("oos_start", &chrono::WalkForwardFold::oos_start)
                      .def_ro("oos_end", &chrono::WalkForwardFold::oos_end)
                      .def_ro("best_params", &chrono::WalkForwardFold::best_params)
                      .def_ro("is_metrics", &chrono::WalkForwardFold::is_metrics)
                      .def_ro("oos_metrics", &chrono::WalkForwardFold::oos_metrics)
                      .def_ro("sharpe_decay", &chrono::WalkForwardFold::sharpe_decay);
  m.attr("WalkForwardFold") = fold_cls;

  nb::class_<chrono::WalkForwardResult>(m, "WalkForwardResult")
      .def_ro("folds", &chrono::WalkForwardResult::folds)
      .def_ro("stitched_oos_equity", &chrono::WalkForwardResult::stitched_oos_equity)
      .def_ro("oos_aggregate_metrics", &chrono::WalkForwardResult::oos_aggregate_metrics)
      .def_ro("walk_forward_efficiency", &chrono::WalkForwardResult::walk_forward_efficiency)
      .def_ro("mean_sharpe_decay", &chrono::WalkForwardResult::mean_sharpe_decay);

  m.def(
      "engine_info",
      []() {
        nb::dict info;
        info["version"] = "0.1.0";
        info["compiler"] = compiler_name();
        info["cpp_standard"] = 20;
        info["hardware_threads"] = std::max<unsigned>(1, std::thread::hardware_concurrency());
        return info;
      },
      "Return C++ engine build metadata and host thread count.");

  m.def(
      "load_bars_csv",
      [](chrono::SymbolId symbol_id, const std::string& csv_path) {
        nb::gil_scoped_release release;
        return chrono::parse_bars_from_csv(symbol_id, csv_path);
      },
      "symbol_id"_a,
      "csv_path"_a);

  m.def(
      "make_bars_from_arrays",
      [](const Int64Array& timestamps,
         const DoubleArray& open,
         const DoubleArray& high,
         const DoubleArray& low,
         const DoubleArray& close,
         const DoubleArray& volume,
         chrono::SymbolId symbol_id) {
        return bars_from_arrays_impl(timestamps, open, high, low, close, volume, symbol_id);
      },
      "timestamps"_a,
      "open"_a,
      "high"_a,
      "low"_a,
      "close"_a,
      "volume"_a,
      "symbol_id"_a = 0);

  m.def(
      "run_backtest",
      [](const std::vector<chrono::Bar>& bars,
         const chrono::BacktestConfig& config,
         const std::string& strategy_name,
         const chrono::StrategyParams& params) {
        auto strategy = make_strategy(strategy_name, params);
        nb::gil_scoped_release release;
        chrono::Engine engine(config);
        return engine.run(bars, *strategy);
      },
      "bars"_a,
      "config"_a = chrono::BacktestConfig{},
      "strategy_name"_a = "dual_ema_atr",
      "params"_a = chrono::StrategyParams{});

  m.def(
      "run_backtest_arrays",
      [](const Int64Array& timestamps,
         const DoubleArray& open,
         const DoubleArray& high,
         const DoubleArray& low,
         const DoubleArray& close,
         const DoubleArray& volume,
         const chrono::BacktestConfig& config,
         const std::string& strategy_name,
         const chrono::StrategyParams& params,
         chrono::SymbolId symbol_id) {
        auto bars = bars_from_arrays_impl(timestamps, open, high, low, close, volume, symbol_id);
        auto strategy = make_strategy(strategy_name, params);
        nb::gil_scoped_release release;
        chrono::Engine engine(config);
        return engine.run(bars, *strategy);
      },
      "timestamps"_a,
      "open"_a,
      "high"_a,
      "low"_a,
      "close"_a,
      "volume"_a,
      "config"_a = chrono::BacktestConfig{},
      "strategy_name"_a = "dual_ema_atr",
      "params"_a = chrono::StrategyParams{},
      "symbol_id"_a = 0);

  m.def(
      "run_pairs_backtest",
      [](const std::vector<chrono::Bar>& bars_a,
         const std::vector<chrono::Bar>& bars_b,
         const chrono::BacktestConfig& config,
         const chrono::StrategyParams& params) {
        nb::gil_scoped_release release;
        chrono::CsvDataFeed feed;
        feed.add_symbol_bars(params.symbol_a, bars_a);
        feed.add_symbol_bars(params.symbol_b, bars_b);
        const auto merged = feed.load_all();
        chrono::StatisticalPairsStrategy strategy(params);
        chrono::Engine engine(config);
        return engine.run(merged, strategy);
      },
      "bars_a"_a,
      "bars_b"_a,
      "config"_a = chrono::BacktestConfig{},
      "params"_a = chrono::StrategyParams{});

  m.def(
      "run_walk_forward",
      [](const std::vector<chrono::Bar>& bars,
         const chrono::WalkForwardConfig& wf_config,
         const std::string& strategy_name,
         const std::vector<chrono::StrategyParams>& param_grid) {
        if (param_grid.empty()) {
          throw std::invalid_argument("param_grid must not be empty");
        }
        // Validate strategy name before releasing GIL.
        (void)make_strategy(strategy_name, param_grid.front());
        nb::gil_scoped_release release;
        chrono::WalkForwardRunner runner(wf_config);
        chrono::StrategyFactory factory = [strategy_name](const chrono::StrategyParams& p) {
          return make_strategy(strategy_name, p);
        };
        return runner.run(bars, param_grid, factory);
      },
      "bars"_a,
      "wf_config"_a = chrono::WalkForwardConfig{},
      "strategy_name"_a = "dual_ema_atr",
      "param_grid"_a = std::vector<chrono::StrategyParams>{});

  m.def(
      "run_walk_forward_arrays",
      [](const Int64Array& timestamps,
         const DoubleArray& open,
         const DoubleArray& high,
         const DoubleArray& low,
         const DoubleArray& close,
         const DoubleArray& volume,
         const chrono::WalkForwardConfig& wf_config,
         const std::string& strategy_name,
         const std::vector<chrono::StrategyParams>& param_grid,
         chrono::SymbolId symbol_id) {
        if (param_grid.empty()) {
          throw std::invalid_argument("param_grid must not be empty");
        }
        auto bars = bars_from_arrays_impl(timestamps, open, high, low, close, volume, symbol_id);
        (void)make_strategy(strategy_name, param_grid.front());
        nb::gil_scoped_release release;
        chrono::WalkForwardRunner runner(wf_config);
        chrono::StrategyFactory factory = [strategy_name](const chrono::StrategyParams& p) {
          return make_strategy(strategy_name, p);
        };
        return runner.run(bars, param_grid, factory);
      },
      "timestamps"_a,
      "open"_a,
      "high"_a,
      "low"_a,
      "close"_a,
      "volume"_a,
      "wf_config"_a = chrono::WalkForwardConfig{},
      "strategy_name"_a = "dual_ema_atr",
      "param_grid"_a = std::vector<chrono::StrategyParams>{},
      "symbol_id"_a = 0);
}
