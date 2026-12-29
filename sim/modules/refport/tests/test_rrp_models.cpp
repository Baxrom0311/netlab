// rrp_mgr, hsrp and hsrp_group, the reference's router redundancy models, compiled into this
// product and run through its kernel (src/refport_rrp_models.cpp) on a router of this product's
// own IP and RIP (rip/tests/ripnet.hpp), whose reference module data the IP bridge builds
// (src/ip_rte_bridge.cpp).
//
// PROVENANCE: ours. Nothing here is copied from the reference. What each case asserts is what the
// reference's file says must hold; line numbers are OUR copy's (ref/src/<model>, four on from the
// installation's own numbering).
#include <catch2/catch_test_macros.hpp>

#include <map>
#include <memory>
#include <sstream>
#include <tuple>
#include <string>
#include <vector>

#include "../src/ip_rte_bridge.h"
#include "../src/ref_rrp_models.hpp"
#include "ip_bridge_c_probe.h"
#include "netlab/ip/processes.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ip_bridge.hpp"
#include "netlab/refport/ref_process.hpp"
#include "ripnet.hpp"

namespace {

namespace np = netlab::process;
using namespace netlab::rip::testing;  // NOLINT(google-build-using-namespace)

struct RrpRun {
    std::string root_state;
    std::size_t live = 0;
    std::vector<std::string> errors;
    std::vector<std::string> driver_errors;
    bool registered = false;          // a record of protocol "rrp" for the rrp module
    bool status_pointer = false;      // ... carrying "RRP Status" as a pointer
    bool module_data = false;         // the bridge built R1's module data
    std::vector<std::string> states;  // "<model>:<state>" of every live process, in slot order
    double end_time = 0.0;
    std::string series;               // every global statistic, serialised (deterministic order)
    std::size_t hsrp_sent = 0;        // samples of HSRP.Traffic Sent (packets/sec), all groups
    int mirror_10_0_2_proto = -1;     // the owning protocol of R1's mirror entry for 10.0.2.0/24
    bool fib_10_0_2 = false;          // R1's ip::Fib has an entry for 10.0.2.0/24
    long long network_lookups = 0;    // inet_rtab_network_convert calls in the run
    // The address table at the end: address, node name, lower-layer address of type 0.
    std::vector<std::tuple<std::string, std::string, long long>> address_table;
};

struct RunCfg {
    double run_s = 30;
    std::uint32_t partitions = 1;  // >1: R1 and H1 in partition 0, R2 and H2 in partition 1
    std::uint32_t threads = 1;
    double fail_at = -1;  // >=0: R1's interface `fail_iface` fails then, and recovers 10 s later
    std::int32_t fail_iface = 1;
    bool rip = true;  // false: R1 and R2 run no RIP process, so no RIP route
    // Set: R2 carries an rrp module too, configured by it, and R2's node priority is 5, so that its
    // begsim interrupts -- rrp's and IP's -- are delivered before R1's. One partition only.
    std::function<void(np::Network&, np::ObjId)> setup_r2 = {};
};

std::string serialise_globals(const np::Network& net) {
    std::ostringstream o;
    o.precision(17);
    for (const auto& [name, idx] : net.global_stat_keys()) {
        o << name << "#" << idx << ":";
        for (const auto& smp : net.global_stat(name, idx)) o << " " << smp.time.seconds() << "=" << smp.value;
        o << "\n";
    }
    return o.str();
}

// S1 of the RIP suite, with an `rrp` module running rrp_mgr on R1 -- the module every gateway of
// the library carries -- configured by `setup` (nothing: the .pr.m's default, "Not Configured").
RrpRun run_rrp(const std::function<void(np::Network&, np::ObjId)>& setup = {}, RunCfg rc = {}) {
    RrpRun r;
    np::NetworkConfig cfg;
    cfg.seed = 20261223;
    cfg.partitions = rc.partitions;
    cfg.threads = rc.threads;
    Topology t{cfg};
    netlab::refport::ip_bridge_install();
    REQUIRE(netlab::refport::register_rrp_models(t.net().models()).has_value());
    const netlab::kernel::PartitionId p1 = rc.partitions > 1 ? 1 : 0;
    t.add("R1", rip_router({"10.0.1.1/24", "10.0.2.1/24"}), rip_cfg(2), 0, {}, rc.rip);
    t.add("R2", rip_router({"10.0.2.2/24", "10.0.3.1/24"}), rip_cfg(2), p1, {}, rc.rip);
    t.add_host("H1", plain_host({"10.0.1.2/24"}), 0);
    t.add_host("H2", plain_host({"10.0.3.2/24"}), p1);
    t.connect("R1", 1, "R2", 0, SimTime::from_ms(1));
    t.connect("R1", 0, "H1", 0, SimTime::from_ms(1));
    t.connect("R2", 1, "H2", 0, SimTime::from_ms(1));
    np::ModuleAttrs a;
    a.process_model = "rrp_mgr";
    const auto added = t.net().add_module(t.node("R1").node, "rrp", np::ModuleKind::Processor, a);
    REQUIRE(added.has_value());
    const np::ObjId rrp = *added;
    // As every gateway of the library joins them: rrp's stream 0 to and from udp's 3
    // (library/devices/ethcoax.json, rrp_to_udp and udp_to_rrp).
    const np::ObjId udp = t.node("R1").udp;
    (void)t.net().add_stream(rrp, udp, StreamAttrs{0, 3, SimTime{}, IntrptMethod::Scheduled});
    (void)t.net().add_stream(udp, rrp, StreamAttrs{3, 0, SimTime{}, IntrptMethod::Scheduled});
    if (setup) setup(t.net(), rrp);
    if (rc.setup_r2) {
        const auto added2 = t.net().add_module(t.node("R2").node, "rrp", np::ModuleKind::Processor, a);
        REQUIRE(added2.has_value());
        const np::ObjId udp2 = t.node("R2").udp;
        (void)t.net().add_stream(*added2, udp2, StreamAttrs{0, 3, SimTime{}, IntrptMethod::Scheduled});
        (void)t.net().add_stream(udp2, *added2, StreamAttrs{3, 0, SimTime{}, IntrptMethod::Scheduled});
        rc.setup_r2(t.net(), *added2);
        t.net().set_attr(t.node("R2").node, "priority", np::AttrValue{std::int64_t{5}});
    }
    if (rc.fail_at >= 0) {
        const np::ObjId ip = t.node("R1").ip;
        REQUIRE(netlab::ip::post_iface_event(t.net(), ip, rc.fail_iface, true, sec(rc.fail_at)).has_value());
        REQUIRE(netlab::ip::post_iface_event(t.net(), ip, rc.fail_iface, false, sec(rc.fail_at + 10)).has_value());
    }
    (void)t.run(sec(rc.run_s));
    np::ProcessorModule* m = t.net().module(rrp);
    REQUIRE(m != nullptr);
    np::Process* p = m->process(m->root());
    REQUIRE(p != nullptr);
    r.root_state = std::string(p->engine().state_name());
    r.live = m->live_processes();
    for (std::uint32_t slot = 0; slot < 8; ++slot) {
        for (std::uint32_t gen = 1; gen < 4; ++gen) {
            const np::ProHandle h{rrp, slot, gen};
            if (!m->valid(h)) continue;
            const np::Process* q = m->process(h);
            r.states.push_back(q->fsm().model + ":" + std::string(q->engine().state_name()));
        }
    }
    r.end_time = t.net().now().seconds();
    r.series = serialise_globals(t.net());
    for (const auto& [name, idx] : t.net().global_stat_keys())
        if (name == "HSRP.Traffic Sent (packets/sec)") r.hsrp_sent += t.net().global_stat(name, idx).size();
    if (auto* rp = dynamic_cast<netlab::refport::RefProcess*>(p)) r.driver_errors = rp->driver_errors();
    for (const auto& e : t.net().errors()) r.errors.push_back(e.message);
    for (const auto& e : t.net().registry().entries_of(t.node("R1").node)) {
        if (e.module != rrp) continue;
        const auto f = e.attrs.find("protocol");
        if (f != e.attrs.end() && f->second == np::AttrValue{std::string("rrp")}) {
            r.registered = true;
            r.status_pointer = e.pointers.find("RRP Status") != e.pointers.end();
        }
    }
    void* iprmd = netlab::refport::ip_bridge_module_data(static_cast<long long>(t.node("R1").node));
    r.module_data = iprmd != nullptr;
    if (iprmd != nullptr) {
        int admin = 0, hops = 0;
        long long source = 0;
        unsigned int first = 0;
        if (netlab_ipb_mirror_entry(iprmd, (10u << 24) | (2u << 8), 24, &r.mirror_10_0_2_proto, &source, &admin, &hops,
                                    &first) == 0)
            r.mirror_10_0_2_proto = -1;
    }
    if (const auto* md = t.ip_data("R1"))
        for (const auto& e : md->fib.entries())
            if (e.prefix.to_string() == "10.0.2.0/24") r.fib_10_0_2 = true;
    r.network_lookups = netlab_ipb_network_convert_calls();
    std::map<long long, std::string> names;
    for (const char* n : {"R1", "R2", "H1", "H2"}) names[static_cast<long long>(t.node(n).node)] = n;
    const int size = netlab_ipb_address_table_size();
    for (int k = 0; k < size; ++k) {
        long long node = 0, lower = 0;
        const unsigned int addr = netlab_ipb_address_table_at(k, &node, &lower);
        r.address_table.emplace_back(netlab::netaddr::Ipv4Address{addr}.to_string(), names[node], lower);
    }
    return r;
}

std::string joined(const std::vector<std::string>& v) {
    std::string s;
    for (const auto& x : v) s += x + " | ";
    return s;
}

}  // namespace

// rrp_mgr's `init` registers it as protocol "rrp" with a pointer to its "RRP Status"
// (ref/src/rrp_mgr.pr.c:126-141) and creates and invokes `hsrp` whatever the configuration
// (:153-171); hsrp's `init` finds no interface under "HSRP Parameters" (ref/src/hsrp.pr.c:147-150),
// creates no group, and so destroys itself, "as it is not required on this node" (:203-212).
// rrp_mgr waits alone.
TEST_CASE("rrp_mgr registers RRP and creates hsrp, which with HSRP not configured destroys itself",
          "[refport][rrp]") {
    const RrpRun r = run_rrp();
    INFO("errors: " << joined(r.errors) << " driver: " << joined(r.driver_errors) << " states: " << joined(r.states)
                     << " end: " << r.end_time);
    CHECK(r.errors.empty());
    CHECK(r.driver_errors.empty());
    CHECK(r.root_state == "wait");
    CHECK(r.live == 1);  // rrp_mgr; hsrp gone, no hsrp_group
    CHECK(r.registered);
    CHECK(r.status_pointer);
    CHECK(r.module_data);
}

namespace {

// One HSRP group, group 1, on R1's interface `ifname` with virtual address `vip`, at the attribute
// defaults rrp_mgr.pr.m declares for a group row: priority 100, preemption off, hello 3 s, hold
// 10 s, no tracking, standby delay off.
void group_on(np::Network& net, np::ObjId rrp, const std::string& ifname, const std::string& vip) {
    const np::ObjId params = *net.add_compound(rrp, "HSRP Parameters");
    const np::ObjId iface = *net.add_row(params);
    net.set_attr(iface, "Interface Name", np::AttrValue{ifname});
    net.set_attr(iface, "Status", np::AttrValue{std::int64_t{1}});
    const np::ObjId delay = *net.add_row(*net.add_compound(iface, "Standby Delay"));
    net.set_attr(delay, "Status", np::AttrValue{std::int64_t{0}});
    const np::ObjId group = *net.add_row(*net.add_compound(iface, "Group Information"));
    net.set_attr(group, "Number", np::AttrValue{std::int64_t{1}});
    net.set_attr(group, "Name", np::AttrValue{std::string("Unspecified")});
    const np::ObjId vaddr = *net.add_row(*net.add_compound(group, "Virtual Address Information"));
    net.set_attr(vaddr, "Primary IP Address", np::AttrValue{vip});
    net.set_attr(vaddr, "MAC Address", np::AttrValue{std::string("Auto-calculated MAC Address")});
    net.set_attr(vaddr, "Secondary IP Addresses", np::AttrValue{std::string("No IP Address")});
    net.set_attr(group, "Interface Priority", np::AttrValue{std::int64_t{100}});
    const np::ObjId preempt = *net.add_row(*net.add_compound(group, "Preemption Parameters"));
    net.set_attr(preempt, "Status", np::AttrValue{std::int64_t{0}});
    const np::ObjId timers = *net.add_row(*net.add_compound(group, "Timers"));
    net.set_attr(timers, "Hello Interval", np::AttrValue{3.0});
    net.set_attr(timers, "Hold Time", np::AttrValue{10.0});
    (void)net.add_compound(group, "Tracking Information");
}

// On IF1 (10.0.2.1/24, toward R2).
void one_group(np::Network& net, np::ObjId rrp) { group_on(net, rrp, "IF1", "10.0.2.254"); }

}  // namespace

// The group's own timetable, alone on its segment with a virtual address configured and no
// interface delay (ref/src/hsrp_group.pr.c, line numbers ours): Initial arms the active and the
// standby timer at the hold time, 10 s, and goes to Listen (:2290-2302, :2343); at 10 s Listen
// re-arms both and speaks (:3264-3280); at 20 s Speak, hearing no other router, re-arms the active
// timer (:3012-3019) and becomes Standby at the standby timer (:3024-3030); at 30 s Standby's
// active timer expires and the router sends a hello and becomes Active (:2644-2666). Three hold
// times, then, and not one sooner.
TEST_CASE("hsrp with one group configured creates its hsrp_group, which is Active at three hold times",
          "[refport][rrp]") {
    for (const double at : {29.5, 30.5}) {
        const RrpRun r = run_rrp(one_group, RunCfg{at});
        INFO("at " << at << " errors: " << joined(r.errors) << " driver: " << joined(r.driver_errors)
                   << " states: " << joined(r.states) << " end: " << r.end_time);
        CHECK(r.errors.empty());
        CHECK(r.driver_errors.empty());
        CHECK(r.root_state == "wait");
        CHECK(r.live == 3);  // rrp_mgr, hsrp and the group
        const std::string group = at < 30.0 ? "hsrp_group:Standby" : "hsrp_group:Active";
        CHECK(r.states == std::vector<std::string>{"rrp_mgr:wait", "hsrp:wait", group});
        CHECK(r.end_time == at);
        CHECK(r.hsrp_sent > 0);  // a hello at every hello timer in Speak and Standby (:3004-3007, :2636-2639)
    }
}

// The models keep network-wide state (ref_state_kinds.tsv), so the one rrp module is in one
// partition; R2 and H2 are in another. Every global statistic, HSRP's with them, and the group's
// state are the same at one thread and at two, in one partition and in two.
TEST_CASE("rrp's run is the same at one thread and two, partitioned", "[refport][rrp]") {
    const RrpRun one = run_rrp(one_group, RunCfg{45, 1, 1});
    CHECK(one.errors.empty());
    CHECK(one.hsrp_sent > 0);
    for (const RunCfg& rc : {RunCfg{45, 2, 2}, RunCfg{45, 2, 1}}) {
        const RrpRun other = run_rrp(one_group, rc);
        INFO("partitions " << rc.partitions << " threads " << rc.threads);
        CHECK(other.errors.empty());
        CHECK(other.states == one.states);
        CHECK(other.series == one.series);
    }
}

// The failure of the interface a group runs on reaches the group: hsrp registers each group's
// interface with the IP observer (ref/src/hsrp.pr.c:766), and the observer relays the link
// failure to it (ip/ip_observer.pr.c:81-245, the bridge's netlab_ipb_fail_rec). The group stops
// its timers and goes to Initial (ref/src/hsrp_group.pr.c:1652-1658, hsrp_group_stop :1751-1765);
// at recovery it re-arms both timers and listens (hsrp_group_restart, :1789-1801), so it is
// Active again three hold times after the recovery and not sooner.
TEST_CASE("an interface failure reaches the hsrp_group on it through the IP observer, and recovery restarts it",
          "[refport][rrp]") {
    // IF1 fails at 40 s, with the group Active since 30 s, and recovers at 50 s. R1 and R2 run
    // no RIP, so that nothing backs IF1's connected route; the case after this one runs RIP.
    for (const auto& [at, want] : std::vector<std::pair<double, std::string>>{
             {45.0, "hsrp_group:Initial"}, {79.5, "hsrp_group:Standby"}, {80.5, "hsrp_group:Active"}}) {
        RunCfg rc{at};
        rc.fail_at = 40;
        rc.rip = false;
        const RrpRun r = run_rrp(one_group, rc);
        INFO("at " << at << " errors: " << joined(r.errors) << " states: " << joined(r.states));
        CHECK(r.errors.empty());
        CHECK(r.states == std::vector<std::string>{"rrp_mgr:wait", "hsrp:wait", want});
    }
}

// The same failure with RIP on R1 and R2. IF1's connected route 10.0.2.0/24 is backed by R1's own
// RIP route to it -- this product's RIP installs one for every connected network it runs on -- which
// the mirror keeps as a backup (ip_cmn_rte_enter_backup, ref/src/ip_cmn_rte_table.ex.c:5703). When IF1 fails, this product's IP deletes the
// connected route first, and the mirror's deletion promotes the RIP backup: it takes it off the
// backup list (:3318) and, RIP being one of the two protocols that "rely on the NATO table", looks
// the network up in the network-wide networks table (:3442) before calling RIP's install procedure.
// Until the bridge built that table this was refused by name (finding K106). The promoted route goes
// over IF1 too, so IP's removal of IF1's routes then deletes it, in the same event, and at 45 s
// neither table has 10.0.2.0/24; the mirror is checked against ip::Fib for it. It comes back with
// the interface. (Until 2026-12-24 this case expected the promoted RIP route still installed at
// 45 s, but a route over a failed interface is not, and the case was committed red.)
TEST_CASE("an interface failure under a RIP backup promotes it, through the networks table", "[refport][rrp]") {
    for (const auto& [at, want] : std::vector<std::pair<double, std::string>>{{39.5, "hsrp_group:Active"},
                                                                               {45.0, "hsrp_group:Initial"},
                                                                               {80.5, "hsrp_group:Active"}}) {
        RunCfg rc{at};
        rc.fail_at = 40;
        const RrpRun r = run_rrp(one_group, rc);
        INFO("at " << at << " errors: " << joined(r.errors) << " states: " << joined(r.states));
        CHECK(r.errors.empty());
        CHECK(r.driver_errors.empty());
        CHECK(r.states == std::vector<std::string>{"rrp_mgr:wait", "hsrp:wait", want});
        // Before the failure nothing has been promoted, so the table has not been read.
        CHECK(r.network_lookups == (at < 40 ? 0 : 1));
        // The mirror and ip::Fib agree on 10.0.2.0/24 at every point: connected before and after,
        // and absent while IF1 is down.
        CHECK(r.fib_10_0_2 == (at < 40 || at > 50));
        CHECK(r.mirror_10_0_2_proto == (at < 40 || at > 50 ? 0 : -1));  // 0: IpC_Rte_Directly_Connected
    }
}

// ---- The address table and HSRP's virtual addresses ----------------------------------------------
//
// The bridge registers each HSRP group's configured virtual address before the run, ahead of every
// interface address, as hsrp_group's Initial state does in the reference one generation before
// ip_dispatch's phase 2 (src/ip_rte_bridge.cpp, "The address table, before the run"; finding
// K106). The group's Initial state still makes the reference's registration call
// (ref/src/hsrp_group.pr.c:2317), which answers from the complete table, and on its first election
// its Active state writes the group's virtual MAC address into the entry of its virtual address
// (:2744-2755): one field of an entry registered before the run, written during it.

namespace {

constexpr long long kLowerUndefined = -2;  // NATOC_LOWER_LAYER_ADDR_UNDEFINED, nato.h

}  // namespace

TEST_CASE("the virtual MAC write lands in the entry registered before the run, and the address table does not grow",
          "[refport][rrp]") {
    for (const double at : {29.5, 30.5}) {
        const RrpRun r = run_rrp(one_group, RunCfg{at});
        INFO("at " << at << " errors: " << joined(r.errors) << " driver: " << joined(r.driver_errors));
        CHECK(r.errors.empty());
        CHECK(r.driver_errors.empty());
        REQUIRE(r.address_table.size() == 7);  // the virtual address and six interface addresses
        // The virtual address first, under the group's node; then R1, R2, H1, H2 by object id.
        std::vector<std::pair<std::string, std::string>> order;
        for (const auto& [a, node, lower] : r.address_table) order.emplace_back(a, node);
        CHECK(order == std::vector<std::pair<std::string, std::string>>{{"10.0.2.254", "R1"},
                                                                        {"10.0.1.1", "R1"},
                                                                        {"10.0.2.1", "R1"},
                                                                        {"10.0.2.2", "R2"},
                                                                        {"10.0.3.1", "R2"},
                                                                        {"10.0.1.2", "H1"},
                                                                        {"10.0.3.2", "H2"}});
        // Standby at 29.5 s, nothing written; Active at 30.5 s, the virtual MAC address in the
        // virtual address's entry alone.
        const long long vmac = std::get<2>(r.address_table.front());
        if (at < 30.0) {
            CHECK(vmac == kLowerUndefined);
        } else {
            CHECK(vmac != kLowerUndefined);
            CHECK(vmac >= 0);
        }
        for (std::size_t k = 1; k < r.address_table.size(); ++k)
            CHECK(std::get<2>(r.address_table[k]) == kLowerUndefined);
    }
}

// The same virtual address configured on R1 and on R2: the reference registers it once, under the
// node of the group whose Initial state runs first (hsrp_group.pr.c:2313-2314) -- R2's, whose
// begsim is delivered first.
TEST_CASE("a virtual address two routers configure is registered once, under the first router's node",
          "[refport][rrp]") {
    RunCfg rc{1.0};
    rc.setup_r2 = [](np::Network& net, np::ObjId rrp) { group_on(net, rrp, "IF0", "10.0.2.254"); };
    const RrpRun r = run_rrp(one_group, rc);
    INFO("errors: " << joined(r.errors) << " driver: " << joined(r.driver_errors));
    CHECK(r.errors.empty());
    CHECK(r.driver_errors.empty());
    std::vector<std::pair<std::string, std::string>> order;
    for (const auto& [a, node, lower] : r.address_table) order.emplace_back(a, node);
    CHECK(order == std::vector<std::pair<std::string, std::string>>{{"10.0.2.254", "R2"},
                                                                    {"10.0.2.2", "R2"},
                                                                    {"10.0.3.1", "R2"},
                                                                    {"10.0.1.1", "R1"},
                                                                    {"10.0.2.1", "R1"},
                                                                    {"10.0.1.2", "H1"},
                                                                    {"10.0.3.2", "H2"}});
}

// hsrp_group's two calls, made as its states make them, after a run that built the table. A
// virtual address the table holds is answered from it, and the table does not grow.
TEST_CASE("hsrp_group's registration call answers from the complete table", "[refport][rrp]") {
    (void)run_rrp(one_group, RunCfg{1.0});
    const int before = netlab_ipb_address_table_size();
    CHECK(ipb_probe_hsrp_vip_register((10u << 24) | (2u << 8) | 254u, 1) == 1);  // NATOC_TABLE_FORM_VALID
    CHECK(netlab_ipb_address_table_size() == before);
}

// A virtual address the bridge did not register: the reference's call would append it to the
// complete table during the run. Refused by name (netlab_refport_refuses_hsrp_vip_unregistered).
TEST_CASE("hsrp_group's registration of an address the bridge did not register", "[.hsrp_vip_unregistered_abort]") {
    (void)run_rrp(one_group, RunCfg{1.0});
    (void)ipb_probe_hsrp_vip_register((10u << 24) | (2u << 8) | 253u, 1);
    FAIL("the registration returned");
}

// The virtual MAC write for an address the table does not hold: inet_rtab_addr_convert answers -1
// (ref/src/hsrp_group.pr.c:2752), and the reference writes address_array[-1] (nato.ex.c:664-672,
// finding K178). Refused by name (netlab_refport_refuses_hsrp_vmac_invalid_index).
TEST_CASE("hsrp_group's virtual MAC write at the invalid index", "[.hsrp_vmac_invalid_index_abort]") {
    (void)run_rrp(one_group, RunCfg{1.0});
    (void)ipb_probe_hsrp_vmac_write((10u << 24) | (2u << 8) | 253u, 7);
    FAIL("the write returned");
}
