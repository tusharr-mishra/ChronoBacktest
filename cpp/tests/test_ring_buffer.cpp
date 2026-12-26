#include <catch2/catch_test_macros.hpp>

#include "chrono/events.hpp"
#include "chrono/ring_buffer.hpp"
#include "chrono/types.hpp"

TEST_CASE("Static RingBuffer preserves causal lag ordering across wrap-around", "[ring_buffer]") {
  chrono::RingBuffer<int, 3> buf;
  REQUIRE(buf.empty());
  REQUIRE(buf.capacity() == 3);

  buf.push(10);
  buf.push(20);
  REQUIRE(buf.size() == 2);
  REQUIRE(buf[0] == 20);
  REQUIRE(buf[1] == 10);
  REQUIRE(buf.oldest() == 10);

  buf.push(30);
  REQUIRE(buf.full());
  REQUIRE(buf[0] == 30);
  REQUIRE(buf[1] == 20);
  REQUIRE(buf[2] == 10);

  buf.push(40);
  REQUIRE(buf.size() == 3);
  REQUIRE(buf[0] == 40);
  REQUIRE(buf[1] == 30);
  REQUIRE(buf[2] == 20);
  REQUIRE(buf.oldest() == 20);
}

TEST_CASE("Dynamic RingBuffer rejects zero capacity and matches wrap-around semantics",
          "[ring_buffer]") {
  REQUIRE_THROWS_AS(chrono::RingBuffer<double>(0), std::invalid_argument);

  chrono::RingBuffer<double> buf(4);
  for (int i = 1; i <= 10; ++i) {
    buf.push(static_cast<double>(i));
  }
  REQUIRE(buf.full());
  REQUIRE(buf.size() == 4);
  REQUIRE(buf[0] == 10.0);
  REQUIRE(buf[1] == 9.0);
  REQUIRE(buf[2] == 8.0);
  REQUIRE(buf[3] == 7.0);
  REQUIRE(buf.oldest() == 7.0);
}

TEST_CASE("EventQueue maintains FIFO ordering and respects capacity", "[events]") {
  chrono::EventQueue<2> q;
  REQUIRE(q.empty());

  chrono::MarketEvent m1{};
  m1.bar.timestamp = 1;
  chrono::OrderEvent o1{};
  o1.timestamp = 2;
  o1.order_id = 42;

  REQUIRE(q.push(m1));
  REQUIRE(q.push(o1));
  REQUIRE(q.full());
  REQUIRE_FALSE(q.push(m1));

  const auto e1 = q.pop();
  REQUIRE(std::holds_alternative<chrono::MarketEvent>(e1));
  REQUIRE(std::get<chrono::MarketEvent>(e1).bar.timestamp == 1);

  const auto e2 = q.pop();
  REQUIRE(std::holds_alternative<chrono::OrderEvent>(e2));
  REQUIRE(std::get<chrono::OrderEvent>(e2).order_id == 42);
  REQUIRE(q.empty());
}
