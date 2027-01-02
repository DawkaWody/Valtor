#pragma once

#include <cstdint>

namespace valtor::model {

/// Random numbers that are the same on every system for the same seed, unlike those
/// of the standard library's distributions. This is SplitMix64, a public domain
/// algorithm by Sebastiano Vigna: https://prng.di.unimi.it/splitmix64.c
class RandomSequence {
public:
    explicit RandomSequence(std::uint64_t seed) noexcept
        : state(seed) {}

    [[nodiscard]] std::uint64_t nextBits() noexcept {
        state += 0x9e3779b97f4a7c15U;
        std::uint64_t bits = state;
        bits = (bits ^ (bits >> 30U)) * 0xbf58476d1ce4e5b9U;
        bits = (bits ^ (bits >> 27U)) * 0x94d049bb133111ebU;
        return bits ^ (bits >> 31U);
    }

    /// From 0 up to, but not including, 1.
    [[nodiscard]] float nextShare() noexcept {
        constexpr float step = 1.0F / 16777216.0F; // 24 bits fit a float exactly.
        return static_cast<float>(nextBits() >> 40U) * step;
    }

    /// From 0 up to, but not including, the count, which must be positive.
    [[nodiscard]] int nextIndex(int count) noexcept {
        // The low numbers are more likely by a share far too small to notice.
        return static_cast<int>(nextBits() % static_cast<std::uint64_t>(count));
    }

private:
    std::uint64_t state;
};

} // namespace valtor::model
