#include "ancalor/spsc_ring_buffer.hpp"

#include <array>
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <thread>
#include <vector>

TEST_CASE("SpscRingBuffer push, pop, wraparound, and clear", "[ring_buffer]") {
  ancalor::SpscRingBuffer<std::int16_t> rb(4);
  REQUIRE(rb.capacity() == 4);
  REQUIRE(rb.empty());

  const std::array<std::int16_t, 3> in1{10, 20, 30};
  REQUIRE(rb.push(in1) == 3);
  REQUIRE(rb.size() == 3);

  std::array<std::int16_t, 2> out1{};
  REQUIRE(rb.pop(out1) == 2);
  REQUIRE(out1[0] == 10);
  REQUIRE(out1[1] == 20);
  REQUIRE(rb.size() == 1);

  // Wrap around capacity boundary
  const std::array<std::int16_t, 4> in2{40, 50, 60, 70};
  REQUIRE(rb.push(in2) == 3);
  REQUIRE(rb.size() == 4);

  std::array<std::int16_t, 4> out2{};
  REQUIRE(rb.pop(out2) == 4);
  REQUIRE(out2 == std::array<std::int16_t, 4>{30, 40, 50, 60});
  REQUIRE(rb.empty());

  REQUIRE(rb.push(in1) == 3);
  rb.clear();
  REQUIRE(rb.empty());
}

TEST_CASE("SpscRingBuffer concurrent producer and consumer integrity", "[ring_buffer]") {
  constexpr std::size_t kTotalSamples = 20000;
  ancalor::SpscRingBuffer<std::int32_t> rb(256);

  std::thread producer([&rb]() {
    std::int32_t next = 0;
    while (static_cast<std::size_t>(next) < kTotalSamples) {
      std::array<std::int32_t, 16> chunk{};
      std::size_t count = 0;
      while (count < chunk.size() && static_cast<std::size_t>(next) < kTotalSamples) {
        chunk[count++] = next++;
      }
      std::size_t pushed = 0;
      while (pushed < count) {
        pushed += rb.push(std::span<const std::int32_t>(chunk.data() + pushed, count - pushed));
      }
    }
  });

  std::vector<std::int32_t> received;
  received.reserve(kTotalSamples);
  std::array<std::int32_t, 13> scratch{};
  while (received.size() < kTotalSamples) {
    const std::size_t got = rb.pop(scratch);
    for (std::size_t i = 0; i < got; ++i) {
      received.push_back(scratch[i]);
    }
  }

  producer.join();
  REQUIRE(received.size() == kTotalSamples);
  for (std::size_t i = 0; i < kTotalSamples; ++i) {
    REQUIRE(received[i] == static_cast<std::int32_t>(i));
  }
}
