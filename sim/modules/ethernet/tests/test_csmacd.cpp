// Half-duplex CSMA/CD on a direct link (acceptance tests 7-9 of the Ethernet spec).
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "netlab/ethernet/transceiver.hpp"
#include "test_helpers.hpp"

using namespace netlab;
using namespace netlab::ethernet;
using namespace netlab::ethernet::testing;

namespace {

struct HdxPair {
    Scenario s;
    StationNode a, b;
    HdxPair(double rate, SimTime delay, std::uint64_t seed = 1) : s(seed) {
        a = add_test_station(s, "A", /*full_duplex=*/false);
        b = add_test_station(s, "B", /*full_duplex=*/false);
        LinkSpec spec;
        spec.rate = rate;
        spec.delay = delay;
        s.build->connect(a.port, b.port, spec);
    }
};

std::vector<SimTime> tx_starts(process::Network& net, ObjId tx) {
    std::vector<SimTime> out;
    for (const auto& sm : stat(net, tx, stat_name::kTxBusy))
        if (sm.value == 1.0) out.push_back(sm.time);
    return out;
}

}  // namespace

TEST_CASE("half duplex: both ends stay half duplex and transmit without collisions", "[hdx]") {
    const double rate = kRate10M;
    HdxPair p(rate, us(1));
    REQUIRE(mac_of(p.s.n(), p.a.mac) != nullptr);
    set_injector(p.s.n(), p.a.mac_if, 1000, 1, kProtoIp);
    inject(p.s.n(), p.a.mac_if, SimTime::from_seconds(1.0), 1);
    REQUIRE(p.s.n().run_until(SimTime::from_seconds(2.0)));
    CHECK(mac_of(p.s.n(), p.a.mac)->mode() == OpMode::HalfDuplex);
    CHECK(mac_of(p.s.n(), p.a.mac)->medium() == MediumKind::Direct);
    CHECK(mac_of(p.s.n(), p.a.mac)->slot_time() == bit_time(512, rate));
    const auto* rx = llc_of(p.s.n(), p.b.mac_if);
    REQUIRE(rx->received().size() == 1);
    CHECK(stat(p.s.n(), p.a.mac, "Ethernet.Collision Count").empty());
    // One clean send: the attempt count written at the end of the transmission is 1.
    const auto attempts = stat(p.s.n(), p.a.mac, "Ethernet.Transmission Attempts");
    REQUIRE(attempts.size() == 1);
    CHECK(attempts[0].value == 1.0);
}

TEST_CASE("half duplex deference: a frame queued inside the interframe gap starts exactly at its end",
          "[hdx][ifg]") {
    const double rate = kRate10M;
    const SimTime d = us(1);
    HdxPair p(rate, d);
    // B sends one frame; A queues a frame while B's frame is still arriving, so A defers and
    // starts one interframe gap after the end of the reception.
    const std::uint64_t payload = 1000;
    const std::uint64_t frame_bits = payload + kMacHeaderSize;
    set_injector(p.s.n(), p.b.mac_if, payload, 0, kProtoIp);
    set_injector(p.s.n(), p.a.mac_if, payload, 1, kProtoIp);
    const SimTime t0 = SimTime::from_seconds(1.0);
    inject(p.s.n(), p.b.mac_if, t0, 1);
    // B's frame occupies A's receiver from t0 + d to t0 + d + L/R.
    const SimTime rx_end = t0 + d + bit_time(frame_bits, rate);
    const SimTime ifg = bit_time(kIfsSize, rate);
    inject(p.s.n(), p.a.mac_if, rx_end - SimTime::from_ps(ifg.ps() / 2), 1);
    REQUIRE(p.s.n().run_until(SimTime::from_seconds(2.0)));

    const auto starts = tx_starts(p.s.n(), p.a.port.tx);
    REQUIRE(starts.size() == 1);
    CHECK(starts[0] == rx_end + ifg);
    CHECK(stat(p.s.n(), p.a.mac, "Ethernet.Collision Count").empty());
    CHECK(llc_of(p.s.n(), p.b.mac_if)->received().size() == 1);
}

TEST_CASE("half duplex collision: jam, abort, backoff and retransmission", "[hdx][collision]") {
    // After the first collision each station draws 0 or 1 slot, so there are four outcomes, and
    // which one a run shows is a matter of its random streams. Until 2026-12-31 this case ran one
    // seed and stated what that seed's draw gave (the stations draw differently, and A is not
    // behind B) as if it were the rule; under another draw it failed with nothing wrong
    // (sim/docs/rng.md). It now runs a fixed set of seeds, requires every run to be EXACTLY one
    // of the four outcomes, to the picosecond, and requires the set to show all four.
    //
    // A starts at t0, B half a propagation delay later. A detects the collision when B's first
    // bit arrives (t0 + d/2 + d), B when A's does (t0 + d); each jams for 32 bit times and
    // aborts, and its backoff runs from its own abort. The other's abort reaches it one
    // propagation delay later, and its channel is free then.
    const double rate = kRate10M;
    const SimTime d = us(1);  // well below the 51.2 us slot time
    const SimTime t0 = SimTime::from_seconds(1.0);
    const SimTime slot = bit_time(512, rate);
    const SimTime jam = bit_time(kJamSize, rate);
    const SimTime ifg = bit_time(kIfsSize, rate);
    const SimTime half = SimTime::from_ps(d.ps() / 2);
    const SimTime frame = bit_time(1000 + kMacHeaderSize, rate);
    const SimTime abort_a = t0 + half + d + jam;
    const SimTime abort_b = t0 + d + jam;
    const SimTime free_a = abort_b + d;  // B's abort, seen at A
    const SimTime free_b = abort_a + d;  // A's abort, seen at B
    REQUIRE(frame > slot);               // a retransmission outlasts the other's one-slot backoff
    REQUIRE(ifg > d);

    struct Outcome {
        const char* what;
        SimTime start_a, start_b;  // each station's second transmission
        bool again;                // the second transmissions collide too
    };
    const Outcome outcomes[4] = {
        // Both draw 0: both wait out the interframe gap, start half a delay apart and collide again.
        {"A 0, B 0: a second collision", free_a + ifg, free_b + ifg, true},
        // A draws 0 and sends; B's slot ends inside A's frame, so B defers to its end and the gap.
        {"A 0, B 1: B defers to A's frame", free_a + ifg, free_a + ifg + d + frame + ifg, false},
        // The mirror image: the case the old single rule ("a whole number of slots after the
        // abort, or the end of the gap") left out. A's second start is neither.
        {"A 1, B 0: A defers to B's frame", free_b + ifg + d + frame + ifg, free_b + ifg, false},
        // Both draw 1: each starts one slot after its own abort, half a delay apart, and they collide.
        {"A 1, B 1: a second collision", abort_a + slot, abort_b + slot, true},
    };
    int seen[4] = {0, 0, 0, 0};
    for (std::uint64_t seed = 1; seed <= 32; ++seed) {
        INFO("seed " << seed);
        HdxPair p(rate, d, seed);
        set_injector(p.s.n(), p.a.mac_if, 1000, 1, kProtoIp);
        set_injector(p.s.n(), p.b.mac_if, 1000, 0, kProtoIp);
        inject(p.s.n(), p.a.mac_if, t0, 1);
        inject(p.s.n(), p.b.mac_if, t0 + half, 1);
        REQUIRE(p.s.n().run_until(SimTime::from_seconds(2.0)));

        const auto starts_a = tx_starts(p.s.n(), p.a.port.tx);
        const auto starts_b = tx_starts(p.s.n(), p.b.port.tx);
        REQUIRE(starts_a.size() >= 2);
        REQUIRE(starts_b.size() >= 2);
        CHECK(starts_a[0] == t0);
        CHECK(starts_b[0] == t0 + half);
        int which = -1;
        for (int i = 0; i < 4; ++i)
            if (starts_a[1] == outcomes[i].start_a && starts_b[1] == outcomes[i].start_b) which = i;
        INFO("second starts, ps after t0: A " << (starts_a[1] - t0).ps() << ", B " << (starts_b[1] - t0).ps());
        REQUIRE(which >= 0);  // no fifth outcome
        ++seen[which];
        INFO(outcomes[which].what);
        // One collision where one station deferred to the other; two or more where the second
        // transmissions collided (a third, when the stations draw alike again from the four
        // slots, and so on). Both count the same collisions, and the backoff window doubles with
        // each: two slots after the first, four after the second.
        const double col_a = stat_sum(p.s.n(), p.a.mac, "Ethernet.Collision Count");
        const double col_b = stat_sum(p.s.n(), p.b.mac, "Ethernet.Collision Count");
        CHECK(col_a == col_b);
        if (outcomes[which].again)
            CHECK(col_a >= 2.0);
        else
            CHECK(col_a == 1.0);
        CHECK(mac_of(p.s.n(), p.a.mac)->max_backoff() == (1 << static_cast<int>(col_a)));
        CHECK(mac_of(p.s.n(), p.b.mac)->max_backoff() == (1 << static_cast<int>(col_b)));
        // Both frames get through in the end, once each.
        CHECK(llc_of(p.s.n(), p.a.mac_if)->received().size() == 1);
        CHECK(llc_of(p.s.n(), p.b.mac_if)->received().size() == 1);
    }
    // Each outcome has probability 1/4; that 32 seeds miss one of them has probability 4e-4.
    for (int i = 0; i < 4; ++i) {
        INFO(outcomes[i].what);
        CHECK(seen[i] > 0);
    }
}

TEST_CASE("late collision: the frame is discarded without a retransmission", "[hdx][collision]") {
    const double rate = kRate10M;
    // The slot time at 10 Mbps is 51.2 us; a 60 us link makes every collision a late one.
    const SimTime d = us(60);
    HdxPair p(rate, d);
    set_injector(p.s.n(), p.a.mac_if, 1000, 1, kProtoIp);
    set_injector(p.s.n(), p.b.mac_if, 1000, 0, kProtoIp);
    const SimTime t0 = SimTime::from_seconds(1.0);
    inject(p.s.n(), p.a.mac_if, t0, 1);
    inject(p.s.n(), p.b.mac_if, t0, 1);
    REQUIRE(p.s.n().run_until(SimTime::from_seconds(2.0)));

    CHECK(stat_sum(p.s.n(), p.a.mac, "Ethernet.Collision Count") == 1.0);
    CHECK(stat_sum(p.s.n(), p.b.mac, "Ethernet.Collision Count") == 1.0);
    // No retransmission: each MAC transmitted exactly once and no frame arrived.
    CHECK(tx_starts(p.s.n(), p.a.port.tx).size() == 1);
    CHECK(tx_starts(p.s.n(), p.b.port.tx).size() == 1);
    CHECK(llc_of(p.s.n(), p.a.mac_if)->received().empty());
    CHECK(llc_of(p.s.n(), p.b.mac_if)->received().empty());
    CHECK(stat(p.s.n(), p.a.mac, "Ethernet.Transmission Attempts").empty());
    bool warned = false;
    for (const std::string& line : p.s.n().logs())
        if (line.find("propagation delay exceeds the slot time") != std::string::npos) warned = true;
    CHECK(warned);
}

TEST_CASE("the backoff window doubles up to 1024 and the draws are reproducible", "[hdx][backoff]") {
    // Two saturated half-duplex stations: the collision and backoff sequence must be identical
    // for the same seed and the window must never exceed 2^10.
    auto run = [](std::uint64_t seed) {
        Scenario s(seed);
        auto a = add_test_station(s, "A", false);
        auto b = add_test_station(s, "B", false);
        LinkSpec spec;
        spec.rate = kRate10M;
        spec.delay = us(5);
        s.build->connect(a.port, b.port, spec);
        set_injector(s.n(), a.mac_if, 1000, 1, kProtoIp);
        set_injector(s.n(), b.mac_if, 1000, 0, kProtoIp);
        for (int i = 0; i < 40; ++i) {
            const SimTime t = SimTime::from_seconds(0.001 * static_cast<double>(i + 1));
            inject(s.n(), a.mac_if, t, 1);
            inject(s.n(), b.mac_if, t, 1);
        }
        REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)));
        struct Result {
            double collisions_a = 0, collisions_b = 0;
            std::size_t rx_a = 0, rx_b = 0;
            int max_backoff_a = 0;
        };
        Result r;
        r.collisions_a = stat_sum(s.n(), a.mac, "Ethernet.Collision Count");
        r.collisions_b = stat_sum(s.n(), b.mac, "Ethernet.Collision Count");
        r.rx_a = llc_of(s.n(), a.mac_if)->received().size();
        r.rx_b = llc_of(s.n(), b.mac_if)->received().size();
        r.max_backoff_a = mac_of(s.n(), a.mac)->max_backoff();
        return r;
    };
    const auto r1 = run(1);
    const auto r2 = run(1);
    const auto r3 = run(2);
    CHECK(r1.collisions_a == r2.collisions_a);
    CHECK(r1.collisions_b == r2.collisions_b);
    CHECK(r1.rx_a == r2.rx_a);
    CHECK(r1.rx_b == r2.rx_b);
    CHECK(r1.max_backoff_a == r2.max_backoff_a);
    CHECK(r1.collisions_a > 0);
    CHECK(r1.max_backoff_a <= 1024);
    CHECK(r1.max_backoff_a >= 2);
    // Both ends delivered all 40 frames (the backoff always resolves the contention).
    CHECK(r1.rx_a == 40);
    CHECK(r1.rx_b == 40);
    // A different seed gives a different collision pattern (not a different outcome).
    CHECK(r3.rx_a == 40);
}
