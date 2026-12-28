// The radio objects (sim/docs/process.md 8.1b, finding K110): every radio a WlanBuilder makes is
// an OPC_OBJTYPE_RATX / RARX module with its channel under a `channel` compound, the shape the
// reference's WLAN MAC walks at its initialisation (wireless_lan/wlan_mac.pr.c:1487-1547 as op_mko
// generates it), and the channel's `power`, `bandwidth`, `min frequency` and `data rate` are what
// the medium transmits with -- a write to one of them reaches the pipeline, as the reference's
// MAC relies on when it sets them (:1510, :1760-1765). Plus the receiver group a model may read
// and replace (op_radio_txch_rxgroup_get / _set; wlan_support.ex.c:695, :799) and the transmission
// data a delivered packet carries (op_td_get_dbl; wlan_support.ex.c:1153).
#include <cmath>
#include <limits>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "netlab/process/kp.hpp"
#include "test_helpers.hpp"

using Catch::Approx;
using namespace netlab;
using namespace netlab::wireless;
using namespace netlab::wireless::test;
using process::ObjType;

namespace {

StationOptions ad_hoc(double x, std::int64_t address, std::int64_t dest, double start) {
    StationOptions o;
    o.address = address;
    o.bss_id = kBssidNotUsed;
    o.position = Position{x, 0, 0};
    o.data_rate_bps = 1'000'000.0;
    o.transmit_power_w = 0.005;
    o.rx_power_threshold_dbm = -95.0;
    o.traffic_destination = dest;
    o.interarrival = "constant (0.1)";
    o.packet_size = "constant (1024)";
    o.start_time = start;
    if (start < 0) o.interarrival = "constant (1000.0)";
    return o;
}

ObjId channel_of(process::Network& n, ObjId module) {
    const auto comp = n.attr(module, "channel");
    REQUIRE(comp.has_value());
    REQUIRE(std::holds_alternative<ObjId>(*comp));
    const auto& kids = n.object(std::get<ObjId>(*comp)).children;
    REQUIRE(kids.size() == 1);
    return kids.front();
}

double attr_dbl(process::Network& n, ObjId obj, std::string_view name) {
    const auto v = n.attr(obj, name);
    REQUIRE(v.has_value());
    REQUIRE(std::holds_alternative<double>(*v));
    return std::get<double>(*v);
}

double max_of(const std::vector<double>& v) {
    double m = 0.0;
    for (double x : v) m = std::max(m, x);
    return m;
}

}  // namespace

TEST_CASE("a builder's radios are RATX and RARX modules with their channel objects", "[wireless][radio_objects]") {
    Scenario s;
    auto a = s.b().add_station("a", ad_hoc(0.0, 1, 2, 1.0));
    auto b = s.b().add_station("b", ad_hoc(100.0, 2, 1, -1.0));
    // Before the run the modules are still processors: the objects are made by the start hook,
    // after every other object, so no object id the builder handed out moves.
    CHECK(s.n().object(a.tx).type == ObjType::Processor);
    const std::size_t before = s.n().object_count();
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.5)).has_value());
    CHECK(s.n().errors().empty());
    for (const StationNode* st : {&a, &b}) {
        CHECK(s.n().object(st->tx).type == ObjType::RaTx);
        CHECK(s.n().object(st->rx).type == ObjType::RaRx);
        const ObjId txch = channel_of(s.n(), st->tx);
        const ObjId rxch = channel_of(s.n(), st->rx);
        CHECK(s.n().object(txch).type == ObjType::RaTxCh);
        CHECK(s.n().object(rxch).type == ObjType::RaRxCh);
        CHECK(txch >= before);  // created after everything the builder made
        // The reference's units: W, kHz, MHz, bit/s. 802.11b channel 1 is 2401-2423 MHz.
        CHECK(attr_dbl(s.n(), txch, "power") == 0.005);
        CHECK(attr_dbl(s.n(), txch, "bandwidth") == Approx(22000.0));
        CHECK(attr_dbl(s.n(), txch, "min frequency") == Approx(2401.0));
        CHECK(attr_dbl(s.n(), txch, "data rate") == 1'000'000.0);
        CHECK(attr_dbl(s.n(), rxch, "min frequency") == Approx(2401.0));
        // A MAC finds its transmitter as the reference's does: `op_topo_assoc (mac, OUT, RATX, 0)`.
        const auto out = s.n().associations(st->mac, process::TopoAssoc::Out, ObjType::RaTx);
        REQUIRE(out.size() == 1);
        CHECK(out.front() == st->tx);
        const auto in = s.n().associations(st->mac, process::TopoAssoc::In, ObjType::RaRx);
        REQUIRE(in.size() == 1);
        CHECK(in.front() == st->rx);
    }
}

namespace {
// The received power at b over a run in which a transmits with `power_w` written on its
// transmitter CHANNEL from a start hook, the way the reference's MAC writes it at its
// initialisation; 0 leaves the builder's value.
double rx_power_at_b(double power_w, std::uint32_t threads = 1) {
    Scenario s(1, 1, threads);
    auto a = s.b().add_station("a", ad_hoc(0.0, 1, 2, 1.0));
    auto b = s.b().add_station("b", ad_hoc(100.0, 2, 1, -1.0));
    if (power_w > 0)
        s.n().before_start([&a, power_w](process::Network& n) -> process::KpStatus {
            n.set_attr(channel_of(n, a.tx), "power", process::AttrValue{power_w});
            return {};
        });
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.5)).has_value());
    CHECK(s.n().errors().empty());
    return max_of(s.stat_values(b.rx, stat::kRadioRxPower));
}
}  // namespace

TEST_CASE("a power written on the transmitter channel is the power the medium transmits", "[wireless][radio_objects]") {
    const double p1 = rx_power_at_b(0.0);
    REQUIRE(p1 > 0.0);
    // Free space is linear in the transmitted power, so twice the power is twice the reception.
    const double p2 = rx_power_at_b(0.010);
    CHECK(p2 == Approx(2.0 * p1).epsilon(1e-12));
    // The same value written explicitly changes nothing.
    CHECK(rx_power_at_b(0.005) == p1);
}

TEST_CASE("a receiver group set on a transmitter channel is the one the medium uses", "[wireless][radio_objects]") {
    double heard_at_c[2] = {0.0, 0.0};
    for (bool prune : {false, true}) {
        INFO("prune " << prune);
        Scenario s;
        auto a = s.b().add_station("a", ad_hoc(0.0, 1, 2, 1.0));
        auto b = s.b().add_station("b", ad_hoc(100.0, 2, 1, -1.0));
        auto c = s.b().add_station("c", ad_hoc(-100.0, 3, 1, -1.0));
        std::vector<ObjId> got;
        s.n().before_start([&](process::Network& n) -> process::KpStatus {
            process::RadioService* rs = n.radio_service();
            REQUIRE(rs != nullptr);
            const ObjId txch = channel_of(n, a.tx);
            auto g = rs->rxgroup_get(txch, SimTime{});
            REQUIRE(g.has_value());
            got = *g;
            // Not a transmitter channel: refused.
            CHECK(rs->rxgroup_get(channel_of(n, b.rx), SimTime{}).error() == process::KpError::InvalidObject);
            CHECK(rs->rxgroup_set(txch, {channel_of(n, b.tx)}).error() == process::KpError::InvalidObject);
            if (prune) return rs->rxgroup_set(txch, {channel_of(n, b.rx)});
            return {};
        });
        REQUIRE(s.n().run_until(SimTime::from_seconds(1.5)).has_value());
        CHECK(s.n().errors().empty());
        // The stage's group: every receiver but a's own (wlan_rxgroup.ps.c:116-120), object order.
        CHECK(got == std::vector<ObjId>{channel_of(s.n(), b.rx), channel_of(s.n(), c.rx)});
        CHECK(max_of(s.stat_values(b.rx, stat::kRadioRxPower)) > 0.0);
        heard_at_c[prune ? 1 : 0] = max_of(s.stat_values(c.rx, stat::kRadioRxPower));
    }
    // c is as far from a as b is, and twice as far from b. In a's group it hears a; pruned out of
    // it, the strongest thing it hears is b's acknowledgements, from twice the distance -- which
    // under the free-space loss is a quarter of the power (measured: 1.22e-11 W pruned).
    CHECK(heard_at_c[1] > 0.0);
    CHECK(heard_at_c[1] == Catch::Approx(heard_at_c[0] / 4.0).epsilon(1e-6));
}

TEST_CASE("a delivered packet carries the reference's transmission data attributes", "[wireless][radio_objects][td]") {
    WirelessShared shared;
    process::Network net(process::NetworkConfig{});
    WlanBuilder builder(net, shared);
    auto a = builder.add_station("a", ad_hoc(0.0, 1, 2, 1.0));
    auto b = builder.add_station("b", ad_hoc(100.0, 2, 1, -1.0));
    REQUIRE(shared.make_radio_objects(net).has_value());
    packet::PacketIdGenerator ids;
    packet::Packet pk = packet::Packet::create(ids, SimTime{});
    CHECK(process::kp::op_td_get_dbl(pk, 4).error() == process::KpError::NotFound);  // never delivered
    TransmissionData td;
    td.tx = shared.ref_of(a.tx_radio);
    td.rx = shared.ref_of(b.rx_radio);
    td.rcvd_power_w = 1.25e-9;
    td.snr_db = 17.5;
    td.num_errors = 3;
    td.accept = true;
    td.start_tx = SimTime::from_seconds(1.0);
    shared.write_tda(pk, td);
    // OPC_TDA_RA_RCVD_POWER 4, _NUM_ERRORS 13, _PK_ACCEPT 14, _SNR 18, _TX_CH_OBJID 68,
    // _RX_CH_OBJID 65, _START_TX 70, _TX_FREQ 49 (MHz), _TX_POWER 52 (p_td_const.h).
    CHECK(*process::kp::op_td_get_dbl(pk, 4) == 1.25e-9);
    CHECK(*process::kp::op_td_get_int(pk, 13) == 3);
    CHECK(*process::kp::op_td_get_int(pk, 14) == 1);
    CHECK(*process::kp::op_td_get_dbl(pk, 18) == 17.5);
    CHECK(*process::kp::op_td_get_int(pk, 68) == static_cast<std::int64_t>(shared.radio(a.tx_radio).channel_obj));
    CHECK(*process::kp::op_td_get_int(pk, 65) == static_cast<std::int64_t>(shared.radio(b.rx_radio).channel_obj));
    CHECK(*process::kp::op_td_get_dbl(pk, 70) == 1.0);
    CHECK(*process::kp::op_td_get_dbl(pk, 49) == Approx(2401.0));
    CHECK(*process::kp::op_td_get_dbl(pk, 52) == 0.005);
    // Latitude is not something this medium has: unset, and said so.
    CHECK(process::kp::op_td_get_dbl(pk, 5).error() == process::KpError::NotFound);
    CHECK(!process::kp::op_td_set_dbl(pk, 71, 0.0).has_value());
    // No outage of the receiving node: OPC_TDA_RA_ND_FAIL 62 and _ND_RECOV 63 stay unset, which is
    // what the reference's stages test (`op_td_is_set`, wlan_ecc.ps.c:63, wlan_power.ps.c:144).
    CHECK_FALSE(*process::kp::op_td_is_set(pk, 62));
    CHECK_FALSE(*process::kp::op_td_is_set(pk, 63));
}

TEST_CASE("K152 a reception during a node's outage carries ND_FAIL, and ND_RECOV when it recovered within it",
          "[wireless][radio_objects][td][k152]") {
    WirelessShared shared;
    process::Network net(process::NetworkConfig{});
    WlanBuilder builder(net, shared);
    auto a = builder.add_station("a", ad_hoc(0.0, 1, 2, 1.0));
    auto b = builder.add_station("b", ad_hoc(100.0, 2, 1, -1.0));
    REQUIRE(shared.make_radio_objects(net).has_value());
    packet::PacketIdGenerator ids;
    TransmissionData td;
    td.tx = shared.ref_of(a.tx_radio);
    td.rx = shared.ref_of(b.rx_radio);
    packet::Packet failed = packet::Packet::create(ids, SimTime{});
    shared.write_tda(failed, td, SimTime::from_seconds(1.5));
    CHECK(*process::kp::op_td_is_set(failed, 62));
    CHECK(*process::kp::op_td_get_dbl(failed, 62) == 1.5);
    CHECK_FALSE(*process::kp::op_td_is_set(failed, 63));
    packet::Packet both = packet::Packet::create(ids, SimTime{});
    shared.write_tda(both, td, SimTime::from_seconds(1.5), SimTime::from_seconds(1.75));
    CHECK(*process::kp::op_td_get_dbl(both, 62) == 1.5);
    CHECK(*process::kp::op_td_get_dbl(both, 63) == 1.75);
    // A recovery without a failure is not an outage, and is not written.
    packet::Packet neither = packet::Packet::create(ids, SimTime{});
    shared.write_tda(neither, td, std::nullopt, SimTime::from_seconds(1.75));
    CHECK_FALSE(*process::kp::op_td_is_set(neither, 63));
}

TEST_CASE("the radio objects leave a run the same at every thread count", "[wireless][radio_objects][determinism]") {
    const double one = rx_power_at_b(0.010, 1);
    for (std::uint32_t t : {2u, 4u}) CHECK(rx_power_at_b(0.010, t) == one);
}
