#include "chrono/data_feed.hpp"

#include <cctype>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace chrono {

namespace {

std::string trim(std::string_view input) {
  std::size_t start = 0;
  while (start < input.size() && std::isspace(static_cast<unsigned char>(input[start])) != 0) {
    ++start;
  }
  std::size_t end = input.size();
  while (end > start && std::isspace(static_cast<unsigned char>(input[end - 1])) != 0) {
    --end;
  }
  return std::string(input.substr(start, end - start));
}

bool looks_like_header(std::string_view line) {
  for (char ch : line) {
    if (std::isspace(static_cast<unsigned char>(ch)) != 0) {
      continue;
    }
    return std::isalpha(static_cast<unsigned char>(ch)) != 0;
  }
  return false;
}

std::vector<std::string> split_csv_line(const std::string& line) {
  std::vector<std::string> fields;
  std::stringstream ss(line);
  std::string cell;
  while (std::getline(ss, cell, ',')) {
    fields.push_back(trim(cell));
  }
  return fields;
}

}  // namespace

std::vector<Bar> parse_bars_from_csv(SymbolId symbol_id, const std::string& csv_path) {
  std::ifstream file(csv_path);
  if (!file.is_open()) {
    throw std::runtime_error("Failed to open CSV file: " + csv_path);
  }

  std::vector<Bar> bars;
  std::string line;
  std::size_t line_no = 0;

  while (std::getline(file, line)) {
    ++line_no;
    const std::string cleaned = trim(line);
    if (cleaned.empty()) {
      continue;
    }
    if (line_no == 1 && looks_like_header(cleaned)) {
      continue;
    }

    const std::vector<std::string> fields = split_csv_line(cleaned);
    if (fields.size() < 6) {
      throw std::runtime_error("CSV line " + std::to_string(line_no) + " in " + csv_path +
                               " has fewer than 6 columns");
    }

    Bar bar{};
    bar.timestamp = std::stoll(fields[0]);
    bar.open = std::stod(fields[1]);
    bar.high = std::stod(fields[2]);
    bar.low = std::stod(fields[3]);
    bar.close = std::stod(fields[4]);
    bar.volume = std::stod(fields[5]);
    bar.symbol_id = symbol_id;
    bars.push_back(bar);
  }

  return bars;
}

void CsvDataFeed::add_symbol_csv(SymbolId symbol_id, const std::string& csv_path) {
  add_symbol_bars(symbol_id, parse_bars_from_csv(symbol_id, csv_path));
}

void CsvDataFeed::add_symbol_bars(SymbolId symbol_id, std::vector<Bar> bars) {
  validate_and_push_stream(symbol_id, std::move(bars));
}

void CsvDataFeed::validate_and_push_stream(SymbolId symbol_id, std::vector<Bar> bars) {
  if (bars.empty()) {
    return;
  }

  for (std::size_t i = 0; i < bars.size(); ++i) {
    bars[i].symbol_id = symbol_id;
    if (i > 0 && bars[i].timestamp <= bars[i - 1].timestamp) {
      throw std::invalid_argument(
          "Non-monotonic or duplicate timestamp detected for symbol_id=" +
          std::to_string(symbol_id));
    }
  }

  const std::size_t stream_idx = streams_.size();
  const Timestamp first_ts = bars.front().timestamp;
  streams_.push_back(StreamState{std::move(bars), 0, 0, false});
  heap_.push(HeapItem{first_ts, symbol_id, stream_idx});
}

std::optional<Bar> CsvDataFeed::next() {
  if (heap_.empty()) {
    return std::nullopt;
  }

  const HeapItem item = heap_.top();
  heap_.pop();

  StreamState& stream = streams_[item.stream_idx];
  const Bar bar = stream.bars[stream.cursor++];

  if (stream.has_last && bar.timestamp <= stream.last_timestamp) {
    throw std::invalid_argument("Non-monotonic timestamp emitted during feed iteration");
  }
  stream.last_timestamp = bar.timestamp;
  stream.has_last = true;

  if (stream.cursor < stream.bars.size()) {
    heap_.push(HeapItem{stream.bars[stream.cursor].timestamp, item.symbol_id, item.stream_idx});
  }

  return bar;
}

std::vector<Bar> CsvDataFeed::load_all() {
  std::vector<Bar> merged;
  std::size_t total = 0;
  for (const auto& stream : streams_) {
    total += (stream.bars.size() - stream.cursor);
  }
  merged.reserve(total);

  while (auto bar = next()) {
    merged.push_back(*bar);
  }
  return merged;
}

}  // namespace chrono
