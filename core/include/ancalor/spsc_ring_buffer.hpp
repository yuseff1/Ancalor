#ifndef ANCALOR_SPSC_RING_BUFFER_HPP
#define ANCALOR_SPSC_RING_BUFFER_HPP

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <span>
#include <vector>

namespace ancalor {

// Lock-free single-producer / single-consumer ring buffer for audio frames.
// Allocates once in constructor; push() and pop() never allocate or lock.
template <typename T>
class SpscRingBuffer {
 public:
  explicit SpscRingBuffer(std::size_t min_capacity)
      : capacity_(next_power_of_two(min_capacity < 2 ? 2 : min_capacity)),
        mask_(capacity_ - 1),
        buffer_(capacity_) {}

  SpscRingBuffer(const SpscRingBuffer&) = delete;
  SpscRingBuffer& operator=(const SpscRingBuffer&) = delete;
  SpscRingBuffer(SpscRingBuffer&&) = delete;
  SpscRingBuffer& operator=(SpscRingBuffer&&) = delete;
  ~SpscRingBuffer() = default;

  // Producer-only: writes as many elements as fit; returns number written.
  [[nodiscard]] std::size_t push(std::span<const T> input) noexcept {
    const std::size_t write = write_idx_.load(std::memory_order_relaxed);
    const std::size_t read = read_idx_.load(std::memory_order_acquire);
    const std::size_t available = capacity_ - (write - read);
    const std::size_t count = std::min(input.size(), available);

    for (std::size_t i = 0; i < count; ++i) {
      buffer_[(write + i) & mask_] = input[i];
    }

    write_idx_.store(write + count, std::memory_order_release);
    return count;
  }

  // Consumer-only: reads up to output.size() elements; returns number read.
  [[nodiscard]] std::size_t pop(std::span<T> output) noexcept {
    const std::size_t read = read_idx_.load(std::memory_order_relaxed);
    const std::size_t write = write_idx_.load(std::memory_order_acquire);
    const std::size_t available = write - read;
    const std::size_t count = std::min(output.size(), available);

    for (std::size_t i = 0; i < count; ++i) {
      output[i] = buffer_[(read + i) & mask_];
    }

    read_idx_.store(read + count, std::memory_order_release);
    return count;
  }

  // Consumer-only: discards all buffered elements (used on barge-in reset).
  void clear() noexcept {
    const std::size_t write = write_idx_.load(std::memory_order_acquire);
    read_idx_.store(write, std::memory_order_release);
  }

  [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

  [[nodiscard]] std::size_t size() const noexcept {
    const std::size_t write = write_idx_.load(std::memory_order_acquire);
    const std::size_t read = read_idx_.load(std::memory_order_acquire);
    return write - read;
  }

  [[nodiscard]] bool empty() const noexcept { return size() == 0; }

 private:
  static constexpr std::size_t next_power_of_two(std::size_t n) noexcept {
    std::size_t p = 1;
    while (p < n) {
      p <<= 1U;
    }
    return p;
  }

  std::size_t capacity_;
  std::size_t mask_;
  std::vector<T> buffer_;
  alignas(64) std::atomic<std::size_t> write_idx_{0};
  alignas(64) std::atomic<std::size_t> read_idx_{0};
};

}  // namespace ancalor

#endif  // ANCALOR_SPSC_RING_BUFFER_HPP
