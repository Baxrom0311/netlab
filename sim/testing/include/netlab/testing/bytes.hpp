#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string>

namespace netlab::testing {

// Why this exists instead of CHECK(a == b) over two byte vectors.
//
// Catch2 stringifies a container element by element, and for std::uint8_t that goes
// StringMaker<unsigned char> -> StringMaker<char> -> StringMaker<signed char>, whose final branch
// is `char chstr[] = "' '"; chstr[1] = value;`. Every byte >= 0x80 is negative as a signed char,
// so it takes that branch and the RAW byte lands in the expansion, which is then not valid UTF-8.
// Under --success (-s) Catch2 word-wraps that expansion through TextFlow::AnsiSkippingString,
// whose column arithmetic assumes walkable text; on those bytes its iterator unadvances past the
// start and trips Catch2's own assertion in src/catch2/internal/catch_textflow.cpp:127, which
// aborts the whole suite with SIGABRT.
//
// Measured here against Catch2 v3.7.1, on the real 6272-byte model serialisation: with the high
// bytes present the abort begins at 109 bytes of payload and 108 is fine; with every byte >= 0x80
// replaced by 'A' the same vector is fine at any length, up to all 6272. So both conditions are
// necessary - a raw non-ASCII byte AND enough text to need wrapping. It is an assert(), so it
// fires only where NDEBUG is undefined: our Debug build aborts and an optimised build stays quiet,
// which is why this went unnoticed until the suites were read with -s.
//
// It matters because -s is how the six-digit figures in sim/docs are read: a reader checking our
// own numbers hit a crash, and the natural conclusion is that the figures are invented rather than
// that Catch2 chokes on stringifying a byte vector.
//
// The fix is to hand Catch2 a short string rather than the bytes. bytes_cmp returns "equal" if
// and only if the two ranges are equal, so CHECK(bytes_cmp(a, b) == "equal") is exactly as strong
// as CHECK(a == b) - it is the same total comparison, with no tolerance and nothing skipped - and
// when they differ it names the first differing byte and both values, which is what a reader needs
// and what kilobytes of wrapped hex never gave them.
inline std::string bytes_cmp(std::span<const std::uint8_t> a, std::span<const std::uint8_t> b) {
    char buf[160];
    if (a.size() != b.size()) {
        std::snprintf(buf, sizeof buf, "sizes differ: %zu vs %zu bytes", a.size(), b.size());
        return buf;
    }
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) {
            std::snprintf(buf, sizeof buf, "differ at byte %zu of %zu: 0x%02x vs 0x%02x", i,
                          a.size(), static_cast<unsigned>(a[i]), static_cast<unsigned>(b[i]));
            return buf;
        }
    }
    return "equal";
}

// Same comparison for a char buffer (std::vector<char> from reading a file whole). Reading an
// object's bytes through a different character type is exactly what char and unsigned char are
// allowed to do, so this is a reinterpretation, not a conversion.
inline std::string bytes_cmp(std::span<const char> a, std::span<const char> b) {
    return bytes_cmp(
        std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(a.data()), a.size()),
        std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(b.data()), b.size()));
}

}  // namespace netlab::testing
