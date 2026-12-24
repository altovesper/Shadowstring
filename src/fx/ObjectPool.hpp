#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace ss {

// Fixed-capacity pool. Storage is allocated once with the owner; acquire
// and release are O(1) and never touch the heap during play. When full,
// acquire() returns nullptr and the effect is simply skipped.
template <typename T, std::size_t N>
class ObjectPool {
    static_assert(N <= 65535, "indices are 16 bit");

public:
    ObjectPool() { clear(); }

    T* acquire() {
        if (freeCount_ == 0) return nullptr;
        std::uint16_t i = free_[--freeCount_];
        live_[i] = true;
        items_[i] = T{};
        return &items_[i];
    }

    void release(T* item) {
        auto i = static_cast<std::size_t>(item - items_.data());
        if (i >= N || !live_[i]) return;
        live_[i] = false;
        free_[freeCount_++] = static_cast<std::uint16_t>(i);
    }

    template <typename Fn>
    void forEachLive(Fn&& fn) {
        for (std::size_t i = 0; i < N; ++i)
            if (live_[i]) fn(items_[i]);
    }
    template <typename Fn>
    void forEachLive(Fn&& fn) const {
        for (std::size_t i = 0; i < N; ++i)
            if (live_[i]) fn(items_[i]);
    }

    void clear() {
        live_.fill(false);
        freeCount_ = N;
        for (std::size_t i = 0; i < N; ++i) free_[i] = static_cast<std::uint16_t>(N - 1 - i);
    }

    std::size_t liveCount() const { return N - freeCount_; }
    static constexpr std::size_t capacity() { return N; }

private:
    std::array<T, N> items_{};
    std::array<bool, N> live_{};
    std::array<std::uint16_t, N> free_{};
    std::size_t freeCount_ = N;
};

}  // namespace ss
