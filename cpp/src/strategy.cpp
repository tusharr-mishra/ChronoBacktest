#include "chrono/strategy.hpp"

#include <algorithm>
#include <cmath>

namespace chrono {

namespace {

double compute_atr_qty(const CausalContext& ctx,
                       double atr_value,
                       double risk_per_trade,
                       double atr_multiplier,
                       double fallback_qty) noexcept {
  if (atr_value <= 1e-12 || atr_multiplier <= 1e-12 || ctx.equity() <= 0.0) {
    return fallback_qty;
  }
  const double raw = (ctx.equity() * risk_per_trade) / (atr_value * atr_multiplier);
  const double max_qty = (ctx.equity() * 0.95) / std::max(ctx.bar().close, 1e-8);
  return std::clamp(raw, 1.0, std::max(1.0, max_qty));
}

}  // namespace

// -----------------------------------------------------------------------------
// 1. DualEmaAtrStrategy
// -----------------------------------------------------------------------------

DualEmaAtrStrategy::DualEmaAtrStrategy(const StrategyParams& params)
    : params_(params),
      fast_ema_(params.fast_period),
      slow_ema_(params.slow_period),
      atr_(params.atr_period) {}

void DualEmaAtrStrategy::reset() {
  fast_ema_.reset();
  slow_ema_.reset();
  atr_.reset();
  prev_bullish_ = false;
  has_prev_state_ = false;
}

void DualEmaAtrStrategy::on_bar(CausalContext& ctx) {
  const Bar& bar = ctx.bar();
  const double fast = fast_ema_.update(bar.close);
  const double slow = slow_ema_.update(bar.close);
  const double atr_val = atr_.update(bar);

  if (!fast_ema_.ready() || !slow_ema_.ready() || !atr_.ready()) {
    return;
  }

  const bool bullish = fast > slow;
  if (!has_prev_state_) {
    prev_bullish_ = bullish;
    has_prev_state_ = true;
    return;
  }

  if (bullish != prev_bullish_) {
    const double pos = ctx.position_qty();
    const double target_qty = compute_atr_qty(ctx, atr_val, params_.risk_per_trade,
                                              params_.atr_multiplier, params_.base_quantity);
    if (bullish) {
      if (pos < 0.0) {
        ctx.submit_market(Side::Buy, std::abs(pos) + target_qty);
      } else if (pos == 0.0) {
        ctx.submit_market(Side::Buy, target_qty);
      }
    } else {
      if (pos > 0.0) {
        ctx.submit_market(Side::Sell, pos + target_qty);
      } else if (pos == 0.0) {
        ctx.submit_market(Side::Sell, target_qty);
      }
    }
  }
  prev_bullish_ = bullish;
}

// -----------------------------------------------------------------------------
// 2. BollingerZScoreStrategy
// -----------------------------------------------------------------------------

BollingerZScoreStrategy::BollingerZScoreStrategy(const StrategyParams& params)
    : params_(params), stats_(params.window) {}

void BollingerZScoreStrategy::reset() {
  stats_.reset();
}

void BollingerZScoreStrategy::on_bar(CausalContext& ctx) {
  const double close = ctx.bar().close;
  stats_.update(close);
  if (!stats_.ready()) {
    return;
  }

  const double sd = stats_.stddev(true);
  if (sd <= 1e-12) {
    return;
  }

  const double z = (close - stats_.mean()) / sd;
  const double pos = ctx.position_qty();

  if (std::abs(pos) < 1e-12) {
    if (z <= -params_.entry_z) {
      ctx.submit_market(Side::Buy, params_.base_quantity);
    } else if (z >= params_.entry_z) {
      ctx.submit_market(Side::Sell, params_.base_quantity);
    }
  } else if (pos > 0.0 && z >= -params_.exit_z) {
    ctx.submit_market(Side::Sell, pos);
  } else if (pos < 0.0 && z <= params_.exit_z) {
    ctx.submit_market(Side::Buy, std::abs(pos));
  }
}

// -----------------------------------------------------------------------------
// 3. DonchianBreakoutStrategy
// -----------------------------------------------------------------------------

DonchianBreakoutStrategy::DonchianBreakoutStrategy(const StrategyParams& params)
    : params_(params), channel_(params.window), atr_(params.atr_period) {}

void DonchianBreakoutStrategy::reset() {
  channel_.reset();
  atr_.reset();
  trailing_stop_ = 0.0;
  has_prev_channel_ = false;
  prev_upper_ = 0.0;
  prev_lower_ = 0.0;
}

void DonchianBreakoutStrategy::on_bar(CausalContext& ctx) {
  const Bar& bar = ctx.bar();
  const double atr_val = atr_.update(bar);

  // Evaluate breakout against the PRIOR completed channel to avoid self-inclusion.
  if (has_prev_channel_ && atr_.ready()) {
    const double pos = ctx.position_qty();
    if (std::abs(pos) < 1e-12) {
      const double qty = compute_atr_qty(ctx, atr_val, params_.risk_per_trade,
                                         params_.atr_multiplier, params_.base_quantity);
      if (bar.close > prev_upper_) {
        ctx.submit_market(Side::Buy, qty);
        trailing_stop_ = bar.close - params_.atr_multiplier * atr_val;
      } else if (bar.close < prev_lower_) {
        ctx.submit_market(Side::Sell, qty);
        trailing_stop_ = bar.close + params_.atr_multiplier * atr_val;
      }
    } else if (pos > 0.0) {
      trailing_stop_ = std::max(trailing_stop_, bar.close - params_.atr_multiplier * atr_val);
      if (bar.close <= trailing_stop_) {
        ctx.submit_market(Side::Sell, pos);
      }
    } else {
      trailing_stop_ = std::min(trailing_stop_, bar.close + params_.atr_multiplier * atr_val);
      if (bar.close >= trailing_stop_) {
        ctx.submit_market(Side::Buy, std::abs(pos));
      }
    }
  }

  channel_.update(bar.high, bar.low);
  if (channel_.ready()) {
    prev_upper_ = channel_.upper();
    prev_lower_ = channel_.lower();
    has_prev_channel_ = true;
  }
}

// -----------------------------------------------------------------------------
// 4. StatisticalPairsStrategy
// -----------------------------------------------------------------------------

StatisticalPairsStrategy::StatisticalPairsStrategy(const StrategyParams& params)
    : params_(params),
      prices_a_(params.window),
      prices_b_(params.window),
      spread_stats_(params.window) {}

void StatisticalPairsStrategy::reset() {
  prices_a_.clear();
  prices_b_.clear();
  spread_stats_.reset();
  last_a_ = 0.0;
  last_b_ = 0.0;
  has_a_ = false;
  has_b_ = false;
  regime_ = 0;
}

void StatisticalPairsStrategy::on_bar(CausalContext& ctx) {
  const Bar& bar = ctx.bar();
  if (bar.symbol_id == params_.symbol_a) {
    last_a_ = bar.close;
    has_a_ = true;
  } else if (bar.symbol_id == params_.symbol_b) {
    last_b_ = bar.close;
    has_b_ = true;
  } else {
    return;
  }

  // Causal forward-fill: once both legs have printed at least once, update the pair window.
  if (!has_a_ || !has_b_) {
    return;
  }

  prices_a_.push(last_a_);
  prices_b_.push(last_b_);

  if (!prices_a_.full() || !prices_b_.full()) {
    return;
  }

  // Rolling OLS hedge ratio beta = Cov(A, B) / Var(B).
  const std::size_t n = prices_a_.size();
  double mean_a = 0.0;
  double mean_b = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    mean_a += prices_a_[i];
    mean_b += prices_b_[i];
  }
  mean_a /= static_cast<double>(n);
  mean_b /= static_cast<double>(n);

  double cov_ab = 0.0;
  double var_b = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    const double da = prices_a_[i] - mean_a;
    const double db = prices_b_[i] - mean_b;
    cov_ab += da * db;
    var_b += db * db;
  }
  if (var_b <= 1e-12) {
    return;
  }

  const double beta = std::clamp(cov_ab / var_b, -5.0, 5.0);
  const double spread = last_a_ - beta * last_b_;
  spread_stats_.update(spread);
  if (!spread_stats_.ready()) {
    return;
  }

  const double sd = spread_stats_.stddev(true);
  if (sd <= 1e-12) {
    return;
  }

  const double z = (spread - spread_stats_.mean()) / sd;
  const double qty_a = params_.base_quantity;

  // Emit leg orders only on the symbol_a bar so pair entries stay synchronized.
  if (bar.symbol_id != params_.symbol_a) {
    return;
  }

  if (regime_ == 0) {
    if (z <= -params_.entry_z) {
      ctx.submit_market(Side::Buy, qty_a);
      regime_ = 1;
    } else if (z >= params_.entry_z) {
      ctx.submit_market(Side::Sell, qty_a);
      regime_ = -1;
    }
  } else if (regime_ == 1 && z >= -params_.exit_z) {
    if (ctx.position_qty() > 0.0) {
      ctx.submit_market(Side::Sell, ctx.position_qty());
    }
    regime_ = 0;
  } else if (regime_ == -1 && z <= params_.exit_z) {
    if (ctx.position_qty() < 0.0) {
      ctx.submit_market(Side::Buy, std::abs(ctx.position_qty()));
    }
    regime_ = 0;
  }
}

}  // namespace chrono
