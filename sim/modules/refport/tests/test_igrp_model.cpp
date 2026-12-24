// igrp, the reference's IGRP process model, compiled into this product and run through its kernel
// (src/refport_igrp_models.cpp) on routers of this product's own IP (rip/tests/ripnet.hpp, with no
// RIP process), whose reference module data, route-table mirror and networks table the IP bridge
// builds (src/ip_rte_bridge.cpp).
//
// PROVENANCE: ours. Nothing here is copied from the reference. What each case asserts is what the
// reference's file says must hold; line numbers are OUR copy's (ref/src/igrp.pr.c, four on from the
// installation's own numbering).
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "../src/igrp_struct.h"
#include "../src/ref_igrp_models.hpp"
#include "../src/ref_prm_defaults.hpp"
#include "netlab/ip/processes.hpp"
#include "netlab/packet/format.hpp"
#include "netlab/packet/packet.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ip_bridge.hpp"
#include "netlab/refport/ref_process.hpp"
#include "ripnet.hpp"

namespace {

namespace np = netlab::process;
using namespace netlab::rip::testing;  // NOLINT(google-build-using-namespace)

// An IGRP router interface: the RIP suite's interface with the IGRP bit in place of RIP's, and a
// speed, which is what igrp's bandwidth and its delay table read (`Interface Speed`, bps).
netlab::ip::IfaceConfig igrp_iface(const std::string& cidr, double speed_bps) {
    netlab::ip::IfaceConfig f = rip_iface(cidr);
    f.routing_protocols = netlab::ip::rte_proto_bit::igrp;
    f.speed = speed_bps;
    return f;
}

netlab::ip::NodeIpConfig igrp_router(const std::vector<std::pair<std::string, double>>& ifs) {
    netlab::ip::NodeIpConfig c = rip_router({});
    for (std::size_t k = 0; k < ifs.size(); ++k) {
        netlab::ip::IfaceConfig f = igrp_iface(ifs[k].first, ifs[k].second);
        f.name = "IF" + std::to_string(k);
        c.interfaces.push_back(f);
    }
    return c;
}

netlab::ip::NodeIpConfig host(const std::string& cidr, double speed_bps) {
    netlab::ip::NodeIpConfig c = plain_host({cidr});
    c.interfaces.front().routing_protocols = 0;
    c.interfaces.front().speed = speed_bps;
    return c;
}

constexpr double k100M = 100e6, k10M = 10e6, kT1 = 1.544e6;

struct Cfg {
    std::uint32_t partitions = 1;  // 2: the three routers in partition 0, the two hosts in 1
    std::uint32_t threads = 1;
    double run_s = 200;
    bool rows = true;              // igrp's `Interface Information` names every interface
    bool traffic = false;          // H1 sends a datagram to H3 every 2 s from 100 s
    bool split_routers = false;    // R3 in partition 1 with the hosts: igrp in two partitions
    std::string delay_file;        // non-empty: the `IGRP Metric Component Specification File`
};

struct Run {
    std::vector<std::string> errors;
    std::vector<std::string> driver_errors;
    std::map<std::string, std::string> fib;       // node -> its IGRP routes, one per line
    std::string trace;                            // every IGRP route's (node, prefix, hop, metric) over time
    std::map<std::string, std::string> states;    // node -> igrp's state
    std::size_t sent = 0;                         // samples of the global IGRP.Traffic Sent (bits/sec)
    std::size_t received = 0;                     // ... and of IGRP.Traffic Received (bits/sec)
    std::string forwarding;                       // every IP packet statistic of every node, sample by sample
    std::uint64_t delivered_h3 = 0;               // datagrams H3 received (from H1), with traffic
    std::uint64_t delivered_h1 = 0;               // ... and H1 (from H3)
};

std::string fib_text(const netlab::ip::ModuleData& md) {
    std::ostringstream o;
    o.precision(17);
    for (const auto& e : md.fib.entries()) {
        if (e.proto != netlab::ip::RouteProto::Igrp) continue;
        o << e.prefix.to_string() << " ad " << e.admin_distance;
        for (const auto& h : e.hops) o << " via " << h.addr.to_string() << " if " << h.port.iface << " m " << h.metric;
        o << "\n";
    }
    return o.str();
}

// igrp's `IGRP Parameters` at the .pr.m's defaults, and then, if asked, one `Interface Information`
// row per interface of the node, named as IP names it, at the row's defaults: `Status` and
// `Silent Mode` "Disabled", `AS(es)` "1", `Route Filters` "None" (one empty row), no
// subinterfaces (igrp.pr.m, decoded by prm_attrs.py --full).
void configure_igrp(np::Network& net, np::ObjId igrp, std::size_t interfaces, bool rows) {
    REQUIRE(netlab::refport::prm::declare_compounds_at(net, igrp, netlab::refport::prm::index_of("igrp")).has_value());
    if (!rows) return;
    const auto params = net.attr(igrp, "IGRP Parameters");
    REQUIRE(params.has_value());
    const np::ObjId pc = std::get<np::ObjId>(*params);
    REQUIRE_FALSE(net.object(pc).children.empty());
    const np::ObjId prow = net.object(pc).children.front();
    const auto info = net.attr(prow, "Interface Information");
    REQUIRE(info.has_value());
    const np::ObjId ic = std::get<np::ObjId>(*info);
    for (std::size_t k = 0; k < interfaces; ++k) {
        const np::ObjId row = *net.add_row(ic);
        net.set_attr(row, "Name", np::AttrValue{std::string("IF") + std::to_string(k)});
        net.set_attr(row, "Status", np::AttrValue{std::int64_t{0}});
        net.set_attr(row, "Silent Mode", np::AttrValue{std::int64_t{1}});
        net.set_attr(row, "AS(es)", np::AttrValue{std::string("1")});
        const np::ObjId rf = *net.add_compound(row, "Route Filters");
        (void)net.add_row(rf);
        (void)net.add_compound(row, "Subinterface Information");
    }
}

// H1 -- R1 -- R2 -- R3 -- H3, every link its own classful network, because igrp is classful: it
// installs every destination with the natural mask of its address (ip_default_smask_create,
// ref/src/igrp.pr.c:4217-4222, :1111, :2869, :5957; igrp_support.ex.c:116). R1-R2 is 10.0.0.0/8 at
// 10 Mbit/s, R2-R3 172.16.0.0/16 on a T1, the hosts' links 192.168.1.0/24 and 192.168.4.0/24 at
// 100 Mbit/s.
Run run_igrp(Cfg c = {}) {
    Run r;
    np::NetworkConfig cfg;
    cfg.seed = 20261224;
    cfg.partitions = c.partitions;
    cfg.threads = c.threads;
    Topology t{cfg};
    REQUIRE(netlab::refport::register_igrp_models(t.net().models()).has_value());
    REQUIRE(netlab::refport::register_igrp_formats(t.net().formats()).has_value());
    const netlab::kernel::PartitionId ph = c.partitions > 1 ? 1 : 0;
    const netlab::rip::RipConfig none{};
    t.add("R1", igrp_router({{"192.168.1.1/24", k100M}, {"10.0.0.1/8", k10M}}), none, 0, {}, false);
    t.add("R2", igrp_router({{"10.0.0.2/8", k10M}, {"172.16.0.1/16", kT1}}), none, 0, {}, false);
    t.add("R3", igrp_router({{"172.16.0.2/16", kT1}, {"192.168.4.1/24", k100M}}), none, c.split_routers ? ph : 0, {},
          false);
    if (!c.delay_file.empty())
        t.net().set_sim_attr("IGRP Metric Component Specification File", np::AttrValue{c.delay_file});
    netlab::ip::NodeIpConfig h1 = host("192.168.1.2/24", k100M);
    h1.default_route = "192.168.1.1";
    netlab::ip::NodeIpConfig h3 = host("192.168.4.2/24", k100M);
    h3.default_route = "192.168.4.1";
    // With traffic, each host is a scripted sender in its `rip` module (rip/tests/ripnet.hpp): at
    // 1 s a datagram to its own router, which binds its UDP port and goes nowhere further, and then
    // forty to the other host, every 2 s, H1's from 100 s and H3's from 101 s, which only IGRP's
    // routes take past the first router. Each counts what it receives.
    std::shared_ptr<PeerHooks> from_h1, from_h3;
    const auto sender = [&](const std::string& name, const netlab::ip::NodeIpConfig& ipc, const std::string& self,
                            const std::string& gw, const std::string& other, double first) {
        auto peer = std::make_shared<PeerHooks>();
        peer->iface = 0;
        peer->src = self;
        netlab::rip::RteUpdate u;
        u.dest_net_addr = a4("10.200.0.0");
        u.dest_net_smask = a4("255.255.0.0");
        u.metric = 1;
        PeerSend bind;
        bind.at = 1.0;
        bind.dest = gw;
        bind.updates = {u};
        PeerSend p = bind;
        p.at = first;
        p.dest = other;
        p.repeat = 40;
        p.interval = 2.0;
        peer->sends = {bind, p};
        t.add_peer(name, ipc, peer, ph);
        return peer;
    };
    if (c.traffic) {
        from_h1 = sender("H1", h1, "192.168.1.2", "192.168.1.1", "192.168.4.2", 100.0);
        from_h3 = sender("H3", h3, "192.168.4.2", "192.168.4.1", "192.168.1.2", 101.0);
    } else {
        t.add_host("H1", h1, ph);
        t.add_host("H3", h3, ph);
    }
    t.connect("R1", 0, "H1", 0, SimTime::from_ms(1));
    t.connect("R1", 1, "R2", 0, SimTime::from_ms(1));
    t.connect("R2", 1, "R3", 0, SimTime::from_ms(1));
    t.connect("R3", 1, "H3", 0, SimTime::from_ms(1));
    std::map<std::string, np::ObjId> igrp;
    for (const char* name : {"R1", "R2", "R3"}) {
        np::ModuleAttrs a;
        a.process_model = "igrp";
        const auto added = t.net().add_module(t.node(name).node, "igrp", np::ModuleKind::Processor, a);
        REQUIRE(added.has_value());
        // As every gateway of the library joins them: igrp's stream 0 to and from ip_encap's 3
        // (library/devices, igrp_to_ip_encap and ip_encap_to_igrp).
        const np::ObjId encap = t.node(name).encap;
        (void)t.net().add_stream(*added, encap, StreamAttrs{0, 3, SimTime{}, IntrptMethod::Scheduled});
        (void)t.net().add_stream(encap, *added, StreamAttrs{3, 0, SimTime{}, IntrptMethod::Scheduled});
        configure_igrp(t.net(), *added, 2, c.rows);
        igrp[name] = *added;
    }
    // A trace of the route tables: each IGRP route of each router, every 10 s.
    std::ostringstream trace;
    for (double at = 10; at <= c.run_s; at += 10) {
        (void)t.run(sec(at), at + 10 > c.run_s);
        for (const char* name : {"R1", "R2", "R3"}) {
            const auto* md = t.ip_data(name);
            if (md != nullptr) trace << at << " " << name << "\n" << fib_text(*md);
        }
    }
    r.trace = trace.str();
    for (const char* name : {"R1", "R2", "R3"}) {
        const auto* md = t.ip_data(name);
        r.fib[name] = md == nullptr ? std::string("<no module data>") : fib_text(*md);
        np::ProcessorModule* m = t.net().module(igrp[name]);
        REQUIRE(m != nullptr);
        np::Process* p = m->process(m->root());
        REQUIRE(p != nullptr);
        r.states[name] = std::string(p->engine().state_name());
        if (auto* rp = dynamic_cast<netlab::refport::RefProcess*>(p))
            for (const auto& e : rp->driver_errors()) r.driver_errors.push_back(std::string(name) + ": " + e);
    }
    for (const auto& [name, idx] : t.net().global_stat_keys())
        if (name == "IGRP.Traffic Sent (bits/sec)") r.sent += t.net().global_stat(name, idx).size();
        else if (name == "IGRP.Traffic Received (bits/sec)") r.received += t.net().global_stat(name, idx).size();
    for (const auto& e : t.net().errors()) r.errors.push_back(e.message);
    // The forwarding trace: every sample of every IP packet statistic of every node, in node order.
    std::ostringstream fw;
    fw.precision(17);
    for (const char* name : {"R1", "R2", "R3", "H1", "H3"}) {
        for (const char* st : {"IP.Traffic Sent (packets/sec)", "IP.Traffic Received (packets/sec)",
                               "IP.Traffic Dropped (packets/sec)"}) {
            const auto* v = t.net().local_stat(t.node(name).ip, st);
            fw << name << " " << st << ":";
            if (v != nullptr)
                for (const auto& smp : *v) fw << " " << smp.time.seconds() << "=" << smp.value;
            fw << "\n";
        }
    }
    r.forwarding = fw.str();
    if (from_h1 && from_h3) {
        r.delivered_h3 = from_h3->received;
        r.delivered_h1 = from_h1->received;
    }
    return r;
}

// igrp's composite metric with the default coefficients K1 = K3 = 1, K2 = K4 = K5 = 0
// (igrp_metric_compute, ref/src/igrp.pr.c:1653-1700): the inverse bandwidth of the slowest link,
// 10^7 / kbit/s with its fraction dropped (:1675), plus the sum of the delays, each looked up in
// the delay table by its interface's speed because the interface's delay is "Default"
// (igrp_intf_info_read, :3966-3972; igrp_delay_from_iface_speed_compute, :1574-1621) -- over the
// reference's own ref/data/igrp_metric_compute_support.gdf: 100 Mbit/s 10, 10 Mbit/s 100, T1 2000.
// A route's delay is the sum over the interfaces it was received on and the destination's own.
double metric(double slowest_bps, double delay_sum) { return std::floor(1e7 / (slowest_bps / 1000.0)) + delay_sum; }

std::string route(const std::string& prefix, const std::string& via, int iface, double m) {
    std::ostringstream o;
    o.precision(17);
    o << prefix << " ad 100 via " << via << " if " << iface << " m " << m << "\n";
    return o.str();
}

}  // namespace

TEST_CASE("igrp learns every network over the reference's own updates, with the metric its file computes",
          "[refport][igrp]") {
    const Run r = run_igrp();
    INFO(r.trace);
    CHECK(r.errors.empty());
    CHECK(r.driver_errors.empty());
    for (const auto& [n, s] : r.states) CHECK(s == "wait");
    CHECK(r.sent > 0);
    CHECK(r.received > 0);
    // Every network, at the metric the reference's formula gives over the reference's table, at
    // IGRP's administrative distance 100 (the default `Administrative Weight` of igrp.pr.m, read at
    // ref/src/igrp.pr.c:610). The delays: 10 for a
    // 100 Mbit/s interface, 100 for 10 Mbit/s, 2000 for the T1; R1's 192.168.4.0 crosses R1's
    // 10 Mbit/s interface, R2's T1 and R3's 100 Mbit/s one, 6476 + 2110.
    CHECK(r.fib.at("R1") == route("172.16.0.0/16", "10.0.0.2", 1, metric(kT1, 100 + 2000)) +
                                route("192.168.4.0/24", "10.0.0.2", 1, metric(kT1, 100 + 2000 + 10)));
    CHECK(r.fib.at("R2") == route("192.168.1.0/24", "10.0.0.1", 0, metric(k10M, 100 + 10)) +
                                route("192.168.4.0/24", "172.16.0.2", 1, metric(kT1, 2000 + 10)));
    CHECK(r.fib.at("R3") == route("10.0.0.0/8", "172.16.0.1", 0, metric(kT1, 2000 + 100)) +
                                route("192.168.1.0/24", "172.16.0.1", 0, metric(kT1, 2000 + 100 + 10)));
    CHECK(metric(kT1, 100 + 2000 + 10) == 8586.0);
}

// The determinism gate. The three routers -- every igrp, with the reference state igrp shares
// across the network (finding K50) -- are in partition 0, and the two hosts in partition 1, so the
// datagrams H1 sends to H3 cross from one partition to the other and back on routes IGRP installed.
// The route tables, sampled every 10 s, and every IP packet statistic of every node must be the
// same at one thread and at two.
TEST_CASE("igrp's route tables and the forwarding they drive do not depend on the thread count",
          "[refport][igrp]") {
    Cfg one;
    one.traffic = true;
    const Run a = run_igrp(one);
    REQUIRE(a.errors.empty());
    REQUIRE(a.driver_errors.empty());
    // The gate is only as good as what crosses it: IGRP must have routed H1's datagrams to H3.
    CHECK(a.delivered_h3 == 40);
    CHECK(a.delivered_h1 == 40);
    CHECK(a.fib.at("R1").find("192.168.4.0/24") != std::string::npos);
    Cfg two = one;
    two.partitions = 2;
    two.threads = 2;
    const Run b = run_igrp(two);
    CHECK(b.errors.empty());
    CHECK(b.driver_errors.empty());
    CHECK(b.delivered_h3 == a.delivered_h3);
    CHECK(b.delivered_h1 == a.delivered_h1);
    CHECK(b.trace == a.trace);
    CHECK(b.fib == a.fib);
    CHECK(b.forwarding == a.forwarding);
    Cfg two_one = two;
    two_one.threads = 1;
    const Run c = run_igrp(two_one);
    CHECK(c.trace == a.trace);
    CHECK(c.forwarding == a.forwarding);
}

// igrp's `routing information` is a structure the model sets with its own copy and destroy
// procedures and gets back (ref/src/igrp.pr.c:1378, :1427, :2502, :3909): a structure field here
// (src/igrp_formats.cpp, finding K6). The packet owns the set from the set on; a copied packet
// holds a copy of its own, made by the copy procedure; each get hands the caller a set of its own
// and empties the field; the field is charged nothing -- the packet's size is the format's 4 + 92
// bits whatever it holds. Run outside igrp, with igrp_struct.c standing in for the model's static
// procedures, so that the leak checker sees this product's half on its own.
TEST_CASE("igrp's routing information is a structure field a copied packet copies and a get hands back",
          "[refport][igrp]") {
    namespace kp = netlab::process::kp;
    netlab::packet::FormatRegistry reg;
    REQUIRE(netlab::refport::register_igrp_formats(reg).has_value());
    netlab::packet::PacketIdGenerator ids;
    netlab::packet::Packet pk = netlab::packet::Packet::create(ids, netlab::SimTime{}, reg.find("igrp_message"));
    REQUIRE(pk.valid());
    CHECK(pk.size_bits() == 96);
    CHECK(kp::op_pk_nfd_type(pk, "routing information") == netlab::packet::FieldKind::Struct);
    CHECK(!kp::op_pk_nfd_get_struct(pk, "routing information"));  // nothing set yet
    void* set = netlab_igrp_updates_create(2);
    const double v0[5] = {2110.0, 6476.683937823834, 1500.0, 255.0, 1.0};
    const double v1[5] = {0.1, 1e300, -0.0, 3.0, 256.0};
    netlab_igrp_update_write(set, 0, 0xC0A80400u, v0, 2);
    netlab_igrp_update_write(set, 1, 0xAC100000u, v1, 0x7FFFFFFF);
    netlab::packet::StructRef ref;
    ref.copy = &netlab_igrp_updates_copy;
    ref.dealloc = &netlab_igrp_updates_destroy;
    ref.alloc_size = 16;
    ref.block = netlab::packet::StructRef::adopt(set, ref.dealloc);
    REQUIRE(kp::op_pk_nfd_set_struct(pk, "routing information", std::move(ref)).has_value());
    CHECK(pk.size_bits() == 96);
    // What op_pk_copy does (process/src/kp.cpp, op_pk_copy): a clone with a new identity, then
    // each structure field's copy procedure. The KP call itself needs a process to run in; this
    // case runs outside one, so it makes the same two calls.
    netlab::packet::Packet copy = pk.clone(ids);
    copy.deep_copy_structs();
    std::vector<void*> got;
    for (netlab::packet::Packet* p : {&pk, &copy}) {
        auto back = kp::op_pk_nfd_get_struct(*p, "routing information");
        REQUIRE(back.has_value());
        REQUIRE(*back != nullptr);
        got.push_back(*back);
        REQUIRE(netlab_igrp_updates_count(*back) == 2);
        unsigned int dest = 0;
        double v[5] = {};
        int hops = 0;
        netlab_igrp_update_read(*back, 0, &dest, v, &hops);
        CHECK(dest == 0xC0A80400u);
        CHECK(hops == 2);
        for (int k = 0; k < 5; ++k) CHECK(v[k] == v0[k]);
        netlab_igrp_update_read(*back, 1, &dest, v, &hops);
        CHECK(dest == 0xAC100000u);
        CHECK(hops == 0x7FFFFFFF);
        for (int k = 0; k < 5; ++k) CHECK(v[k] == v1[k]);
        CHECK(std::signbit(v[2]));
        CHECK(!kp::op_pk_nfd_get_struct(*p, "routing information"));  // the get emptied it
    }
    CHECK(got[0] == set);     // the packet that was set hands back the model's own set
    CHECK(got[1] != got[0]);  // the copy's is a copy of its own
    for (void* g : got) netlab_igrp_updates_destroy(g);
}

// igrp in two partitions: R3 with the hosts. igrp keeps 20 objects of the reference's
// network-wide state in file-scope variables (sim/tools/opnet/ref_state_audit.tsv, kind
// `network`), so a model that reaches them is refused in more than one partition (finding K50,
// src/refport_fsm.cpp). The IP support layer's bridge would refuse it next, for its clients in two
// partitions (src/ip_rte_bridge.cpp). Aborts, so it runs from CMakeLists.txt,
// netlab_refport_refuses_igrp_split.
TEST_CASE("igrp in two partitions is refused by name", "[.igrp_split_abort]") {
    Cfg c;
    c.partitions = 2;
    c.threads = 2;
    c.split_routers = true;
    c.run_s = 10;
    (void)run_igrp(c);
    FAIL("igrp in two partitions ran");
}

// A delay table with no row: igrp looks an interface's "Default" delay up in it and reads its first
// row unchecked (ref/src/igrp.pr.c:1592), so the network is refused before the run
// (src/refport_igrp_models.cpp, igrp_delay_table_check). Aborts, so it runs from CMakeLists.txt,
// netlab_refport_refuses_igrp_no_delay_table.
TEST_CASE("igrp with a Default delay and no delay table is refused by name", "[.igrp_no_delay_table_abort]") {
    Cfg c;
    c.delay_file = "no_such_igrp_metric_table";
    c.run_s = 10;
    (void)run_igrp(c);
    FAIL("igrp with no delay table ran");
}
