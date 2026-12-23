// Shared coax Ethernet: carrier sense through the deference process, pairwise propagation,
// collisions on the bus and the analytic vulnerable window (spec section 8).
#include <catch2/catch_test_macros.hpp>

#include "netlab/ethernet/bus.hpp"
#include "netlab/ethernet/transceiver.hpp"
#include "test_helpers.hpp"

using namespace netlab;
using namespace netlab::ethernet;
using namespace netlab::ethernet::testing;

namespace {

// `n` stations on one coax segment; station i sits `i * spacing` from the bus origin.
struct BusNet {
    Scenario s;
    BusNode bus;
    std::vector<CoaxStation> st;

    BusNet(int n, SimTime spacing, double rate = kRate10M, std::uint64_t seed = 1) : s(seed) {
        bus = s.build->add_bus("coax", n, rate);
        for (int i = 0; i < n; ++i) {
            s.build->set_tap_offset(bus, i, SimTime::from_ps(static_cast<std::int64_t>(i) * spacing.ps()));
            st.push_back(add_test_coax_station(s, std::string("S") + std::to_string(i), bus, i));
        }
    }
};

std::vector<SimTime> tx_starts(process::Network& net, ObjId tx) {
    std::vector<SimTime> out;
    for (const auto& sm : stat(net, tx, stat_name::kBusTxBusy))
        if (sm.value == 1.0) out.push_back(sm.time);
    return out;
}

}  // namespace

TEST_CASE("coax stations are half duplex on a bus and use the Ethcoax statistics", "[bus]") {
    BusNet b(2, us(1));
    set_injector(b.s.n(), b.st[0].mac_if, 1000, 1, kProtoIp);
    inject(b.s.n(), b.st[0].mac_if, SimTime::from_seconds(1.0), 1);
    REQUIRE(b.s.n().run_until(SimTime::from_seconds(2.0)));
    auto* mac = mac_of(b.s.n(), b.st[0].mac);
    REQUIRE(mac != nullptr);
    CHECK(mac->medium() == MediumKind::Bus);
    CHECK(mac->mode() == OpMode::HalfDuplex);
    CHECK(stat_sum(b.s.n(), b.st[0].mac, "Ethcoax.Load (bits)") == 1000.0);
    CHECK(llc_of(b.s.n(), b.st[1].mac_if)->received().size() == 1);
    CHECK(stat_sum(b.s.n(), b.st[1].mac, "Ethcoax.Traffic Received (bits)") == 1000.0);
}

TEST_CASE("a frame on the bus arrives after the pairwise propagation delay", "[bus][timing]") {
    const SimTime spacing = us(2);
    BusNet b(3, spacing);
    const std::uint64_t payload = 1000;
    const std::uint64_t frame_bits = payload + kMacHeaderSize;
    // S0 -> S2: the tap-to-tap delay is twice the spacing.
    set_injector(b.s.n(), b.st[0].mac_if, payload, 2, kProtoIp);
    const SimTime t0 = SimTime::from_seconds(1.0);
    inject(b.s.n(), b.st[0].mac_if, t0, 1);
    REQUIRE(b.s.n().run_until(SimTime::from_seconds(2.0)));
    const auto* rx = llc_of(b.s.n(), b.st[2].mac_if);
    REQUIRE(rx->received().size() == 1);
    CHECK(rx->received()[0].time == t0 + bit_time(frame_bits, kRate10M) + SimTime::from_ps(2 * spacing.ps()));
    CHECK(llc_of(b.s.n(), b.st[1].mac_if)->received().empty());  // not its address
}

TEST_CASE("carrier sense on the bus defers a queued frame by one interframe spacing",
          "[bus][deference]") {
    const SimTime spacing = us(1);
    BusNet b(2, spacing);
    const std::uint64_t payload = 1000;
    const std::uint64_t frame_bits = payload + kMacHeaderSize;
    set_injector(b.s.n(), b.st[0].mac_if, payload, 1, kProtoIp);
    set_injector(b.s.n(), b.st[1].mac_if, payload, 0, kProtoIp);
    const SimTime t0 = SimTime::from_seconds(1.0);
    inject(b.s.n(), b.st[0].mac_if, t0, 1);
    // S1 gets its frame while S0's transmission is already audible at its tap.
    inject(b.s.n(), b.st[1].mac_if, t0 + spacing + us(1), 1);
    REQUIRE(b.s.n().run_until(SimTime::from_seconds(2.0)));
    // The carrier at S1's tap ends at t0 + L/R + spacing; the deference process releases one
    // interframe spacing later.
    const SimTime ifs = bit_time(kIfsSize, kRate10M);
    const SimTime expected = t0 + bit_time(frame_bits, kRate10M) + spacing + ifs;
    const auto starts = tx_starts(b.s.n(), b.st[1].tx);
    REQUIRE(starts.size() == 1);
    CHECK(starts[0] == expected);
    CHECK(stat_sum(b.s.n(), b.st[1].mac, "Ethcoax.Collision Count") == 0.0);
    CHECK(llc_of(b.s.n(), b.st[0].mac_if)->received().size() == 1);
    CHECK(llc_of(b.s.n(), b.st[1].mac_if)->received().size() == 1);
}

TEST_CASE("simultaneous transmissions collide on the bus and both frames survive the backoff",
          "[bus][collision]") {
    const SimTime spacing = us(1);
    BusNet b(2, spacing);
    set_injector(b.s.n(), b.st[0].mac_if, 1000, 1, kProtoIp);
    set_injector(b.s.n(), b.st[1].mac_if, 1000, 0, kProtoIp);
    const SimTime t0 = SimTime::from_seconds(1.0);
    inject(b.s.n(), b.st[0].mac_if, t0, 1);
    inject(b.s.n(), b.st[1].mac_if, t0, 1);
    REQUIRE(b.s.n().run_until(SimTime::from_seconds(2.0)));
    CHECK(stat_sum(b.s.n(), b.st[0].mac, "Ethcoax.Collision Count") >= 1.0);
    CHECK(stat_sum(b.s.n(), b.st[1].mac, "Ethcoax.Collision Count") >= 1.0);
    CHECK(llc_of(b.s.n(), b.st[0].mac_if)->received().size() == 1);
    CHECK(llc_of(b.s.n(), b.st[1].mac_if)->received().size() == 1);
    auto* medium = proc_of<BusMedium>(b.s.n(), b.bus.medium);
    REQUIRE(medium != nullptr);
    CHECK(medium->collisions() > 0);
}

TEST_CASE("the vulnerable window on the bus is the tap-to-tap propagation delay",
          "[bus][analytic]") {
    const SimTime spacing = us(2);
    auto collisions_for = [&](SimTime delta) {
        BusNet b(2, spacing);
        set_injector(b.s.n(), b.st[0].mac_if, 1000, 1, kProtoIp);
        set_injector(b.s.n(), b.st[1].mac_if, 1000, 0, kProtoIp);
        const SimTime t0 = SimTime::from_seconds(1.0);
        inject(b.s.n(), b.st[1].mac_if, t0, 1);
        inject(b.s.n(), b.st[0].mac_if, t0 + delta, 1);
        REQUIRE(b.s.n().run_until(SimTime::from_seconds(2.0)));
        return stat_sum(b.s.n(), b.st[0].mac, "Ethcoax.Collision Count");
    };
    // Before S1's signal has travelled to S0's tap, S0 cannot sense it and collides.
    CHECK(collisions_for(SimTime{}) >= 1.0);
    CHECK(collisions_for(spacing - SimTime::from_ps(1)) >= 1.0);
    // Once the carrier is audible, S0 defers instead.
    CHECK(collisions_for(spacing) == 0.0);
    CHECK(collisions_for(spacing + us(1)) == 0.0);
}

TEST_CASE("saturated coax segment: all frames get through and the medium is well used",
          "[bus][analytic]") {
    const int stations = 4;
    BusNet b(stations, us(1));
    for (int i = 0; i < stations; ++i) {
        set_injector(b.s.n(), b.st[static_cast<std::size_t>(i)].mac_if, 12000, (i + 1) % stations, kProtoIp);
        inject(b.s.n(), b.st[static_cast<std::size_t>(i)].mac_if, SimTime{}, 20);
    }
    REQUIRE(b.s.n().run_until(SimTime::from_seconds(0.2)));
    std::size_t delivered = 0;
    for (int i = 0; i < stations; ++i)
        delivered += llc_of(b.s.n(), b.st[static_cast<std::size_t>(i)].mac_if)->received().size();
    CHECK(delivered == 80);
    // 80 frames of 12208 bits in 0.2 s at 10 Mbps is just under half the capacity, so the
    // segment was never the bottleneck and every frame made it despite the collisions.
    double collisions = 0;
    for (int i = 0; i < stations; ++i)
        collisions += stat_sum(b.s.n(), b.st[static_cast<std::size_t>(i)].mac, "Ethcoax.Collision Count");
    CHECK(collisions > 0);
}

TEST_CASE("the coax MAC publishes exactly the Ethcoax statistic set", "[bus][stats]") {
    // The studied bus MAC is a 10 Mbps model with twelve statistics and no frame bursting; the
    // statistic the deference process reads (`Frame Waiting`) is one of them.
    BusNet b(2, us(1));
    set_injector(b.s.n(), b.st[0].mac_if, 1000, 1, kProtoIp);
    inject(b.s.n(), b.st[0].mac_if, SimTime::from_seconds(1.0), 3);
    REQUIRE(b.s.n().run_until(SimTime::from_seconds(2.0)));
    for (const char* name : {"Ethcoax.Load (packets)", "Ethcoax.Load (bits)",
                             "Ethcoax.Traffic Received (packets)", "Ethcoax.Collision Count",
                             "Ethcoax.Delay (sec)", "Ethcoax.Transmission Attempts",
                             "Ethcoax.Frame Waiting"})
        CHECK(b.s.n().local_stat(b.st[0].mac, name) != nullptr);
    for (const char* name : {"Ethcoax.Burst ON/OFF", "Ethcoax.Burst Duration (sec)",
                             "Ethcoax.Burst Size (packets)", "Ethernet.Load (packets)"})
        CHECK(b.s.n().local_stat(b.st[0].mac, name) == nullptr);
    // `Frame Waiting` rises when a frame comes off the queue and is therefore in hand, and falls
    // when it goes on the wire: one pair per frame, not one write per queue change.
    const auto waiting = stat(b.s.n(), b.st[0].mac, "Ethcoax.Frame Waiting");
    REQUIRE(waiting.size() >= 3);
    CHECK(waiting.front().value == 0.0);
    CHECK(waiting.back().value == 0.0);
    CHECK(stat_count(b.s.n(), b.st[0].mac, "Ethcoax.Frame Waiting", 1.0) >= 3);
    CHECK(stat_count(b.s.n(), b.st[0].mac, "Ethcoax.Frame Waiting", 0.0) >= 1);
}

TEST_CASE("the bus medium recycles its boundary interrupt codes", "[bus]") {
    // Two codes per tap and transmission; without recycling the counter would run towards
    // INT_MAX (signed overflow, and a wrapped code would be dispatched as another interrupt).
    BusNet b(2, us(1));
    set_injector(b.s.n(), b.st[0].mac_if, 368, 1, kProtoIp);
    for (int i = 0; i < 40; ++i)
        inject(b.s.n(), b.st[0].mac_if, SimTime::from_seconds(1.0 + 0.01 * i), 1);
    REQUIRE(b.s.n().run_until(SimTime::from_seconds(2.0)));
    auto* medium = proc_of<BusMedium>(b.s.n(), b.bus.medium);
    REQUIRE(medium != nullptr);
    CHECK(medium->delivered() >= 40);
    // At most the boundaries of the transmissions in flight at one instant.
    CHECK(medium->boundary_ids_allocated() <= 2 * b.bus.taps * 2);
}

// Finding K88: the reference's objects for a coax segment built here -- a bus link per medium, and
// per station a bus transmitter, a bus receiver and the tap between them -- exist once the run has
// started, and are added after everything else so that no module's object id moves.
TEST_CASE("a coax segment is a bus link with a tap per station once the run starts", "[bus][k88]") {
    using process::ObjType;
    using process::TopoAssoc;
    BusNet b(3, us(1));
    process::Network& net = b.s.n();
    const std::size_t built = net.object_count();
    CHECK(net.objects_of(ObjType::LinkBus).empty());
    CHECK(net.object(b.st[0].tx).type == ObjType::Processor);
    set_injector(net, b.st[0].mac_if, 1000, 1, kProtoIp);
    inject(net, b.st[0].mac_if, SimTime::from_seconds(1.0), 1);
    REQUIRE(net.run_until(SimTime::from_seconds(2.0)));
    CHECK(llc_of(net, b.st[1].mac_if)->received().size() == 1);

    // One bus; per station two `channel` compounds, two channels and a tap. All of them after
    // every object the builder made.
    REQUIRE(net.object_count() == built + 1 + 3 * 5);
    const auto buses = net.objects_of(ObjType::LinkBus);
    REQUIRE(buses.size() == 1);
    const ObjId bus = buses[0];
    CHECK(bus == built);
    CHECK(net.object(bus).name == "coax");
    CHECK(net.bus(bus)->medium == b.bus.medium);
    CHECK(std::get<double>(*net.attr(bus, "data rate")) == kRate10M);
    for (const CoaxStation& s : b.st) {
        CHECK(net.object(s.tx).type == ObjType::BusTx);
        CHECK(net.object(s.rx).type == ObjType::BusRx);
        // What ethcoax/eth_mac_v2.pr.m asks at INIT's exit, in op_mko's C :758-784: the MAC's bus
        // transmitter on output stream 0, its `channel` compound, the channel and its rate.
        const auto tx = net.associations(s.mac, TopoAssoc::Out, ObjType::BusTx);
        REQUIRE(tx == std::vector<ObjId>{s.tx});
        const ObjId comp = std::get<ObjId>(*net.attr(s.tx, "channel"));
        REQUIRE(net.object(comp).children.size() == 1);
        const ObjId ch = net.object(comp).children[0];
        CHECK(net.object(ch).type == ObjType::BusTxCh);
        CHECK(std::get<double>(*net.attr(ch, "data rate")) == kRate10M);
        CHECK(net.command(ch, "abort") == std::pair{s.tx, static_cast<int>(kTrxAbort)});
        // bridges/bridge_dispatch_v2.pr.c:1933, docsis/docsis_support.ex.c:338.
        const auto taps = net.associations(s.tx, TopoAssoc::Out, ObjType::LinkTap);
        REQUIRE(taps.size() == 1);
        CHECK(net.associations(s.rx, TopoAssoc::In, ObjType::LinkTap) == taps);
        CHECK(net.associations(s.tx, TopoAssoc::Out, ObjType::LinkBus) == std::vector<ObjId>{bus});
        // ip/ip_auto_addr_sup_v4.ex.c:1877, :1892 and :4877.
        CHECK(net.connections(s.tx, bus, ObjType::LinkTap) == taps);
        CHECK(net.connections(bus, s.rx, ObjType::LinkTap) == taps);
        CHECK(net.associations(s.node, TopoAssoc::Out, ObjType::MetaLink) == std::vector<ObjId>{bus});
        // The streams to and from the medium are the bus's own, as a point link's are the link's.
        CHECK(net.associations(s.tx, TopoAssoc::Out, ObjType::Stream).empty());
        CHECK(net.associations(s.rx, TopoAssoc::In, ObjType::Stream).empty());
    }
    CHECK(net.connections(b.st[0].node, b.st[2].node, ObjType::MetaLink) == std::vector<ObjId>{bus});
    // OURS, and still there: the medium is a module in a node of its own, so the segment is also
    // a node object, which the reference's network does not hold.
    CHECK(net.object(b.bus.node).type == ObjType::Node);
}

TEST_CASE("two coax segments in two partitions are two buses", "[bus][k88]") {
    Scenario s(1, 2, 1);
    auto bus0 = s.build->add_bus("coax0", 2, kRate10M, 0);
    auto bus1 = s.build->add_bus("coax1", 2, kRate10M, 1);
    StationOptions opt;
    opt.with_traffic_stack = false;
    auto a = s.build->add_coax_station("A", bus0, 0, opt, 0);
    auto b = s.build->add_coax_station("B", bus0, 1, opt, 0);
    auto c = s.build->add_coax_station("C", bus1, 0, opt, 1);
    auto d = s.build->add_coax_station("D", bus1, 1, opt, 1);
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.01)));
    CHECK(!s.n().sim_ended());
    const auto buses = s.n().objects_of(process::ObjType::LinkBus);
    REQUIRE(buses.size() == 2);
    CHECK(s.n().bus(buses[0])->taps.size() == 2);
    CHECK(s.n().bus(buses[1])->taps.size() == 2);
    CHECK(s.n().associations(a.tx, process::TopoAssoc::Out, process::ObjType::LinkBus) == std::vector<ObjId>{buses[0]});
    CHECK(s.n().associations(d.tx, process::TopoAssoc::Out, process::ObjType::LinkBus) == std::vector<ObjId>{buses[1]});
    CHECK(s.n().connections(b.node, c.node, process::ObjType::MetaLink).empty());
}
