// The seed rules and the sweep behind `netlab-validate sweep` (netlab/validate/sweep.hpp).
//
// A seed list named by a rule is only worth naming if the rule computes what the shipped lists
// carry, so the first thing pinned here is that the four sampled cases' own lists ARE the rule's
// output. The digits are also checked against values that do not come from this code: the
// published expansions of the two constants, at depths well past the shipped lists.
#include <unistd.h>

#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "netlab/validate/case.hpp"
#include "netlab/validate/runner.hpp"
#include "netlab/validate/sweep.hpp"

using namespace netlab::validate;

namespace {

std::vector<std::uint64_t> wide(const std::vector<std::uint32_t>& v) { return {v.begin(), v.end()}; }

const ValidationCase& shipped(const CaseCatalogue& cat, const char* id) {
    const ValidationCase* c = cat.find(id);
    REQUIRE(c != nullptr);
    return *c;
}

}  // namespace

TEST_CASE("the blocks of pi and e are the published digits", "[validate][sweep]") {
    // pi = 3.1415 9265 3589 7932 3846 2643 3832 7950 2884 1971 6939 9375 1058 2097 4944 5923
    //        0781 6406 2862 0899 ...
    const std::vector<std::uint32_t> pi = pi_blocks(1000);
    REQUIRE(pi.size() == 1000);
    CHECK(std::vector<std::uint32_t>(pi.begin(), pi.begin() + 20) ==
          std::vector<std::uint32_t>{1415, 9265, 3589, 7932, 3846, 2643, 3832, 7950, 2884, 1971,
                                     6939, 9375, 1058, 2097, 4944, 5923, 781,  6406, 2862, 899});
    // Decimal places 762 to 767 of pi are six nines ("...2113 4999 9998 3729..."), and places
    // 997 to 1000 are 1989.
    CHECK(pi[190] == 4999);
    CHECK(pi[191] == 9998);
    CHECK(pi[192] == 3729);
    CHECK(pi[249] == 1989);
    // A longer computation carries more guard-free limbs and must not change an earlier block.
    const std::vector<std::uint32_t> pi_short = pi_blocks(250);
    CHECK(std::vector<std::uint32_t>(pi.begin(), pi.begin() + 250) == pi_short);

    // e = 2.7182 8182 8459 0452 3536 0287 4713 5266 2497 7572 4709 3699 9595 7496 6967 6277
    //       2407 6630 3535 4759 4571 3821 7852 5166 4274 ...
    const std::vector<std::uint32_t> e = e_blocks(300);
    CHECK(std::vector<std::uint32_t>(e.begin(), e.begin() + 25) ==
          std::vector<std::uint32_t>{7182, 8182, 8459, 452,  3536, 287,  4713, 5266, 2497, 7572, 4709, 3699, 9595,
                                     7496, 6967, 6277, 2407, 6630, 3535, 4759, 4571, 3821, 7852, 5166, 4274});
    CHECK(std::vector<std::uint32_t>(e.begin(), e.begin() + 60) == e_blocks(60));
}

TEST_CASE("the sampled cases ship exactly what their rule computes", "[validate][sweep]") {
    const CaseCatalogue cat = builtin_cases();
    CHECK(shipped(cat, "rip-convergence").seeds == wide(pi_blocks(60)));
    CHECK(shipped(cat, "ptp-link-throughput-delay").seeds == wide(pi_blocks(10)));
    CHECK(shipped(cat, "mm1-queue").seeds == wide(e_blocks(60)));
    CHECK(shipped(cat, "aloha-bus-collisions").seeds == wide(e_blocks(24)));
}

TEST_CASE("a seed rule names a list, drops what it repeats and refuses what it cannot read",
          "[validate][sweep]") {
    const std::vector<std::uint64_t> own{11, 22, 33};
    auto r = seeds_from_rule("case", own);
    REQUIRE(r);
    CHECK(r->seeds == own);

    r = seeds_from_rule("pi:17-20", own);
    REQUIRE(r);
    CHECK(r->seeds == std::vector<std::uint64_t>{781, 6406, 2862, 899});
    CHECK(r->repeats_dropped == 0);

    r = seeds_from_rule("e:3-4", own);
    REQUIRE(r);
    CHECK(r->seeds == std::vector<std::uint64_t>{8459, 452});

    r = seeds_from_rule("range:1-10:3", own);
    REQUIRE(r);
    CHECK(r->seeds == std::vector<std::uint64_t>{1, 4, 7, 10});
    r = seeds_from_rule("range:5-7", own);
    REQUIRE(r);
    CHECK(r->seeds == std::vector<std::uint64_t>{5, 6, 7});
    // The last value of a range is the last one not past its end, including at the top of the type.
    r = seeds_from_rule("range:18446744073709551610-18446744073709551615:4", own);
    REQUIRE(r);
    CHECK(r->seeds == std::vector<std::uint64_t>{18446744073709551610ULL, 18446744073709551614ULL});

    r = seeds_from_rule("list:5,6,5,7,6", own);
    REQUIRE(r);
    CHECK(r->seeds == std::vector<std::uint64_t>{5, 6, 7});
    CHECK(r->repeats_dropped == 2);

    // Four-digit blocks repeat sooner or later; the rule keeps the first occurrence, so a long
    // list is shorter than its span by exactly the number dropped.
    r = seeds_from_rule("pi:1-1000", own);
    REQUIRE(r);
    CHECK(r->seeds.size() + r->repeats_dropped == 1000);
    CHECK(r->repeats_dropped > 0);

    for (const char* bad : {"", "pi", "pi:", "pi:0-3", "pi:5-2", "pi:a-b", "e:1", "range:3-1", "range:1-5:0",
                            "list:", "list:1,,2", "list:1,x", "tau:1-3", "case:1"}) {
        INFO(bad);
        CHECK_FALSE(seeds_from_rule(bad, own));
    }
}

TEST_CASE("a sweep measures each seed on its own, whatever the order it is asked in", "[validate][sweep]") {
    const CaseCatalogue cat = builtin_cases();
    const ValidationCase& c = shipped(cat, "rip-convergence");
    const RunnerRegistry runners = builtin_runners();
    RunOptions opt;
    opt.work_dir = std::filesystem::temp_directory_path() / ("netlab-sweep-test-" + std::to_string(::getpid()));

    const std::vector<std::uint64_t> forward{1415, 9265, 4999}, backward{4999, 9265, 1415};
    std::size_t calls = 0;
    auto a = sweep_case(c, runners, forward, opt, [&](std::size_t) { ++calls; });
    REQUIRE(a);
    CHECK(calls == 3);
    auto b = sweep_case(c, runners, backward, opt);
    REQUIRE(b);
    REQUIRE(a->stats.size() == c.stats.size());
    bool some_statistic_varies = false;
    for (const std::string& key : a->stats) {
        const std::vector<double>& va = a->values.at(key);
        const std::vector<double>& vb = b->values.at(key);
        REQUIRE(va.size() == 3);
        REQUIRE(vb.size() == 3);
        // Bit-identical, not close: the same seed is the same run.
        CHECK(va[0] == vb[2]);
        CHECK(va[1] == vb[1]);
        CHECK(va[2] == vb[0]);
        if (va[0] != va[1]) some_statistic_varies = true;
    }
    // Otherwise the three checks above could pass on a runner that ignored its seed.
    CHECK(some_statistic_varies);
    std::error_code ec;
    std::filesystem::remove_all(opt.work_dir, ec);

    // A runner that does not exist is an error, not an empty sweep.
    ValidationCase ghost = c;
    ghost.model.builder = "no-such-builder";
    CHECK_FALSE(sweep_case(ghost, runners, forward, opt));
}
