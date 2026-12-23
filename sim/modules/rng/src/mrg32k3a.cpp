// MRG32k3a: see mrg32k3a.hpp for the sources of the recurrences and the stream construction.
#include "netlab/rng/mrg32k3a.hpp"

namespace netlab::rng {
namespace {

using Mat = std::array<std::array<std::uint64_t, 3>, 3>;

constexpr std::uint64_t mulmod(std::uint64_t a, std::uint64_t b, std::uint64_t m) {
    return (a * b) % m;  // a, b < m < 2^32: the product fits in 64 bits
}

constexpr Mat matmul(const Mat& a, const Mat& b, std::uint64_t m) {
    Mat r{};
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t j = 0; j < 3; ++j)
            r[i][j] = (mulmod(a[i][0], b[0][j], m) + mulmod(a[i][1], b[1][j], m) +
                       mulmod(a[i][2], b[2][j], m)) % m;
    return r;
}

// One step of each component, as a matrix on (x[n-3], x[n-2], x[n-1]).
constexpr Mat kA1{{{0, 1, 0}, {0, 0, 1}, {Mrg32k3a::m1 - 810728, 1403580, 0}}};
constexpr Mat kA2{{{0, 1, 0}, {0, 0, 1}, {Mrg32k3a::m2 - 1370589, 0, 527612}}};

// A^(2^e) for e = 0..190: the largest power the construction needs is 2^(127+63).
struct Powers {
    std::array<Mat, 191> a1{};
    std::array<Mat, 191> a2{};
    Powers() {
        a1[0] = kA1;
        a2[0] = kA2;
        for (std::size_t e = 1; e < a1.size(); ++e) {
            a1[e] = matmul(a1[e - 1], a1[e - 1], Mrg32k3a::m1);
            a2[e] = matmul(a2[e - 1], a2[e - 1], Mrg32k3a::m2);
        }
    }
};

const Powers& powers() {
    static const Powers p;
    return p;
}

void apply(const Mat& a, std::uint64_t* v, std::uint64_t m) {
    std::uint64_t r[3];
    for (std::size_t i = 0; i < 3; ++i)
        r[i] = (mulmod(a[i][0], v[0], m) + mulmod(a[i][1], v[1], m) + mulmod(a[i][2], v[2], m)) % m;
    for (std::size_t i = 0; i < 3; ++i) v[i] = r[i];
}

void advance(std::array<std::uint64_t, 6>& s, std::uint64_t n, int by) {
    const Powers& p = powers();
    for (int bit = 0; bit < 64; ++bit) {
        if (((n >> bit) & 1u) == 0) continue;
        apply(p.a1[static_cast<std::size_t>(by + bit)], &s[0], Mrg32k3a::m1);
        apply(p.a2[static_cast<std::size_t>(by + bit)], &s[3], Mrg32k3a::m2);
    }
}

}  // namespace

Mrg32k3a::Mrg32k3a(std::uint32_t seed, std::uint64_t stream, std::uint64_t substream) noexcept {
    s_.fill(seed);
    advance(s_, stream, 127);
    advance(s_, substream, 76);
}

double Mrg32k3a::uniform() noexcept {
    const std::uint64_t p1 = (mulmod(1403580, s_[1], m1) + mulmod(m1 - 810728, s_[0], m1)) % m1;
    s_[0] = s_[1];
    s_[1] = s_[2];
    s_[2] = p1;
    const std::uint64_t p2 = (mulmod(527612, s_[5], m2) + mulmod(m2 - 1370589, s_[3], m2)) % m2;
    s_[3] = s_[4];
    s_[4] = s_[5];
    s_[5] = p2;
    const std::uint64_t d = p1 > p2 ? p1 - p2 : p1 + m1 - p2;
    constexpr double norm = 1.0 / (4294967087.0 + 1.0);
    return static_cast<double>(d) * norm;
}

}  // namespace netlab::rng
