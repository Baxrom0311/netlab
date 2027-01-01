// Which nodes the registry's confinement constraints join (process/confinement.hpp,
// sim/docs/process.md 8.3c). PROVENANCE: ours.
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "netlab/process/confinement.hpp"

using namespace netlab::process;

namespace {
using Models = std::vector<std::vector<std::string>>;
}

TEST_CASE("a network with nothing confined is left as it is", "[confinement]") {
    ProcessModelRegistry reg;
    const Models m{{"a"}, {"b"}, {"a"}};
    const auto g = confinement_groups(reg, m);
    CHECK(g.group == std::vector<std::size_t>{0, 1, 2});
    CHECK(g.joins.empty());
}

TEST_CASE("the nodes of one confined model are one group, numbered by the lowest node", "[confinement]") {
    ProcessModelRegistry reg;
    reg.confine_to_one_partition("m");
    const Models nodes{{"x"}, {"m", "y"}, {"z"}, {"m"}, {"m"}};
    const auto g = confinement_groups(reg, nodes);
    CHECK(g.group == std::vector<std::size_t>{0, 1, 2, 1, 1});
    REQUIRE(g.joins.size() == 1);
    CHECK(g.joins[0].nodes == std::vector<std::size_t>{1, 3, 4});
    CHECK(g.joins[0].constraint->what == "m keeps network-wide state in file-scope variables");
    CHECK(reg.confined_to_one_partition("m"));
    CHECK_FALSE(reg.confined_to_one_partition("x"));
}

TEST_CASE("constraints join per constraint, never through a model no node holds", "[confinement]") {
    // a and b share one object, b and c another. With b absent, a and c share nothing.
    ProcessModelRegistry reg;
    reg.confine_together({"a", "b"}, "obj1");
    reg.confine_together({"b", "c"}, "obj2");
    const Models without_b{{"a"}, {"c"}, {"a"}, {"c"}};
    const auto g = confinement_groups(reg, without_b);
    CHECK(g.group == std::vector<std::size_t>{0, 1, 0, 1});
    // With b on one node, all three meet there.
    const Models with_b{{"a"}, {"c"}, {"b"}, {"c"}};
    CHECK(confinement_groups(reg, with_b).group == std::vector<std::size_t>{0, 0, 0, 0});
}

TEST_CASE("the order constraints are registered in does not reach the groups", "[confinement]") {
    ProcessModelRegistry one, two;
    one.confine_together({"c", "a"}, "obj1");
    one.confine_to_one_partition("d");
    one.confine_together({"d", "e"}, "obj2");
    two.confine_together({"e", "d"}, "obj2");
    two.confine_to_one_partition("d");
    two.confine_together({"a", "c", "a"}, "obj1");
    CHECK(one.confinements() == two.confinements());
    const Models nodes{{"e"}, {"a"}, {"x"}, {"d"}, {"c"}, {"d"}};
    const auto g1 = confinement_groups(one, nodes);
    const auto g2 = confinement_groups(two, nodes);
    CHECK(g1.group == g2.group);
    CHECK(g1.group == std::vector<std::size_t>{0, 1, 2, 0, 1, 0});
    two.confine_together({}, "nothing");  // ignored
    CHECK(two.confinements().size() == 3);
}

TEST_CASE("the note names what collapsed the partitions, and only when it did", "[confinement]") {
    ProcessModelRegistry reg;
    reg.confine_to_one_partition("eth_mac_v2");
    const Models nodes{{"eth_mac_v2"}, {"eth_mac_v2"}, {"sink"}, {"eth_mac_v2"}, {"eth_mac_v2"}, {"eth_mac_v2"}};
    const std::vector<std::string> names{"s0", "s1", "k", "s2", "s3", "s4"};
    const auto g = confinement_groups(reg, nodes);
    const std::vector<std::size_t> base{0, 1, 2, 3, 4, 5};
    CHECK(confinement_note(4, 4, 2, g, base, names) ==
          "--partitions 4 gives 2 partitions (4 without confinement): eth_mac_v2 keeps network-wide state in "
          "file-scope variables, so s0, s1, s2, s3 and 1 more share one partition");
    CHECK(confinement_note(4, 4, 4, g, base, names).empty());
    const Models two{{"eth_mac_v2"}, {"x"}, {"eth_mac_v2"}};
    const auto g2 = confinement_groups(reg, two);
    CHECK(confinement_note(3, 3, 2, g2, std::vector<std::size_t>{0, 1, 2}, std::vector<std::string>{"a", "b", "c"}) ==
          "--partitions 3 gives 2 partitions (3 without confinement): eth_mac_v2 keeps network-wide state in "
          "file-scope variables, so a and c share one partition");
    // A constraint whose nodes the other rules had already grouped is not named; here a second
    // one, on the sink alone with a node of the first, did the collapsing.
    reg.confine_together({"sink", "eth_mac_v2"}, "a shared object");
    const auto gs = confinement_groups(reg, nodes);
    const std::vector<std::size_t> grouped{0, 0, 2, 0, 0, 0};
    CHECK(confinement_note(4, 2, 1, gs, grouped, names) ==
          "--partitions 4 gives 1 partition (2 without confinement): a shared object, so s0, s1, k, s2 and 2 "
          "more share one partition");
}

TEST_CASE("a constraint that joins only what a constraint already named joined is not named again",
          "[confinement]") {
    // refport registers one constraint per model that keeps network-wide state AND one per object
    // two models share (sim/docs/process.md 8.3b, 8.3c). Nodes of one such model are joined by
    // both; the note names the model's own constraint, and names the shared object only where it
    // joined two different models. Single-model constraints are named first, whatever the set's
    // order ({"a","m"} sorts before {"m"}).
    ProcessModelRegistry reg;
    reg.confine_to_one_partition("m");
    reg.confine_together({"m", "a"}, "obj is one C object shared by 2 models");
    const std::vector<std::size_t> apart{0, 1};
    const std::vector<std::string> names{"p", "q"};
    const Models same{{"m"}, {"m"}};
    CHECK(confinement_note(2, 2, 1, confinement_groups(reg, same), apart, names) ==
          "--partitions 2 gives 1 partition (2 without confinement): m keeps network-wide state in "
          "file-scope variables, so p and q share one partition");
    const Models different{{"a"}, {"m"}};
    CHECK(confinement_note(2, 2, 1, confinement_groups(reg, different), apart, names) ==
          "--partitions 2 gives 1 partition (2 without confinement): obj is one C object shared by 2 models, so "
          "p and q share one partition");
}
