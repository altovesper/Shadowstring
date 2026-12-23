#pragma once

#include <cstdint>

namespace ss {

// Small deterministic generator (PCG32). Fixed seeds keep replays and
// screenshots identical across machines.
class Rng {
public:
    explicit Rng(std::uint64_t seed = 0x5348414457ull) { reseed(seed); }

    void reseed(std::uint64_t seed) {
        state_ = 0;
        next();
        state_ += seed;
        next();
    }

    std::uint32_t next() {
        std::uint64_t old = state_;
        state_ = old * 6364136223846793005ull + 1442695040888963407ull;
        auto xorshifted = static_cast<std::uint32_t>(((old >> 18u) ^ old) >> 27u);
        auto rot = static_cast<std::uint32_t>(old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((-rot) & 31u));
    }

    float unit() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); }
    float range(float lo, float hi) { return lo + (hi - lo) * unit(); }
    int range(int lo, int hiInclusive) {
        return lo + static_cast<int>(next() % static_cast<std::uint32_t>(hiInclusive - lo + 1));
    }

private:
    std::uint64_t state_ = 0;
};

// Stateless hash for decorations placed from tile coordinates.
constexpr std::uint32_t hash2(int x, int y, std::uint32_t seed = 0x9E3779B9u) {
    auto h = static_cast<std::uint32_t>(x) * 0x8DA6B343u ^ static_cast<std::uint32_t>(y) * 0xD8163841u ^ seed;
    h ^= h >> 13;
    h *= 0x85EBCA6Bu;
    h ^= h >> 16;
    return h;
}

}  // namespace ss
