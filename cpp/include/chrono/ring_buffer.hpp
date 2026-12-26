#pragma once

#include <array>
#include <cassert>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace chrono {

// Fixed-capacity stack-allocated ring buffer. Index 0 is the most recent item;
// index (size() - 1) is the oldest retained item.
template <typename T, std::size_t N = 0>
class RingBuffer {
 public:
  static_assert(N > 0, "Static RingBuffer capacity must be positive");

  void push(const T& value) noexcept {
    data_[write_idx_] = value;
    write_idx_ = (write_idx_ + 1) % N;
    if (count_ < N) {
      ++count_;
    }
  }

  // Returns element at logical lag (0 = newest, 1 = previous, ...).
  [[nodiscard]] const T& operator[](std::size_t lag) const noexcept {
    assert(lag < count_);
    const std::size_t idx = (write_idx_ + N - 1 - lag) % N;
    return data_[idx];
  }

  [[nodiscard]] const T& back() const noexcept {
    assert(count_ > 0);
    return (*this)[0];
  }

  [[nodiscard]] const T& oldest() const noexcept {
    assert(count_ > 0);
    return (*this)[count_ - 1];
  }

  [[nodiscard]] std::size_t size() const noexcept { return count_; }
  [[nodiscard]] static constexpr std::size_t capacity() noexcept { return N; }
  [[nodiscard]] bool empty() const noexcept { return count_ == 0; }
  [[nodiscard]] bool full() const noexcept { return count_ == N; }

  void clear() noexcept {
    write_idx_ = 0;
    count_ = 0;
  }

 private:
  std::array<T, N> data_{};
  std::size_t write_idx_{0};
  std::size_t count_{0};
};

// Single-allocation runtime-capacity specialization for configurable lookbacks.
template <typename T>
class RingBuffer<T, 0> {
 public:
  explicit RingBuffer(std::size_t capacity) : data_(capacity), cap_(capacity) {
    if (capacity == 0) {
      throw std::invalid_argument("RingBuffer capacity must be positive");
    }
  }

  void push(const T& value) noexcept {
    data_[write_idx_] = value;
    write_idx_ = (write_idx_ + 1) % cap_;
    if (count_ < cap_) {
      ++count_;
    }
  }

  // Returns element at logical lag (0 = newest, 1 = previous, ...).
  [[nodiscard]] const T& operator[](std::size_t lag) const noexcept {
    assert(lag < count_);
    const std::size_t idx = (write_idx_ + cap_ - 1 - lag) % cap_;
    return data_[idx];
  }

  [[nodiscard]] const T& back() const noexcept {
    assert(count_ > 0);
    return (*this)[0];
  }

  [[nodiscard]] const T& oldest() const noexcept {
    assert(count_ > 0);
    return (*this)[count_ - 1];
  }

  [[nodiscard]] std::size_t size() const noexcept { return count_; }
  [[nodiscard]] std::size_t capacity() const noexcept { return cap_; }
  [[nodiscard]] bool empty() const noexcept { return count_ == 0; }
  [[nodiscard]] bool full() const noexcept { return count_ == cap_; }

  void clear() noexcept {
    write_idx_ = 0;
    count_ = 0;
  }

 private:
  std::vector<T> data_;
  std::size_t cap_{0};
  std::size_t write_idx_{0};
  std::size_t count_{0};
};

}  // namespace chrono
