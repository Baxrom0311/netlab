// D3 for the devices that hold our ip_dispatch and our ip_arp_v4 (finding I23, closed 2026-12-25):
// two library ethernet_ip_station_adv, built from their device documents and linked by one duplex
// point-to-point link, the first one's ip_traf_gen sending to the second's address.
//
// PROVENANCE: ours. What is asserted is what the reference's sources say happens:
//   - ARP finds the node's one IP process and reads IP's interface table through the module data
//     it publishes (ip/ip_arp_v4.pr.c:543-567, ip/ip_dispatch.pr.c:774), and serves the interface
//     whose output stream is IP's stream to it (ip/ip_arp_v4.pr.c:431);
//   - with ARP Sim Efficiency disabled, a datagram to an unresolved next hop is queued and one
//     ARP request is broadcast (ip_arp_v4.pr.c, ip_packet_handle / arp_request_bcast); the
//     destination answers with one unicast reply; the queued datagram is then sent;
//   - ip_traf_gen sends one packet per flow at the flow's Start Time and records each packet IP
//     hands up as "IP Traffic Generator.Traffic Received (packets/sec)" (ref/src/ip_traf_gen.pr.c:
//     203-224, :252-314, :320-363).
// Until I23 closed, every node holding both models ended the run at t = 0 on ARP's diagnosis, so
// the second station received nothing (shown red by reverting sim/modules/arp/src/ip_arp_v4.cpp).

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <format>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <variant>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "json_codec.hpp"
#include "netlab/arp/interface.hpp"
#include "netlab/apps/config.hpp"
#include "netlab/ethernet/shared.hpp"
#include "netlab/ip/config.hpp"
#include "netlab/model/coverage.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/registry/all_models.hpp"

namespace fs = std::filesystem;
using namespace netlab;
using model::NodeModel;
using process::AttrValue;
using process::ObjId;

namespace {

std::string slurp(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

const std::vector<model::Model>& library() {
    static const std::vector<model::Model> lib = [] {
        const fs::path dir(NLM_DEVICE_LIB_DIR);
        std::vector<fs::path> files;
        for (const auto& e : fs::directory_iterator(dir))
            if (e.is_regular_file() && e.path().extension() == ".json") files.push_back(e.path());
        std::sort(files.begin(), files.end());
        std::vector<model::Model> out;
        for (const auto& f : files) {
            auto m = model::json::from_json(slurp(f));
            REQUIRE(m.has_value());
            out.push_back(std::move(*m));
        }
        REQUIRE(model::apply_module_attr_presets(out, slurp(dir / "module_attr_presets.tsv")).has_value());
        return out;
    }();
    return lib;
}

const NodeModel& device(std::string_view name) {
    for (const auto& m : library())
        for (const auto& nm : m.node_models)
            if (nm.name == name) return nm;
    FAIL("no device " << name);
    throw;  // unreachable
}

constexpr std::string_view kStation = "ethernet_ip_station_adv";

// What the reference's node model gives the station's two streams between ip and arp, and the
// device library now carries: the extended attribute `ip addr index` = 0, which names the
// `Interface Information` row the stream serves (ethernet_ip_station_adv.nd.m, streams `port_0`
// and `in_port_0`). Our IP binds an interface to its streams by it (ip/src/iface_plan.cpp,
// discover_iface_streams); without it IP's one interface has no stream and is Unconnected, so the
// ARP finds no interface to serve and stays idle. Until finding K174 was closed this test wrote the
// two values itself; now it requires that they arrive from the library, and writes nothing.
void require_ip_arp_streams_tagged(const process::Network& net, const model::DeviceInstance& d) {
    int tagged = 0;
    for (const auto& [from, to] : {std::pair{"ip", "arp"}, std::pair{"arp", "ip"}}) {
        const process::ProcessorModule* m = net.module(d.module(from));
        REQUIRE(m != nullptr);
        for (const auto& o : m->out_streams()) {
            if (o.dest_module != d.module(to)) continue;
            INFO(from << " -> " << to);
            const auto v = net.attr(o.stream, "ip addr index");
            REQUIRE(v.has_value());
            REQUIRE(std::holds_alternative<std::int64_t>(*v));
            CHECK(std::get<std::int64_t>(*v) == 0);
            ++tagged;
        }
    }
    REQUIRE(tagged == 2);
}
constexpr double kStart = 1.0;

struct Outcome {
    bool ended = false;
    std::string end_message;
    std::vector<std::string> errors;
    std::size_t a_tx = 0, b_tx = 0, a_rx = 0, b_rx = 0;  // frames each transceiver took
    std::vector<process::Sample> b_rcvd;                // B's ip_traf_gen, packets IP handed up
    std::vector<process::Sample> a_sent;                // A's ip_traf_gen, packets it sent
    bool table_bound = false;                           // an address table was bound (K176)
    bool time0_may_race = true;                         // and its decision of finding K177
};

std::size_t frames(const process::Network& net, ObjId mod, bool tx) {
    const auto* s = net.local_stat(mod, tx ? "point-to-point transmitter.busy" : "point-to-point receiver.busy");
    REQUIRE(s != nullptr);
    std::size_t n = 0;
    for (const auto& x : *s)
        if (x.value == 1.0) ++n;
    return n;
}

// A and B, each an ethernet_ip_station_adv with one interface on 10.0.0.0/24, A's traffic
// generator sending `packets` packets of 100 bytes to B every 0.5 s from kStart. With `parts` = 2
// the two stations are in different partitions.
Outcome run(int packets, std::uint32_t threads = 1, std::uint32_t parts = 1, bool efficiency = false,
            const char* dest = "10.0.0.2") {
    process::NetworkConfig cfg;
    cfg.seed = 1;
    cfg.threads = threads;
    cfg.partitions = parts;
    process::Network net(cfg);
    auto env = std::make_shared<apps::AppsEnv>();
    const auto r = registry::register_all_process_models(net, env);
    REQUIRE(r.refusals.empty());
    ethernet::EthShared shared;
    ethernet::EthShared::install(net, shared);
    // The ARP exchange itself, not the global address table the efficiency mode reads.
    if (!efficiency) net.set_sim_attr("ARP Sim Efficiency", AttrValue{std::string("Disabled")});

    auto a = model::instantiate_device(net, device(kStation), "a", 0);
    REQUIRE(a.has_value());
    auto b = model::instantiate_device(net, device(kStation), "b", parts > 1 ? 1 : 0);
    REQUIRE(b.has_value());
    require_ip_arp_streams_tagged(net, *a);
    require_ip_arp_streams_tagged(net, *b);
    process::LinkAttrs la;
    la.data_rate = 1e8;
    la.delay = SimTime::from_us(1);
    REQUIRE(net.add_link("ab", process::LinkEnds{a->module("hub_tx_0_0"), a->module("hub_rx_0_0"),
                                                 b->module("hub_tx_0_0"), b->module("hub_rx_0_0")},
                         la)
                .has_value());

    const auto addr = [&](model::DeviceInstance& d, const char* ip, std::int64_t mac) {
        ip::NodeIpConfig c;
        ip::IfaceConfig f;
        f.address = ip;
        f.subnet_mask = "255.255.255.0";
        c.interfaces.push_back(f);
        ip::apply_config(net, d.module("ip"), c);
        net.set_attr(d.module("mac"), "MAC Parameters.Address", AttrValue{mac});
    };
    addr(*a, "10.0.0.1", 1);
    addr(*b, "10.0.0.2", 2);
    // The MACs registered with the address pool before the run, as the product's builder does
    // (tests/test_ptp_multichannel_devices.cpp, World::preregister): both are linked.
    shared.addresses().register_mac(a->module("mac"), 1, true);
    shared.addresses().register_mac(b->module("mac"), 2, true);

    if (packets > 0) {
        auto params = net.add_compound(a->module("traf_gen"), "Traffic Generation Parameters");
        REQUIRE(params.has_value());
        auto row = net.add_row(*params);
        REQUIRE(row.has_value());
        net.set_attr(*row, "Start Time", AttrValue{kStart});
        net.set_attr(*row, "Packet Inter-Arrival Time", AttrValue{std::string("constant (0.5)")});
        net.set_attr(*row, "Packet Size", AttrValue{std::string("constant (100)")});
        net.set_attr(*row, "Destination IP Address", AttrValue{std::string(dest)});
        net.set_attr(*row, "Type of Service", AttrValue{std::int64_t{0}});
    }
    const double until = kStart + 0.5 * packets - 0.25;  // the packets' send times, and not one more
    REQUIRE(net.run_until(SimTime::from_seconds(packets > 0 ? until : 1.0), false));

    Outcome o;
    if (const arp::AddressTable* t = arp::find_address_table(net)) {
        o.table_bound = true;
        o.time0_may_race = t->time0_lookup_may_race();
    }
    o.ended = net.sim_ended();
    o.end_message = o.ended ? net.end_message() : std::string();
    for (const auto& e : net.errors()) o.errors.push_back(e.message);
    o.a_tx = frames(net, a->module("hub_tx_0_0"), true);
    o.b_tx = frames(net, b->module("hub_tx_0_0"), true);
    o.a_rx = frames(net, a->module("hub_rx_0_0"), false);
    o.b_rx = frames(net, b->module("hub_rx_0_0"), false);
    if (const auto* s = net.local_stat(b->module("traf_gen"), "IP Traffic Generator.Traffic Received (packets/sec)"))
        o.b_rcvd.assign(s->begin(), s->end());
    if (const auto* s = net.local_stat(a->module("traf_gen"), "IP Traffic Generator.Traffic Sent (packets/sec)"))
        o.a_sent.assign(s->begin(), s->end());
    return o;
}

// The instants at which a statistic was written a non-zero value.
std::vector<SimTime> nonzero_at(const std::vector<process::Sample>& v) {
    std::vector<SimTime> out;
    for (const auto& s : v)
        if (s.value != 0.0) out.push_back(s.time);
    return out;
}

}  // namespace

TEST_CASE("two IP stations resolve each other by ARP and the datagram arrives (I23)", "[devices][ip][arp][I23]") {
    const Outcome o = run(3);
    INFO("end: " << o.end_message);
    for (const auto& e : o.errors) UNSCOPED_INFO("error: " << e);
    REQUIRE_FALSE(o.ended);
    CHECK(o.errors.empty());
    // Three packets sent at kStart, +0.5, +1.0.
    REQUIRE(nonzero_at(o.a_sent).size() == 3);
    // A: one ARP request (broadcast), then the three datagrams; the next hop is resolved once.
    // B: one ARP reply. Each frame one transceiver sends, the other's receiver takes.
    CHECK(o.a_tx == 1 + 3);
    CHECK(o.b_tx == 1);
    CHECK(o.b_rx == o.a_tx);
    CHECK(o.a_rx == o.b_tx);
    // B's IP hands each datagram up to its traffic generator, the first after the exchange.
    const auto got = nonzero_at(o.b_rcvd);
    REQUIRE(got.size() == 3);
    CHECK(got[0] > SimTime::from_seconds(kStart));
    CHECK(got[1] > SimTime::from_seconds(kStart + 0.5));
    CHECK(got[1] < SimTime::from_seconds(kStart + 0.5 + 0.001));  // resolved: no second exchange
}

TEST_CASE("with no flow neither station sends a frame", "[devices][ip][arp][I23]") {
    const Outcome o = run(0);
    REQUIRE_FALSE(o.ended);
    CHECK(o.errors.empty());
    CHECK(o.a_tx == 0);
    CHECK(o.b_tx == 0);
    CHECK(nonzero_at(o.b_rcvd).empty());
}

TEST_CASE("the two stations' run is the same at every thread count", "[devices][ip][arp][I23][determinism]") {
    // One partition: each station's `cpu` runs the reference's oms_resource_manager, which keeps
    // network-wide state in file-scope variables and is refused by name in more than one partition
    // (src/refport_fsm.cpp), so the pair cannot be split today.
    const Outcome base = run(3);
    REQUIRE_FALSE(base.ended);
    for (const std::uint32_t threads : {2u, 4u}) {
        INFO("threads " << threads);
        const Outcome o = run(3, threads);
        REQUIRE_FALSE(o.ended);
        CHECK(o.a_tx == base.a_tx);
        CHECK(o.b_tx == base.b_tx);
        CHECK(o.a_sent == base.a_sent);
        CHECK(o.b_rcvd == base.b_rcvd);
    }
}

TEST_CASE("with ARP Sim Efficiency at its default the datagrams go out at once, with no ARP frame (K176)",
          "[devices][ip][arp][K176]") {
    // The reference's efficiency mode resolves every next hop from IP's global address table,
    // which the IP support layer always holds (ip/ip_rtab_sup_v4.ex.c:26, ip_table_handle) and
    // every ARP fills at its initialisation (ip/ip_arp_v4.pr.c:488-499); a unicast datagram is then
    // sent at once (:2040-2048), and no ARP frame is ever built. Until K176 closed (2026-12-28)
    // nothing bound a table in a network of library devices, ARP warned once, and every unicast
    // datagram was destroyed: A sent no frame and B received nothing.
    const Outcome o = run(3, 1, 1, true);
    INFO("end: " << o.end_message);
    for (const auto& e : o.errors) UNSCOPED_INFO("error: " << e);
    REQUIRE_FALSE(o.ended);
    CHECK(o.errors.empty());
    REQUIRE(nonzero_at(o.a_sent).size() == 3);
    CHECK(o.table_bound);
    // Both stations hold a `cpu` running oms_resource_manager, a model confined to one partition
    // (finding K50), so their ARPs are too and a time-0 lookup would be served (finding K177).
    CHECK_FALSE(o.time0_may_race);
    CHECK(o.a_tx == 3);  // the three datagrams, and no ARP request
    CHECK(o.b_tx == 0);  // and no ARP reply
    CHECK(o.b_rx == o.a_tx);
    const auto got = nonzero_at(o.b_rcvd);
    REQUIRE(got.size() == 3);
    for (std::size_t i = 0; i < got.size(); ++i) {
        INFO("datagram " << i);
        const double sent = kStart + 0.5 * static_cast<double>(i);
        CHECK(got[i] > SimTime::from_seconds(sent));
        CHECK(got[i] < SimTime::from_seconds(sent + 0.001));  // no exchange first
    }
}

TEST_CASE("in efficiency mode a next hop no ARP registered is destroyed, and nothing is sent (K176)",
          "[devices][ip][arp][K176]") {
    // ip/ip_arp_v4.pr.c:2050-2053: a lookup that fails destroys the datagram. 10.0.0.3 is on the
    // stations' subnet and held by nobody.
    const Outcome o = run(3, 1, 1, true, "10.0.0.3");
    REQUIRE_FALSE(o.ended);
    REQUIRE(nonzero_at(o.a_sent).size() == 3);
    CHECK(o.a_tx == 0);
    CHECK(o.b_tx == 0);
    CHECK(nonzero_at(o.b_rcvd).empty());
}

TEST_CASE("the efficiency mode's run is the same at every thread count (K176)",
          "[devices][ip][arp][K176][determinism]") {
    // One partition, for the reason the cache-mode case above gives (oms_resource_manager). That
    // same confinement is what lets these ARPs look up at time 0 at all (finding K177).
    const Outcome base = run(3, 1, 1, true);
    REQUIRE_FALSE(base.ended);
    REQUIRE(base.a_tx == 3);
    for (const std::uint32_t threads : {2u, 4u}) {
        INFO("threads " << threads);
        const Outcome o = run(3, threads, 1, true);
        REQUIRE_FALSE(o.ended);
        CHECK(o.a_tx == base.a_tx);
        CHECK(o.b_tx == base.b_tx);
        CHECK(o.a_sent == base.a_sent);
        CHECK(o.b_rcvd == base.b_rcvd);
    }
}

// Finding K174, closed 2026-12-26: the library carries every stream's extended attribute as the
// node model sets it. Measured from the regenerated library the same day: 4022 streams in 214
// devices carry `ip addr index` (the extracted node models hold 4026; the other 4 are
// fddi2_gtwy_adv's, which the importer skips for its duplicate module name), and every one of the
// 213 devices holding ip_dispatch has at least one, so none of them is left with an interface that
// no stream reaches.
TEST_CASE("every library device holding ip_dispatch has its interfaces' streams tagged (K174)", "[devices][ip][k174]") {
    std::size_t tagged = 0, with_tags = 0, with_ip = 0;
    for (const auto& m : library())
        for (const auto& nm : m.node_models) {
            std::size_t here = 0;
            for (const auto& c : nm.connections)
                for (const auto& a : c.attrs)
                    if (a.name == "ip addr index") {
                        INFO(nm.name << " connection " << c.name);
                        CHECK(c.kind == model::ConnKind::Stream);
                        CHECK(a.value.kind == model::ValueKind::Int);
                        CHECK(a.value.i >= 0);
                        ++here;
                    }
            tagged += here;
            if (here > 0) ++with_tags;
            const bool ip = std::any_of(nm.modules.begin(), nm.modules.end(),
                                        [](const model::Module& x) { return x.process_model == "ip_dispatch"; });
            if (!ip) continue;
            ++with_ip;
            INFO(nm.name);
            CHECK(here > 0);
        }
    CHECK(tagged == 4022);
    CHECK(with_tags == 214);
    CHECK(with_ip == 213);
}

// Finding K220: our ip_dispatch declared `gateway` 0 (ip/src/dispatch.cpp) until 2026-12-30, where
// ip/ip_dispatch.pr.m declares "Enabled" (symbol value 1). 149 library node models leave the
// attribute at the .pr.m's default -- module_attrs.tsv lists each as a `restates` -- so in the
// reference they route, and a library router built here did not. Measured by running one: two
// ethernet_ip_station_adv on two subnets either side of a library ethernet2_gtwy_adv, A sending
// to B through the router. The router's interfaces are configured (ip::apply_config) and its
// `gateway` then written back to what the module held before, our declared default, so that the
// only difference between the runs is the value written: the declared one, or one forced.
namespace {

struct Routed {
    bool ended = false;
    std::string end_message;
    std::vector<std::string> errors;
    std::int64_t declared = -1;      // the router's `gateway` as add_module left it
    std::size_t a_tx = 0, r0_rx = 0, r1_tx = 0, b_rx = 0;
    std::vector<process::Sample> b_rcvd, a_sent;
};

Routed run_routed(std::optional<std::int64_t> gateway) {
    process::Network net(process::NetworkConfig{.seed = 1});
    auto env = std::make_shared<apps::AppsEnv>();
    const auto r = registry::register_all_process_models(net, env);
    REQUIRE(r.refusals.empty());
    ethernet::EthShared shared;
    ethernet::EthShared::install(net, shared);
    net.set_sim_attr("ARP Sim Efficiency", AttrValue{std::string("Disabled")});

    auto a = model::instantiate_device(net, device(kStation), "a");
    auto rt = model::instantiate_device(net, device("ethernet2_gtwy_adv"), "r");
    auto b = model::instantiate_device(net, device(kStation), "b");
    REQUIRE(a.has_value());
    REQUIRE(rt.has_value());
    REQUIRE(b.has_value());
    process::LinkAttrs la;
    la.data_rate = 1e8;
    la.delay = SimTime::from_us(1);
    REQUIRE(net.add_link("ar", process::LinkEnds{a->module("hub_tx_0_0"), a->module("hub_rx_0_0"),
                                                 rt->module("hub_tx_0_0"), rt->module("hub_rx_0_0")}, la)
                .has_value());
    REQUIRE(net.add_link("rb", process::LinkEnds{rt->module("hub_tx_1_0"), rt->module("hub_rx_1_0"),
                                                 b->module("hub_tx_0_0"), b->module("hub_rx_0_0")}, la)
                .has_value());

    Routed o;
    const ObjId rip = rt->module("ip");
    const auto g = net.attr(rip, "gateway");
    REQUIRE(g.has_value());
    REQUIRE(std::holds_alternative<std::int64_t>(*g));
    o.declared = std::get<std::int64_t>(*g);

    const auto iface = [](const char* ip) {
        ip::IfaceConfig f;
        f.address = ip;
        f.subnet_mask = "255.255.255.0";
        return f;
    };
    const auto host = [&](model::DeviceInstance& d, const char* ip, const char* via, std::int64_t mac) {
        ip::NodeIpConfig c;
        c.gateway = false;  // a host, as ethernet_ip_station_adv's node model sets it ("Disabled")
        c.interfaces.push_back(iface(ip));
        c.default_route = via;
        ip::apply_config(net, d.module("ip"), c);
        net.set_attr(d.module("mac"), "MAC Parameters.Address", AttrValue{mac});
        shared.addresses().register_mac(d.module("mac"), mac, true);
    };
    host(*a, "10.0.1.2", "10.0.1.1", 1);
    host(*b, "10.0.2.2", "10.0.2.1", 2);
    ip::NodeIpConfig rc;
    rc.interfaces = {iface("10.0.1.1"), iface("10.0.2.1")};
    ip::apply_config(net, rip, rc);
    net.set_attr(rip, "gateway", AttrValue{gateway.value_or(o.declared)});
    for (const auto& [mod, mac] : {std::pair{"mac_0", std::int64_t{3}}, std::pair{"mac_1", std::int64_t{4}}}) {
        net.set_attr(rt->module(mod), "MAC Parameters.Address", AttrValue{mac});
        shared.addresses().register_mac(rt->module(mod), mac, true);
    }

    auto params = net.add_compound(a->module("traf_gen"), "Traffic Generation Parameters");
    REQUIRE(params.has_value());
    auto row = net.add_row(*params);
    REQUIRE(row.has_value());
    net.set_attr(*row, "Start Time", AttrValue{kStart});
    net.set_attr(*row, "Packet Inter-Arrival Time", AttrValue{std::string("constant (0.5)")});
    net.set_attr(*row, "Packet Size", AttrValue{std::string("constant (100)")});
    net.set_attr(*row, "Destination IP Address", AttrValue{std::string("10.0.2.2")});
    net.set_attr(*row, "Type of Service", AttrValue{std::int64_t{0}});
    REQUIRE(net.run_until(SimTime::from_seconds(kStart + 0.5 * 3 - 0.25), false));

    o.ended = net.sim_ended();
    o.end_message = o.ended ? net.end_message() : std::string();
    for (const auto& e : net.errors()) o.errors.push_back(e.message);
    o.a_tx = frames(net, a->module("hub_tx_0_0"), true);
    o.r0_rx = frames(net, rt->module("hub_rx_0_0"), false);
    o.r1_tx = frames(net, rt->module("hub_tx_1_0"), true);
    o.b_rx = frames(net, b->module("hub_rx_0_0"), false);
    if (const auto* s = net.local_stat(b->module("traf_gen"), "IP Traffic Generator.Traffic Received (packets/sec)"))
        o.b_rcvd.assign(s->begin(), s->end());
    if (const auto* s = net.local_stat(a->module("traf_gen"), "IP Traffic Generator.Traffic Sent (packets/sec)"))
        o.a_sent.assign(s->begin(), s->end());
    return o;
}

}  // namespace

TEST_CASE("a library router routes at ip_dispatch's declared gateway, the .pr.m's Enabled, and not with it Disabled",
          "[devices][ip][gateway]") {
    const Routed declared = run_routed(std::nullopt);
    const Routed on = run_routed(std::int64_t{1});
    const Routed off = run_routed(std::int64_t{0});
    for (const auto* o : {&declared, &on, &off}) {
        INFO("end: " << o->end_message);
        for (const auto& e : o->errors) UNSCOPED_INFO("error: " << e);
        std::cout << "MEASURE gateway " << (o == &on ? "forced 1" : o == &off ? "forced 0" : "declared")
                  << ": declared=" << o->declared << " a_tx=" << o->a_tx << " r0_rx=" << o->r0_rx
                  << " r1_tx=" << o->r1_tx << " b_rx=" << o->b_rx << " sent=" << nonzero_at(o->a_sent).size()
                  << " received=" << nonzero_at(o->b_rcvd).size() << " errors=" << o->errors.size() << "\n";
        REQUIRE_FALSE(o->ended);
        CHECK(o->errors.empty());
        CHECK(nonzero_at(o->a_sent).size() == 3);
        CHECK(o->r0_rx > 0);  // A's frames reach the router every time
    }
    CHECK(declared.declared == 1);                   // the .pr.m's "Enabled"
    CHECK(nonzero_at(declared.b_rcvd).size() == 3);  // and so the router forwards every datagram
    CHECK(nonzero_at(on.b_rcvd).size() == 3);
    CHECK(nonzero_at(off.b_rcvd).empty());           // "Disabled", as 64 node models set it: nothing
}
