// Stream keys from names (name_key.hpp): the hash's known answers and the collision refusal.
// PROVENANCE: ours (2026-12-31). The known answers were computed by a second implementation of
// the same definition (Python, arbitrary-precision integers), not by this code.
#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>

#include "netlab/rng/generator.hpp"
#include "netlab/rng/name_key.hpp"

using namespace netlab::rng;

TEST_CASE("name_key: known answers, the same on every platform", "[rng][name_key]") {
    CHECK(name_key("") == 0xe220a8397b1dcdafULL);
    CHECK(name_key("a") == 0x51f61bf9abdba5b9ULL);
    CHECK(name_key("n.a") == 0x28b12207084afc60ULL);
    CHECK(name_key("n.b") == 0x028c80550ec1aa0eULL);
    CHECK(name_key("12345678") == 0x8f8e4f820103cbf8ULL);   // exactly one word
    CHECK(name_key("123456789") == 0x844f39fa98f5f96dULL);  // one word and one byte
    CHECK(name_key("Campus Network.Office 3.node_17.wireless_lan_mac") == 0x3b0c26f37b1303d7ULL);
}

TEST_CASE("name_key: padding and length do not alias", "[rng][name_key]") {
    // A name and the same name followed by NUL bytes fill the same words; the length separates them.
    const std::string a = "abc";
    const std::string b("abc\0", 4);
    const std::string c("abc\0\0\0\0\0", 8);
    CHECK(name_key(a) != name_key(b));
    CHECK(name_key(b) != name_key(c));
    CHECK(name_key("n.a") != name_key("a.n"));
    // 100 000 names of the shape a network has: no two keys alike.
    std::set<std::uint64_t> keys;
    for (int n = 0; n < 1000; ++n)
        for (int m = 0; m < 100; ++m) keys.insert(name_key("node_" + std::to_string(n) + ".module_" + std::to_string(m)));
    CHECK(keys.size() == 100000);
    CHECK(sub_key(name_key("n"), 1) != sub_key(name_key("n"), 2));
    CHECK(sub_key(name_key("n"), 1) != name_key("n"));
}

TEST_CASE("NameKeys: a second name on a held key is refused, by both names", "[rng][name_key]") {
    NameKeys keys;
    const auto a = keys.claim("n.a");
    REQUIRE(a.has_value());
    CHECK(*a == name_key("n.a"));
    // The same name again is the same key, not a collision.
    const auto again = keys.claim("n.a");
    REQUIRE(again.has_value());
    CHECK(*again == *a);
    CHECK(keys.size() == 1);
    REQUIRE(keys.find("n.a") != nullptr);
    CHECK(*keys.find("n.a") == *a);
    CHECK(keys.find("n.b") == nullptr);

    // A forced collision: a hash that answers one key for every name.
    NameKeys forced([](std::string_view) { return std::uint64_t{42}; });
    REQUIRE(forced.claim("first.mac").has_value());
    const auto second = forced.claim("second.mac");
    REQUIRE_FALSE(second.has_value());
    CHECK(second.error().find("'first.mac'") != std::string::npos);
    CHECK(second.error().find("'second.mac'") != std::string::npos);
    CHECK(second.error().find("collision") != std::string::npos);
    // The refused name holds nothing, and the first keeps its key.
    CHECK(forced.find("second.mac") == nullptr);
    CHECK(forced.size() == 1);
    forced.clear();
    CHECK(forced.claim("second.mac").has_value());
}
