#include <catch2/catch_test_macros.hpp>
#include <vector>

#include "chrono/data_feed.hpp"

TEST_CASE("CsvDataFeed merges multi-symbol streams in strict chronological order", "[data_feed]") {
  chrono::CsvDataFeed feed;

  std::vector<chrono::Bar> sym0{
      {.timestamp = 100, .open = 10, .high = 11, .low = 9, .close = 10.5, .volume = 100},
      {.timestamp = 300, .open = 11, .high = 12, .low = 10, .close = 11.5, .volume = 100},
      {.timestamp = 500, .open = 12, .high = 13, .low = 11, .close = 12.5, .volume = 100},
  };
  std::vector<chrono::Bar> sym1{
      {.timestamp = 100, .open = 20, .high = 21, .low = 19, .close = 20.5, .volume = 200},
      {.timestamp = 200, .open = 21, .high = 22, .low = 20, .close = 21.5, .volume = 200},
      {.timestamp = 400, .open = 22, .high = 23, .low = 21, .close = 22.5, .volume = 200},
  };

  feed.add_symbol_bars(0, sym0);
  feed.add_symbol_bars(1, sym1);

  const auto merged = feed.load_all();
  REQUIRE(merged.size() == 6);
  REQUIRE(merged[0].timestamp == 100);
  REQUIRE(merged[0].symbol_id == 0);
  REQUIRE(merged[1].timestamp == 100);
  REQUIRE(merged[1].symbol_id == 1);
  REQUIRE(merged[2].timestamp == 200);
  REQUIRE(merged[2].symbol_id == 1);
  REQUIRE(merged[3].timestamp == 300);
  REQUIRE(merged[3].symbol_id == 0);
  REQUIRE(merged[4].timestamp == 400);
  REQUIRE(merged[4].symbol_id == 1);
  REQUIRE(merged[5].timestamp == 500);
  REQUIRE(merged[5].symbol_id == 0);
}

TEST_CASE("CsvDataFeed rejects duplicate and out-of-order timestamps per symbol", "[data_feed]") {
  chrono::CsvDataFeed feed;

  std::vector<chrono::Bar> duplicate{
      {.timestamp = 100, .open = 1, .high = 1, .low = 1, .close = 1, .volume = 10},
      {.timestamp = 100, .open = 1, .high = 1, .low = 1, .close = 1, .volume = 10},
  };
  REQUIRE_THROWS_AS(feed.add_symbol_bars(0, duplicate), std::invalid_argument);

  std::vector<chrono::Bar> reversed{
      {.timestamp = 200, .open = 1, .high = 1, .low = 1, .close = 1, .volume = 10},
      {.timestamp = 100, .open = 1, .high = 1, .low = 1, .close = 1, .volume = 10},
  };
  REQUIRE_THROWS_AS(feed.add_symbol_bars(0, reversed), std::invalid_argument);
}
