// A node's own generator and a receiver channel's error stream are keyed by NAMES, not by the
// order the nodes were added in (sim/docs/rng.md, "A stream is keyed by a name").
// PROVENANCE: ours (2026-12-31).
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "test_helpers.hpp"

using namespace nmtest;

namespace {

struct Shared {
    std::mutex mu;
    std::map<std::string, std::vector<std::uint64_t>> draws;  // by node name
};

// Draws three numbers from the node's generator at begin, then sends a 12 000 bit packet every
// millisecond, so that the link's bit errors exercise the far receiver channel's stream.
class Source : public ProcessBehaviour {
public:
    explicit Source(std::shared_ptr<Shared> s) : s_(std::move(s)) {}
    void begin(ModuleContext& c) override {
        std::vector<std::uint64_t> d{c.rng().next_u64(), c.rng().next_u64(), c.rng().next_u64()};
        {
            std::lock_guard lk(s_->mu);
            s_->draws[c.node_name()] = std::move(d);
        }
        c.schedule_self(SimTime::from_ms(1), 0);
    }
    void on_self(ModuleContext& c, std::uint32_t, std::uint64_t) override {
        (void)c.send(0, packet::Packet::abstract(c.ids(), c.now(), 12000));
        c.schedule_self(SimTime::from_ms(1), 0);
    }

private:
    std::shared_ptr<Shared> s_;
};

class Sink : public ProcessBehaviour {};

struct Out {
    std::map<std::string, std::vector<std::uint64_t>> draws;
    std::map<std::string, double> scalars;
};

// Hosts `a` and `b` joined by a lossy link, built in the order `order` names them, after the
// nodes of `first` (each a whole host of its own, joined to nothing).
Out run(const std::vector<std::string>& first, const std::vector<std::string>& order, std::uint64_t seed = 5) {
    Network net(seed);
    auto shared = std::make_shared<Shared>();
    std::map<std::string, PtpHost> host;
    const auto add = [&](const std::string& name) {
        host[name] = add_ptp_host(net, name, std::make_unique<Source>(shared), std::make_unique<Sink>(), Position{}, 1e7);
    };
    for (const auto& n : first) add(n);
    for (const auto& n : order) add(n);
    LinkAttrs la;
    la.delay = SimTime::from_us(10);
    la.ber = 2e-5;
    const PtpHost& a = host.at("a");
    const PtpHost& b = host.at("b");
    REQUIRE(net.add_ptp_link("ab", Endpoint{a.node, a.tx, a.rx}, Endpoint{b.node, b.tx, b.rx}, la));
    REQUIRE(run_network(net, SimTime::from_ms(300)));
    Out o;
    o.draws = shared->draws;
    for (const auto& s : net.stats().all()) {
        // Only the two linked hosts': a padding host has statistics of its own.
        if (s->owner().rfind("a", 0) != 0 && s->owner().rfind("b", 0) != 0 && s->owner().rfind("ab", 0) != 0) continue;
        o.scalars[s->owner() + "|" + s->name()] = s->scalar(net.run_start(), net.run_end());
    }
    return o;
}

bool same(const std::map<std::string, double>& x, const std::map<std::string, double>& y) {
    if (x.size() != y.size()) return false;
    for (auto ix = x.begin(), iy = y.begin(); ix != x.end(); ++ix, ++iy) {
        if (ix->first != iy->first) return false;
        if (!(std::isnan(ix->second) && std::isnan(iy->second)) && ix->second != iy->second) return false;
    }
    return true;
}

}  // namespace

TEST_CASE("netmodel: a node's draws and a link's bit errors do not depend on the order nodes were added in",
          "[netmodel][stream_key]") {
    const Out base = run({}, {"a", "b"});
    REQUIRE(base.draws.size() == 2);
    CHECK(base.draws.at("a") != base.draws.at("b"));
    REQUIRE_FALSE(base.scalars.empty());

    // The other order: until 2026-12-31 the two nodes exchanged generators and receiver streams.
    const Out swapped = run({}, {"b", "a"});
    CHECK(swapped.draws == base.draws);
    CHECK(same(swapped.scalars, base.scalars));

    // An unrelated host added first: every index after it moved, and no stream does.
    const Out padded = run({"zz"}, {"a", "b"});
    CHECK(padded.draws.at("a") == base.draws.at("a"));
    CHECK(padded.draws.at("b") == base.draws.at("b"));
    CHECK(same(padded.scalars, base.scalars));

    // The comparison can tell: another seed draws otherwise, and so does another name.
    const Out other = run({}, {"a", "b"}, 6);
    CHECK(other.draws.at("a") != base.draws.at("a"));
    CHECK_FALSE(same(other.scalars, base.scalars));
}
