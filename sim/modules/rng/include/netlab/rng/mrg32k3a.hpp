#pragma once
// MRG32k3a (L'Ecuyer 1999, "Good parameters and implementations for combined multiple recursive
// random number generators", Operations Research 47(1); streams and substreams as in L'Ecuyer,
// Simard, Chen and Kelton 2002, "An object-oriented random-number package with many long streams
// and substreams", Operations Research 50(6)). Our own implementation in exact integer arithmetic
// from those papers' recurrences and constants.
//
// Mrg32k3a(seed, stream, substream) is the generator ns-3 builds for one random variable
// (all six state words = seed, then advanced by stream * 2^127 and substream * 2^76 steps), and
// uniform() is its output on (0,1) bit for bit, so a model hosted by sim/modules/ns3host draws the
// numbers native ns-3 draws (sim/docs/ns3host.md, "Random numbers").
#include <array>
#include <cstdint>

namespace netlab::rng {

class Mrg32k3a {
public:
    static constexpr std::uint64_t m1 = 4294967087ull;  // 2^32 - 209
    static constexpr std::uint64_t m2 = 4294944443ull;  // 2^32 - 22853

    // seed must be in [1, m2); stream advances by stream * 2^127 steps, substream by
    // substream * 2^76.
    Mrg32k3a(std::uint32_t seed, std::uint64_t stream, std::uint64_t substream) noexcept;

    // Next output in (0,1): (x1 - x2 mod m1, in [1, m1]) / (m1 + 1).
    [[nodiscard]] double uniform() noexcept;

    [[nodiscard]] const std::array<std::uint64_t, 6>& state() const noexcept { return s_; }

private:
    std::array<std::uint64_t, 6> s_{};  // x1[n-3], x1[n-2], x1[n-1], x2[n-3], x2[n-2], x2[n-1]
};

}  // namespace netlab::rng
