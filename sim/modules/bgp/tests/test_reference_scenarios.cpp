// spec-bgp.md acceptance test 75: the four scenarios to compare against the reference simulator.
//
// Of the seventy-seven acceptance tests in section 20, two were pinned by no assertion: test 20,
// the Restart timer, which test_network.cpp now covers, and this one. Test 75 is also the only
// item of the seventy-seven marked **(reference)** rather than **(computed)**: it asks for four
// scenarios, twenty seeds each, compared against numbers captured from the real simulator. The
// capture needs the VM, so what can be built here is the half that does not: the four scenarios
// themselves, the four quantities section 20.12 names, and the measurement of whether those
// quantities depend on the seed at all. Without that last part a twenty-seed sweep is a ritual.
//
// What this file is NOT: it is not a comparison against the reference. Nothing here has a
// reference number. It produces OUR side of acceptance test 75 and pins it, so that the capture,
// when it happens, has something to compare against that cannot have drifted in the meantime.
//
// WHAT THE SEED SWEEP FOUND, and why three of the four quantities are compared and one is not.
// All of this is MEASURED on this tree, Debug (GCC 15.2.0, ASan+UBSan); see sim/docs/spec-bgp.md
// section 20.12 for the same account in prose.
//
//   updates sent per router   seed-independent in all four scenarios. Compared, exactly.
//   Loc-RIB size per router   seed-independent in all four scenarios. Compared, exactly.
//   BGP.Traffic Sent (bits)   seed-DEPENDENT, by exactly one KEEPALIVE. Compared with the
//                             keepalive term taken out; see below.
//   convergence duration      NOT PRODUCED AT ALL. Not compared; asserted absent instead.
//
// The bits/sec finding, because it is the one that decides the shape of the comparison. In
// scenario (c) r3 sent 2968 bits under seed 1415 and 3120 under seed 9265, a difference of 152
// bits, which is one KEEPALIVE exactly (acceptance test 5); the keepalive counts over the same two
// runs are 6 and 7. Nothing else moved - the UPDATE counts and the Loc-RIB sizes were identical.
// The cause is acceptance test 18, the KeepAlive jitter: the jitter decides whether the next
// keepalive falls inside the measurement window or just past its end, so a finite window holds a
// seed-dependent NUMBER of keepalives. That is a property of where the window ends, not of BGP's
// routing behaviour, and comparing the raw total against the reference as an exact number would be
// a false precision that the reference would fail for no reason. So the compared quantity here is
// the bits MINUS the keepalive contribution, which is seed-independent, and the keepalive count is
// recorded beside it rather than compared.
//
// The convergence finding. `BGP.Router Convergence Duration` and its three companions are declared
// in sim/modules/bgp/include/netlab/bgp/stats.hpp but are registered and written by NOBODY: as
// section 16.3 of the specification says, and the reference agrees, they belong to the
// `oms_routing_convergence` package, which BGP only hands the names to. That package does not
// exist anywhere under sim/modules - it appears in the documents and nowhere else - so the series
// is empty on our side. BGP's own half IS implemented and IS pinned: the four trigger sites of
// section 9.8 fire, and acceptance test 72 asserts their count. What is missing is the consumer
// that turns triggers into a duration. The test below asserts the series is EMPTY, deliberately,
// so that whoever implements `oms_routing_convergence` is sent here by a red test to extend this
// harness rather than leaving a silently uncompared quantity behind.

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "bgpnet.hpp"

using netlab::SimTime;
using namespace netlab::bgp;
using namespace netlab::bgp::testing;

namespace {

// The four quantities acceptance test 75 compares, per router, plus the per-run totals.
struct Measurement {
    std::vector<std::size_t> updates_sent;   // per router, in the scenario's router order
    std::vector<std::size_t> loc_rib_size;   // per router
    std::vector<double> bits_sent;           // per router: the sum of the bits/sec pulses
    std::vector<std::size_t> keepalives_sent;  // per router: recorded, NOT compared (see above)
    std::vector<std::size_t> total_sent;       // per router: all four message types
    std::vector<std::size_t> notifs_sent;      // per router
    std::size_t convergence_samples = 0;       // total over the routers; expected 0 (see above)

    // The keepalive contribution removed: a KEEPALIVE is 152 bits (acceptance test 5), so this is
    // the part of the traffic that does not depend on where the window happens to end.
    std::vector<double> routing_bits() const {
        std::vector<double> out;
        for (std::size_t i = 0; i < bits_sent.size(); ++i)
            out.push_back(bits_sent[i] - 152.0 * static_cast<double>(keepalives_sent[i]));
        return out;
    }

    // Acceptance test 71: OPEN has no per-type statistic, so its count is the remainder.
    std::vector<std::size_t> opens_sent() const {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < total_sent.size(); ++i)
            out.push_back(total_sent[i] - updates_sent[i] - notifs_sent[i] - keepalives_sent[i]);
        return out;
    }

    // Equality over the three comparable quantities only. The keepalive count and the raw bits
    // total are excluded on purpose, with the reason measured and recorded above.
    bool operator==(const Measurement& o) const {
        return updates_sent == o.updates_sent && loc_rib_size == o.loc_rib_size &&
               notifs_sent == o.notifs_sent && opens_sent() == o.opens_sent() &&
               routing_bits() == o.routing_bits();
    }

    // A failure has to say WHICH of the four quantities moved and on which router, or the sweep
    // reports only that two opaque structs differ (the lesson of issue #260).
    std::string text() const {
        std::string out;
        const auto row = [&out](const char* label, const auto& v) {
            out += label;
            for (const auto& x : v) out += " " + std::to_string(x);
            out += ";";
        };
        row(" updates:", updates_sent);
        row(" locrib:", loc_rib_size);
        row(" bits:", bits_sent);
        row(" routing_bits:", routing_bits());
        row(" keepalives:", keepalives_sent);
        row(" total:", total_sent);
        row(" notifs:", notifs_sent);
        row(" opens:", opens_sent());
        out += " conv_samples: " + std::to_string(convergence_samples) + ";";
        return out;
    }
};

// Reads the four quantities off a converged network.
Measurement measure(BgpNet& net, const std::vector<std::string>& routers) {
    Measurement m;
    for (const std::string& r : routers) {
        m.updates_sent.push_back(
            net.stat_events(r, stat_name::traffic_sent_pkts, BGPC_TRAF_STAT_INDEX_UPDATES));
        LocalSystemInfo* l = net.local(r);
        m.loc_rib_size.push_back(l == nullptr ? 0 : l->loc_rib.size());
        double bits = 0;
        for (const process::Sample& s : net.stat(r, stat_name::traffic_sent_bits)) bits += s.value;
        m.bits_sent.push_back(bits);
        m.convergence_samples += net.stat(r, stat_name::router_convergence_duration).size();
        m.keepalives_sent.push_back(
            net.stat_events(r, stat_name::traffic_sent_pkts, BGPC_TRAF_STAT_INDEX_KEEPALIVES));
        m.total_sent.push_back(
            net.stat_events(r, stat_name::traffic_sent_pkts, BGPC_TRAF_STAT_INDEX_TOTAL));
        m.notifs_sent.push_back(
            net.stat_events(r, stat_name::traffic_sent_pkts, BGPC_TRAF_STAT_INDEX_NOTIFS));
    }
    return m;
}


// (a) Two routers, one eBGP session, ten prefixes originated by r1.
Measurement scenario_a(std::uint64_t seed) {
    process::NetworkConfig cfg;
    cfg.seed = seed;
    BgpNet net(cfg);
    std::vector<std::string> nets;
    for (int i = 0; i < 10; ++i) nets.push_back("192.168." + std::to_string(i) + ".0/24");
    BgpSetup s1 = speaker_setup(65001, nets);
    s1.config.router.start_time = 1.0;
    s1.config.neighbors.push_back(peer_row("10.0.0.2", 65002));
    BgpSetup s2 = speaker_setup(65002);
    s2.config.router.start_time = 1.0;
    s2.config.neighbors.push_back(peer_row("10.0.0.1", 65001));
    net.add("r1", "10.0.0.1", std::move(s1));
    net.add("r2", "10.0.0.2", std::move(s2));
    net.link("r1", "r2", SimTime::from_ms(10));
    net.wake_all();
    REQUIRE(net.run(120.0));
    REQUIRE(net.established("r1") == 1);
    return measure(net, {"r1", "r2"});
}

// (b) Three routers in one AS: r2 reflects between client r1 and client r3.
Measurement scenario_b(std::uint64_t seed) {
    process::NetworkConfig cfg;
    cfg.seed = seed;
    BgpNet net(cfg);
    const auto client_row = [](std::string_view addr, AsNumber as) {
        NeighborConfig n = peer_row(addr, as);
        n.families.front().rr_client = true;
        return n;
    };
    BgpSetup s1 = speaker_setup(65001, {"192.168.0.0/16"});
    s1.config.router.start_time = 1.0;
    s1.config.neighbors.push_back(peer_row("10.0.0.2", 65001));
    BgpSetup s2 = speaker_setup(65001);
    s2.config.router.start_time = 1.0;
    s2.config.router.cluster_id = a4("9.9.9.9");
    s2.config.neighbors.push_back(client_row("10.0.0.1", 65001));
    s2.config.neighbors.push_back(client_row("10.0.0.3", 65001));
    BgpSetup s3 = speaker_setup(65001);
    s3.config.router.start_time = 1.0;
    s3.config.neighbors.push_back(peer_row("10.0.0.2", 65001));
    net.add("r1", "10.0.0.1", std::move(s1));
    net.add("r2", "10.0.0.2", std::move(s2));
    net.add("r3", "10.0.0.3", std::move(s3));
    net.link("r1", "r2", SimTime::from_ms(10));
    net.link("r2", "r3", SimTime::from_ms(10));
    net.wake_all();
    REQUIRE(net.run(120.0));
    REQUIRE(net.established("r2") == 2);
    return measure(net, {"r1", "r2", "r3"});
}

// (c) Two ASes of two routers each. The iBGP session in AS 65001 carries next-hop-self, and the
// eBGP session out of r2 carries an outbound prefix list that permits one prefix of two.
Measurement scenario_c(std::uint64_t seed) {
    process::NetworkConfig cfg;
    cfg.seed = seed;
    BgpNet net(cfg);
    BgpSetup s1 = speaker_setup(65001, {"192.168.0.0/16", "172.16.0.0/16"});
    s1.config.router.start_time = 5.0;
    NeighborConfig ibgp = peer_row("10.0.0.2", 65001);
    ibgp.families.front().next_hop_self = 1;
    s1.config.neighbors.push_back(ibgp);
    BgpSetup s2 = speaker_setup(65001);
    s2.config.router.start_time = 5.0;
    s2.config.neighbors.push_back(peer_row("10.0.0.1", 65001));
    NeighborConfig out = peer_row("10.0.0.3", 65002);
    out.families.front().filters.pre_filter_out = "only_192";
    s2.config.neighbors.push_back(out);
    BgpSetup s3 = speaker_setup(65002);
    s3.config.router.start_time = 5.0;
    s3.config.neighbors.push_back(peer_row("10.0.0.2", 65001));
    s3.config.neighbors.push_back(peer_row("10.0.0.4", 65002));
    BgpSetup s4 = speaker_setup(65002);
    s4.config.router.start_time = 5.0;
    s4.config.neighbors.push_back(peer_row("10.0.0.3", 65002));
    net.add("r1", "10.0.0.1", std::move(s1));
    net.add("r2", "10.0.0.2", std::move(s2));
    net.add("r3", "10.0.0.3", std::move(s3));
    net.add("r4", "10.0.0.4", std::move(s4));
    net.link("r1", "r2", SimTime::from_ms(10));
    net.link("r2", "r3", SimTime::from_ms(10));
    net.link("r3", "r4", SimTime::from_ms(10));
    net.wake_all();
    REQUIRE(net.run(1.0, /*final=*/false));
    SpeakerRuntime* r2 = net.speaker("r2");
    REQUIRE(r2 != nullptr);
    rtesupport::PrefixList only_192;
    only_192.name = "only_192";
    only_192.entries.push_back(rtesupport::PrefixListEntry{a4("192.168.0.0"), 16,
                                                           rtesupport::AclMatch::Permit, {}, {},
                                                           rtesupport::OverrideAction::None});
    r2->policy.filters().prefix_lists["only_192"] = std::move(only_192);
    REQUIRE(net.run(120.0));
    return measure(net, {"r1", "r2", "r3", "r4"});
}

// (d) A confederation of two member ASes (65001, 65002) under confed id 100, peering with one
// external AS (65009).
Measurement scenario_d(std::uint64_t seed) {
    process::NetworkConfig cfg;
    cfg.seed = seed;
    BgpNet net(cfg);
    const std::vector<AsNumber> members = {65001, 65002};
    BgpSetup s1 = speaker_setup(65001, {"192.168.0.0/16"});
    s1.config.router.start_time = 1.0;
    s1.config.router.confed_id = 100;
    s1.config.router.confed_peers = members;
    s1.config.neighbors.push_back(peer_row("10.0.0.2", 65002));
    BgpSetup s2 = speaker_setup(65002);
    s2.config.router.start_time = 1.0;
    s2.config.router.confed_id = 100;
    s2.config.router.confed_peers = members;
    s2.config.neighbors.push_back(peer_row("10.0.0.1", 65001));
    s2.config.neighbors.push_back(peer_row("10.0.0.3", 65009));
    BgpSetup s3 = speaker_setup(65009);
    s3.config.router.start_time = 1.0;
    s3.config.neighbors.push_back(peer_row("10.0.0.2", 100));
    net.add("r1", "10.0.0.1", std::move(s1));
    net.add("r2", "10.0.0.2", std::move(s2));
    net.add("r3", "10.0.0.3", std::move(s3));
    net.link("r1", "r2", SimTime::from_ms(10));
    net.link("r2", "r3", SimTime::from_ms(10));
    net.wake_all();
    REQUIRE(net.run(120.0));
    return measure(net, {"r1", "r2", "r3"});
}

// THE SEED LIST. Constructed from a stated rule rather than chosen, the way every sampled list in
// sim/docs/validation.md 12.3 is: the first twenty four-digit decimal blocks of pi. Acceptance
// test 75 asks for twenty seeds, and this is which twenty. A disjoint list built by the same rule
// (pi's blocks 21-40) is checked below to be sure the answer does not depend on the choice.
//
// Both lists were re-derived on this machine from a Machin-formula pi rather than copied, which is
// the whole point of validation.md 12.3: the first draft of the DISJOINT list was written from
// memory and was wrong from block 29 on (823, 664, 7446, ... where pi has 8230, 6647, 938, ...),
// so its stated rule and its contents disagreed. A seed list whose provenance is a claim rather
// than a derivation is worth nothing, and this one was caught only by recomputing it.
const std::vector<std::uint64_t> kSeeds = {1415, 9265, 3589, 7932, 3846, 2643, 3832,
                                           7950, 2884, 1971, 6939, 9375, 1058, 2097,
                                           4944, 5923, 781,  6406, 2862, 899};
const std::vector<std::uint64_t> kDisjointSeeds = {8628, 348,  2534, 2117, 679,  8214, 8086,
                                                   5132, 8230, 6647, 938,  4460, 9550, 5822,
                                                   3172, 5359, 4081, 2848, 1117, 4502};

void sweep(const char* label, Measurement (*run)(std::uint64_t),
           const std::vector<std::uint64_t>& seeds) {
    const Measurement first = run(seeds.front());
    for (std::size_t i = 1; i < seeds.size(); ++i) {
        const Measurement m = run(seeds[i]);
        INFO(label << " seed=" << seeds[i] << " against seed=" << seeds.front() << "\n  got:  "
                   << m.text() << "\n  want: " << first.text());
        CHECK(m == first);
    }
}

}  // namespace

// The seed sweep. If any of the four quantities moved with the seed, these would fail and the
// comparison against the reference would need a band instead of an equality; they pass, which is
// what licenses the exact numbers in the next test.
TEST_CASE("20.12 test 75 scenario (a) is identical over the whole seed list") {
    sweep("a", scenario_a, kSeeds);
}
TEST_CASE("20.12 test 75 scenario (b) is identical over the whole seed list") {
    sweep("b", scenario_b, kSeeds);
}
TEST_CASE("20.12 test 75 scenario (c) is identical over the whole seed list") {
    sweep("c", scenario_c, kSeeds);
}
TEST_CASE("20.12 test 75 scenario (d) is identical over the whole seed list") {
    sweep("d", scenario_d, kSeeds);
}

// A disjoint sample by the same rule. sim/docs/validation.md 12.3 is the precedent: a sampled list
// is worth nothing until a list nobody chose gives the same answer.
TEST_CASE("20.12 test 75 a disjoint seed list gives the same four measurements") {
    CHECK(scenario_a(kSeeds.front()) == scenario_a(kDisjointSeeds.front()));
    CHECK(scenario_b(kSeeds.front()) == scenario_b(kDisjointSeeds.front()));
    CHECK(scenario_c(kSeeds.front()) == scenario_c(kDisjointSeeds.front()));
    CHECK(scenario_d(kSeeds.front()) == scenario_d(kDisjointSeeds.front()));
    sweep("a-disjoint", scenario_a, kDisjointSeeds);
    sweep("d-disjoint", scenario_d, kDisjointSeeds);
}

// THE PINNED NUMBERS. The sweeps above compare runs against each other, which by itself cannot
// catch a systematic error: if BGP sent the wrong number of UPDATEs on EVERY seed, every sweep
// would still pass. These are the absolute values, so the harness can go red for a routing reason
// and so the reference capture has a fixed thing to compare against.
//
// They also reconcile EXACTLY against the computed packet sizes of section 20.2, which is an
// independent check that the traffic statistic counts what it claims. Scenario (a), r1:
//   2 OPEN x 232 + 1 NOTIFICATION x 320 + 3 KEEPALIVE x 152 + 10 UPDATE x 440 = 5640 bits.
// The two OPENs and the single NOTIFICATION are the collision of acceptance test 24: both ends
// are configured and both do an active open, so each end opens twice and sends one Cease. The
// UPDATE figure is 440 rather than acceptance test 9's 384 because these scenarios run with the
// row-17 compatibility switch OFF, which is the same 440 that test 9 names for that setting.
TEST_CASE("20.12 test 75 the four scenarios' measurements are what they are") {
    const Measurement a = scenario_a(kSeeds.front());
    CHECK(a.updates_sent == std::vector<std::size_t>{10, 0});
    CHECK(a.loc_rib_size == std::vector<std::size_t>{10, 10});
    CHECK(a.opens_sent() == std::vector<std::size_t>{2, 2});
    CHECK(a.notifs_sent == std::vector<std::size_t>{1, 1});
    CHECK(a.routing_bits() == std::vector<double>{5184.0, 784.0});
    // The bit accounting, written out: 2 OPEN + 1 NOTIFICATION + 10 UPDATE at 440.
    CHECK(a.routing_bits().at(0) == 2 * 232.0 + 320.0 + 10 * 440.0);
    CHECK(a.routing_bits().at(1) == 2 * 232.0 + 320.0);

    const Measurement b = scenario_b(kSeeds.front());
    CHECK(b.updates_sent == std::vector<std::size_t>{1, 1, 0});
    CHECK(b.loc_rib_size == std::vector<std::size_t>{1, 1, 1});
    CHECK(b.opens_sent() == std::vector<std::size_t>{2, 4, 2});
    CHECK(b.routing_bits() == std::vector<double>{1256.0, 2096.0, 784.0});

    const Measurement c = scenario_c(kSeeds.front());
    // r1 originates two prefixes and sends both to r2; r2 passes only 192.168/16 out to r3,
    // because the outbound prefix list permits that one and has no entry for the other; r3 has
    // nothing of its own to tell r4 beyond what it learned, and r4 originates nothing.
    CHECK(c.updates_sent == std::vector<std::size_t>{2, 1, 1, 0});
    CHECK(c.loc_rib_size == std::vector<std::size_t>{2, 2, 1, 1});
    CHECK(c.routing_bits() == std::vector<double>{1728.0, 1944.0, 2056.0, 784.0});

    const Measurement d = scenario_d(kSeeds.front());
    CHECK(d.updates_sent == std::vector<std::size_t>{1, 1, 0});
    CHECK(d.loc_rib_size == std::vector<std::size_t>{1, 1, 1});
    CHECK(d.routing_bits() == std::vector<double>{1288.0, 1944.0, 784.0});
}

// The tripwire described in the header comment: the convergence series has no producer today.
// When `oms_routing_convergence` is implemented this goes red, and whoever implements it extends
// the harness to compare the fourth quantity instead of leaving it silently uncompared.
TEST_CASE("20.12 test 75 the convergence duration has no producer, so it is not compared") {
    CHECK(scenario_a(kSeeds.front()).convergence_samples == 0);
    CHECK(scenario_b(kSeeds.front()).convergence_samples == 0);
    CHECK(scenario_c(kSeeds.front()).convergence_samples == 0);
    CHECK(scenario_d(kSeeds.front()).convergence_samples == 0);
}
