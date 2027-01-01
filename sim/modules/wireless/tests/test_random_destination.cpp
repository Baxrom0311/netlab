// Finding K221: `wlan_mac_interface`'s "Destination Address" is "Random" (-2) in the reference's
// `.pr.m`, and a station left at it sends each packet to a destination drawn from the "MAC
// Addresses" pool (`wireless_lan/wlan_mac_interface.pr.c:329-333`, drawing with
// `oms_aa_dest_addr_get_core`, `utilities/oms/oms_auto_addr_support.ex.c:733-785`). The pool is the
// network's MAC Addresses table (sim/docs/process.md 8.2), which the native WLAN MACs join here as
// the reference's WLAN MAC joins the one package every MAC of the network shares
// (`wireless_lan/wlan_mac.pr.c:911`, `:7312`).
//
// Our own code.
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "test_helpers.hpp"

using namespace netlab;
using namespace netlab::wireless;
using namespace netlab::wireless::test;
using process::AttrValue;

namespace {

StationOptions station(double x, std::int64_t address, std::int64_t dest, double start = 0.1) {
    StationOptions o;
    o.address = address;
    o.bss_id = kBssidNotUsed;
    o.position = Position{x, 0, 0};
    o.data_rate_bps = 11'000'000.0;
    o.traffic_destination = dest;
    o.packet_size = "constant (1000)";
    o.interarrival = "constant (0.01)";
    o.start_time = start;
    return o;
}

std::optional<std::int64_t> int_attr(process::Network& net, process::ProHandle h, std::string_view name) {
    auto v = net.registry().get_attr(h, name);
    if (!v) return std::nullopt;
    if (const auto* i = std::get_if<std::int64_t>(&*v)) return *i;
    return std::nullopt;
}

}  // namespace

TEST_CASE("K221: wlan_mac_interface declares Destination Address -2, Random, as the reference's .pr.m does",
          "[wireless][k221]") {
    std::optional<std::int64_t> dflt;
    for (const auto& a : WlanMacInterface::table().attributes)
        if (a.name == "Destination Address")
            if (const auto* i = std::get_if<std::int64_t>(&a.default_value)) dflt = *i;
    REQUIRE(dflt.has_value());
    CHECK(*dflt == -2);
}

TEST_CASE("the native wlan_mac registers protocol mac, its module objid and its address, as the reference's does",
          "[wireless][k221]") {
    // wlan_mac.pr.c:7316 registers the process and :7366-7380 publishes "protocol" "mac",
    // "address" and the rest; the reference's interface finds its MAC by them (wlan_mac_interface
    // .pr.c:407-431, "module objid" and "address").
    Scenario s;
    const auto a = s.b().add_station("a", station(0.0, 7, kBroadcastAddr, -1.0));
    const auto b = s.b().add_station("b", station(10.0, 8, kBroadcastAddr, -1.0));
    REQUIRE(s.n().run_until(SimTime::from_seconds(0.001)).has_value());
    for (const auto& [st, addr] : {std::pair{a, std::int64_t{7}}, std::pair{b, std::int64_t{8}}}) {
        const auto found = s.n().registry().discover(st.node, "", {{"protocol", AttrValue{std::string("mac")}}});
        REQUIRE(found.size() == 1);
        CHECK(int_attr(s.n(), found.front(), "module objid") == static_cast<std::int64_t>(st.mac));
        CHECK(int_attr(s.n(), found.front(), "address") == addr);
    }
}

TEST_CASE("the native WLAN MACs are entries of the MAC Addresses table before the run", "[wireless][k221]") {
    Scenario s;
    const auto a = s.b().add_station("a", station(0.0, 7, kBroadcastAddr, -1.0));
    const auto b = s.b().add_station("b", station(10.0, 8, kBroadcastAddr, -1.0));
    REQUIRE(s.n().run_until(SimTime{}).has_value());
    const auto& table = s.n().mac_addresses();
    REQUIRE(table.frozen());
    REQUIRE(table.entries().size() == 2);
    CHECK(table.entries()[0] == process::MacAddressTable::Entry{7, a.mac, true});
    CHECK(table.entries()[1] == process::MacAddressTable::Entry{8, b.mac, true});
}

TEST_CASE("K221: stations at Random send each packet to another station of the table, and it takes it",
          "[wireless][k221]") {
    Scenario s;
    std::vector<StationNode> st;
    for (int i = 0; i < 3; ++i)
        st.push_back(s.b().add_station("s" + std::to_string(i + 1),
                                       station(5.0 * i, i + 1, -2, 0.1 + 0.001 * i)));
    REQUIRE(s.n().run_until(SimTime::from_seconds(1.0)).has_value());
    REQUIRE_FALSE(s.n().sim_ended());
    std::uint64_t got = 0;
    for (const auto& x : st) {
        got += s.sink_received(x);
        CHECK(s.sink_received(x) > 0);                              // each is drawn by the others
        CHECK(s.stat_sum(x.mac, stat::kDroppedRetryPackets) == 0.0);  // every draw is a station
    }
    CHECK(got > 100);
}

TEST_CASE("K221: a lone station at Random ends the run after 1024 tries, in the package's words",
          "[wireless][k221]") {
    // The table holds only the station itself, which the draw refuses as a destination
    // (oms_auto_addr_support.ex.c:770-785).
    Scenario s;
    (void)s.b().add_station("a", station(0.0, 1, -2, 0.1));
    (void)s.n().run_until(SimTime::from_seconds(1.0));
    REQUIRE(s.n().sim_ended());
    INFO(s.n().end_message());
    CHECK(s.n().end_message().find("Error in oms_auto_addr_support package:") != std::string::npos);
    CHECK(s.n().end_message().find("No random destination can be chosen after 1024 trials.") != std::string::npos);
    CHECK(s.n().end_time() == SimTime::from_seconds(0.1));
}
