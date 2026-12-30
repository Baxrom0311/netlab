// A process's random stream is keyed by its module's NAME, not by where the module came in the
// order the network was put together (sim/docs/rng.md, "A stream is keyed by a name").
// PROVENANCE: ours (2026-12-31).
#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "netlab/rng/name_key.hpp"
#include "testnet.hpp"

using namespace netlab;
using namespace netlab::process;
using namespace netlab::process::testing;

namespace {

struct Mod {
    const char* node;
    const char* name;
};

// Builds the nodes of `first` (empty of modules), then the modules in the order given, runs
// begsim, and answers each process's first three draws by its module's full name.
std::map<std::string, std::vector<std::uint64_t>> first_draws(const std::vector<const char*>& first,
                                                               const std::vector<Mod>& mods, std::uint64_t seed = 1,
                                                               std::uint32_t partitions = 1, std::uint32_t threads = 1) {
    Network net({.seed = seed, .partitions = partitions, .threads = threads});
    std::map<std::string, std::vector<std::uint64_t>> out;
    std::mutex mu;
    auto a = add_scripted(net, "a");
    a->on_init = [&](Process& p) {
        std::vector<std::uint64_t> d{p.rng().next_u64(), p.rng().next_u64(), p.rng().next_u64()};
        std::lock_guard lk(mu);
        out[p.module().hname()] = std::move(d);
    };
    for (const char* n : first) REQUIRE(net.add_node(n, 0).has_value());
    std::uint32_t k = 0;
    for (const Mod& m : mods) (void)add_proc(net, m.node, m.name, "a", partitions > 1 ? (k++ % partitions) : 0);
    REQUIRE(net.run_until(sec(1)));
    REQUIRE(net.errors().empty());
    return out;
}

}  // namespace

TEST_CASE("a process's first draws do not depend on what was created before it", "[process][stream_key]") {
    const auto base = first_draws({}, {{"n", "a"}, {"n", "b"}, {"m", "a"}});
    REQUIRE(base.size() == 3);
    // Three processes, three streams.
    CHECK(base.at("n.a") != base.at("n.b"));
    CHECK(base.at("n.a") != base.at("m.a"));
    CHECK(base.at("n.b") != base.at("m.a"));

    // An unrelated node created first: until 2026-12-31 it gave every module after it another
    // object id, and with it another stream.
    CHECK(first_draws({"zz"}, {{"n", "a"}, {"n", "b"}, {"m", "a"}}) == base);
    // Two modules of one node in the other order: they exchanged streams.
    CHECK(first_draws({}, {{"n", "b"}, {"n", "a"}, {"m", "a"}}) == base);
    // The nodes in the other order.
    CHECK(first_draws({}, {{"m", "a"}, {"n", "a"}, {"n", "b"}}) == base);
    // More modules beside them leave these three where they were.
    {
        auto more = first_draws({}, {{"x", "q"}, {"n", "a"}, {"n", "c"}, {"n", "b"}, {"m", "a"}, {"m", "z"}});
        REQUIRE(more.size() == 6);
        for (const auto& [name, draws] : base) CHECK(more.at(name) == draws);
    }
    // The seed still decides the stream, and the name does: a renamed module draws otherwise.
    CHECK(first_draws({}, {{"n", "a"}, {"n", "b"}, {"m", "a"}}, 2) != base);
    CHECK(first_draws({}, {{"n", "a2"}}).at("n.a2") != base.at("n.a"));
}

TEST_CASE("a node's and a module's stream key is its full name's, whatever the partitioning", "[process][stream_key]") {
    Network net({.seed = 1});
    (void)add_scripted(net, "a");
    const ObjId m = add_proc(net, "n", "a", "a");
    const ObjId n = *net.find_child(0, ObjType::Node, "n");
    CHECK(net.stream_key(n) == rng::name_key("n"));
    CHECK(net.stream_key(m) == rng::name_key("n.a"));
    CHECK(net.module(m)->stream_key() == rng::name_key("n.a"));
    CHECK(net.stream_key(kInvalidObjId) == 0);
    // The same network over two partitions and two threads draws the same.
    const auto one = first_draws({}, {{"n", "a"}, {"n", "b"}, {"m", "a"}, {"k", "a"}});
    const auto two = first_draws({}, {{"n", "a"}, {"n", "b"}, {"m", "a"}, {"k", "a"}}, 1, 2, 2);
    CHECK(one == two);
}

TEST_CASE("two names that hash to one stream key: the second is refused, by both names", "[process][stream_key]") {
    // A hash that cannot tell names apart, substituted through the configuration's seam: with the
    // product's own hash a collision needs about four thousand million names to be likely.
    NetworkConfig cfg{.seed = 1};
    cfg.stream_key_hash = [](std::string_view) { return std::uint64_t{7}; };
    Network net(cfg);
    (void)add_scripted(net, "a");
    const auto first = net.add_node("first", 0);
    REQUIRE(first.has_value());
    // A second node: refused, and the refusal names both.
    const auto second = net.add_node("second", 0);
    REQUIRE_FALSE(second.has_value());
    CHECK(second.error() == KpError::Duplicate);
    const auto reported = [&](const char* x, const char* y) {
        for (const RunError& e : net.errors())
            if (e.message.find(x) != std::string::npos && e.message.find(y) != std::string::npos &&
                e.message.find("collision") != std::string::npos)
                return true;
        return false;
    };
    REQUIRE(net.errors().size() == 1);
    CHECK(reported("'first'", "'second'"));
    CHECK_FALSE(net.find_child(0, ObjType::Node, "second").has_value());
    // A module of the first node: its full name is another name on the same key, refused too.
    ModuleAttrs a;
    a.process_model = "a";
    const auto mod = net.add_module(*first, "mac", ModuleKind::Processor, a);
    REQUIRE_FALSE(mod.has_value());
    REQUIRE(net.errors().size() == 2);
    CHECK(reported("'first.mac'", "'first'"));
    CHECK_FALSE(net.find_child(*first, ObjType::Processor, "mac").has_value());
}
