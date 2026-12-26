#pragma once

#include <cstddef>
#include <optional>
#include <queue>
#include <string>
#include <vector>

#include "chrono/types.hpp"

namespace chrono {

// Chronological min-heap feed across one or more CSV bar files.
// Enforces strictly increasing timestamps per symbol to prevent causal ambiguity.
class CsvDataFeed {
 public:
  CsvDataFeed() = default;

  void add_symbol_csv(SymbolId symbol_id, const std::string& csv_path);
  void add_symbol_bars(SymbolId symbol_id, std::vector<Bar> bars);

  [[nodiscard]] bool has_next() const noexcept { return !heap_.empty(); }
  [[nodiscard]] std::optional<Bar> next();
  [[nodiscard]] std::vector<Bar> load_all();

  [[nodiscard]] std::size_t symbol_count() const noexcept { return streams_.size(); }

 private:
  struct StreamState {
    std::vector<Bar> bars;
    std::size_t cursor{0};
    Timestamp last_timestamp{0};
    bool has_last{false};
  };

  struct HeapItem {
    Timestamp timestamp{0};
    SymbolId symbol_id{0};
    std::size_t stream_idx{0};

    bool operator>(const HeapItem& other) const noexcept {
      if (timestamp != other.timestamp) {
        return timestamp > other.timestamp;
      }
      return symbol_id > other.symbol_id;
    }
  };

  void validate_and_push_stream(SymbolId symbol_id, std::vector<Bar> bars);

  std::vector<StreamState> streams_;
  std::priority_queue<HeapItem, std::vector<HeapItem>, std::greater<HeapItem>> heap_;
};

// Utility loader for tests and CLI tools.
[[nodiscard]] std::vector<Bar> parse_bars_from_csv(SymbolId symbol_id, const std::string& csv_path);

}  // namespace chrono
