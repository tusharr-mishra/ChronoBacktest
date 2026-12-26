---
trigger: glob
globs: "cpp/**, CMakeLists.txt"
---

# C++20 Quant Engine Rules

- Target ISO C++20 (`CMAKE_CXX_STANDARD 20`, extensions off).
- Compile cleanly with zero warnings under `-Wall -Wextra -Wpedantic` (GCC/Clang) and `/W4` (MSVC).
- Zero heap allocations and zero `std::shared_ptr` inside the hot bar simulation loop.
- Mark value-returning getters and factory functions `[[nodiscard]]`.
- Mark single-argument constructors `explicit` to prevent unintended implicit conversions.
- Enforce `const`-correctness on all views, references, and non-mutating methods.
- Represent all timestamps as `int64_t` Unix nanoseconds (`Timestamp`).
- Represent simulation events as a closed `std::variant` (`MarketEvent`, `SignalEvent`, `OrderEvent`, `FillEvent`).
- Favor contiguous, cache-friendly layouts and order struct fields from largest to smallest alignment to minimize padding.
