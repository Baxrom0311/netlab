#pragma once
// Stream keys made from NAMES, and the check that two names never share one.
//
// PROVENANCE: ours (2026-12-31). A random stream is `Rng(seed, key, substream)`; the key of
// something that has a name -- a node, a module of a node -- is a hash of that name and of
// nothing else, so it does not depend on the order in which a network was put together
// (sim/docs/rng.md, "A stream is keyed by a name"). The hash is written out here, byte by byte,
// and is the same on every platform: never std::hash, whose value the standard leaves to the
// implementation.
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace netlab::rng {

// The 64-bit key of a name. A splitmix chain over the name's bytes, eight at a time,
// little-endian, the last word padded with zeros, closed with the length:
//     h = 0x9E3779B97F4A7C15
//     for each word w:  h = mix64 (h ^ w)
//     return mix64 (h ^ (length * 0xD6E8FEB86659FD93))
// An empty name has no word. Known answers are pinned in tests/test_name_key.cpp.
[[nodiscard]] std::uint64_t name_key(std::string_view name) noexcept;

// A key derived from another: the same name used for a second, independent stream (a node's
// own generator beside its mobility, a receiver channel beside the process that owns it).
[[nodiscard]] std::uint64_t sub_key(std::uint64_t key, std::uint64_t salt) noexcept;

// Which name holds which key. Two different names that hash to one key would draw from one
// stream and nothing would show it, so every name is claimed before its key is used and the
// second claimant of a key is refused, by both names.
class NameKeys {
public:
    using Hash = std::function<std::uint64_t(std::string_view)>;
    // `hash` is name_key unless a test substitutes one to force a collision.
    explicit NameKeys(Hash hash = {});

    // The key of `name`, recorded as held by it. Claiming the same name again answers the same
    // key. A different name already holding that key is an error whose text names both.
    [[nodiscard]] std::expected<std::uint64_t, std::string> claim(std::string_view name);
    // The key `name` was given, if it has claimed one.
    [[nodiscard]] const std::uint64_t* find(std::string_view name) const;
    [[nodiscard]] std::size_t size() const noexcept { return by_key_.size(); }
    void clear();

private:
    Hash hash_;
    std::map<std::uint64_t, std::string> by_key_;
    std::map<std::string, std::uint64_t, std::less<>> by_name_;
};

}  // namespace netlab::rng
