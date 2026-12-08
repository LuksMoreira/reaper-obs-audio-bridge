#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>

namespace bridge {
struct StereoFrame { float left{}, right{}; };

// In-process ONLY. Exactly one producer and one consumer. No concurrent reset.
// Rejects whole new blocks on overflow; pop zero-fills missing destination frames.
template<std::size_t Capacity> class SpscRing {
    static_assert(Capacity > 0 && (Capacity & (Capacity - 1)) == 0);
    static_assert(Capacity < (std::uint64_t{1} << 63));
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    std::array<StereoFrame, Capacity> data_{};
    alignas(64) std::atomic<std::uint64_t> write_{0};
    alignas(64) std::atomic<std::uint64_t> read_{0};
public:
    bool push(std::span<const StereoFrame> input) noexcept {
        const auto w = write_.load(std::memory_order_relaxed);
        const auto r = read_.load(std::memory_order_acquire);
        if (input.size() > Capacity - (w - r)) return false;
        for (std::size_t i = 0; i < input.size(); ++i)
            data_[(w + i) & (Capacity - 1)] = input[i];
        write_.store(w + input.size(), std::memory_order_release);
        return true;
    }
    std::size_t pop(std::span<StereoFrame> output) noexcept {
        const auto r = read_.load(std::memory_order_relaxed);
        const auto w = write_.load(std::memory_order_acquire);
        const auto count = output.size() < w - r ? output.size() : w - r;
        for (std::size_t i = 0; i < count; ++i)
            output[i] = data_[(r + i) & (Capacity - 1)];
        for (std::size_t i = count; i < output.size(); ++i) output[i] = {};
        read_.store(r + count, std::memory_order_release);
        return count;
    }
};
}
