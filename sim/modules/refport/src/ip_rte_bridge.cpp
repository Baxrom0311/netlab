// The bridge between this product's IP and the reference's IP support layer, this product's side
// of it. src/ip_rte_bridge.c is the reference's side; src/ip_rte_bridge.h is the interface between
// them; sim/docs/node-models.md "The IP support layer" says what it is for.
//
// PROVENANCE: ours.
//
// THE RULE. This product's IP owns forwarding: ip::Fib, which RIP, OSPF, EIGRP, IS-IS and BGP
// install into through ip::RouteApi and which the forwarding path reads (src/forwarding.cpp). A
// node that holds a reference model of the layer also gets the reference's IpT_Rte_Module_Data,
// built when its IP has built its interface table (ip::set_module_data_ready_hook), whose route
// table is a MIRROR of ip::Fib. They are kept in step by mirroring CALLS, inside the event that
// makes them, the reference's table first:
//   - a reference protocol's Inet_Cmn_Rte_Table_Entry_Add_Options / _Entry_Delete /
//     _Route_Delete / _Entry_Update runs the reference's, then the same call into ip::Fib through
//     RouteApi (netlab_ipb_native_*, below), under that protocol's RouteProto, AS number and admin
//     distance;
//   - every call into ip::Fib is seen by its call observer before the table acts on it, and made
//     into the reference's table (netlab_ipb_push_*), so the reference's redistribution sees this
//     product's routes;
//   - neither comes back: the reference's half calls the reference's procedures by their renamed
//     names, past the wrappers, and this half mutes ip::Fib's observer for the one call it makes,
//     not for what that call sets off (a protocol's install hook during a promotion is a call of
//     that protocol's, and is mirrored).
//
// WHICH NODES. Only a node that holds a module of a client model (ip_bridge_client) gets module
// data; with none in the network nothing is built and ip::Fib has no observer, so a network without
// a reference model of the layer runs exactly as it did. All such nodes must be in ONE partition:
// the reference keeps the module-data table, the address tables and every route-table pool as C
// objects for the whole network (finding K50), so the bridge refuses, by name and from the network
// as built, a network whose client models sit in two.
#include "netlab/refport/ip_bridge.hpp"

#include <atomic>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "netlab/ip/module_data.hpp"
#include "netlab/ip/routing_api.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_state.hpp"
#include "netlab/refport/unimplemented.hpp"

#include "ip_rte_bridge.h"

namespace netlab::refport {
namespace {

namespace np = netlab::process;

struct Bridged {
    ip::ModuleData* md = nullptr;
    void* iprmd = nullptr;
};

// Which nodes of a network hold a client model, found once per network: the hook runs once per
// IP module, and a scan of every module per IP module would be quadratic in a large network.
struct Census {
    const np::Network* net = nullptr;
    std::uint64_t epoch = 0;
    std::set<np::ObjId> nodes;
    std::set<std::uint32_t> partitions;
};

struct State {
    std::mutex mu;
    std::set<std::string, std::less<>> clients;
    std::uint64_t epoch = 0;
    std::map<long long, Bridged> nodes;  // by node objid, for the current reference-state epoch
    Census census;
};

State& state() {
    static State s;
    return s;
}

// The reference's statics are put back when a Network begins with none alive (src/ref_state.cpp);
// what the bridge remembers about the module data in them is for that epoch only. Called with the
// lock held.
void epoch_check(State& s) {
    const std::uint64_t e = reference_state_epoch();
    if (e != s.epoch) {
        s.nodes.clear();
        s.epoch = e;
    }
}

Bridged* find(long long node) {
    State& s = state();
    std::lock_guard lk(s.mu);
    epoch_check(s);
    auto it = s.nodes.find(node);
    return it == s.nodes.end() ? nullptr : &it->second;
}

unsigned int mask_bits(unsigned len) { return len == 0 ? 0u : (len >= 32 ? 0xFFFFFFFFu : (0xFFFFFFFFu << (32 - len))); }

// ip::Fib's call, into the mirror. The metric is an integer there: every protocol that installs a
// fractional metric here would lose the fraction, and none does (RIP hops, OSPF costs and the
// composite metrics of EIGRP and IGRP are integers in the reference too).
void push(void* iprmd, const ip::FibCall& c) {
    const unsigned int dest = c.prefix.network().value();
    const int len = static_cast<int>(c.prefix.length());
    const int proto = static_cast<int>(c.proto);
    switch (c.kind) {
        case ip::FibCallKind::Add:
            netlab_ipb_push_add(iprmd, dest, len, c.hop.addr.value(), c.hop.effective_iface(), c.hop.port.minor_port,
                                static_cast<int>(c.hop.metric), proto, c.source_id,
                                static_cast<int>(c.admin_distance));
            break;
        case ip::FibCallKind::RouteDelete:
            netlab_ipb_push_route_delete(iprmd, dest, len, proto, c.source_id);
            break;
        case ip::FibCallKind::EntryDelete:
            netlab_ipb_push_entry_delete(iprmd, dest, len, c.hop.addr.value(), proto, c.source_id);
            break;
    }
}

// The reference's first_loopback_intf_index (ip_dispatch.pr.c:8540-8741): the first loopback
// with an address; failing one, the first interface not shut down with an address of its own;
// failing that, the first IPv4 interface. This product's IfaceTable::first_loopback is the first
// step alone. ip_cmn_rte_table_create reads it as "IPv4 is active on this node"
// (ip_rte_support.h, ip_rte_node_ipv4_active).
int reference_first_loopback(const ip::IfaceTable& t) {
    const std::int32_t lb = t.first_loopback();
    if (t.valid(lb) && t.all()[static_cast<std::size_t>(lb)].has_address) return lb;
    const auto& all = t.all();
    for (std::size_t k = 0; k < all.size(); ++k) {
        if (all[k].status != ip::IfaceStatus::Shutdown && all[k].has_address) return static_cast<int>(k);
    }
    return all.empty() ? ip::kIfaceInvalid : 0;
}

// Whether `node` of `net` holds a client model, and how many partitions the client models span.
// Called with the lock held.
bool client_node(State& s, const np::Network& net, np::ObjId node, std::size_t& partitions) {
    epoch_check(s);
    if (s.clients.empty()) return false;
    if (s.census.net != &net || s.census.epoch != s.epoch) {
        s.census = Census{&net, s.epoch, {}, {}};
        for (const auto& m : net.modules()) {
            if (s.clients.find(m->attrs().process_model) == s.clients.end()) continue;
            s.census.partitions.insert(static_cast<std::uint32_t>(m->partition()));
            s.census.nodes.insert(m->node());
        }
    }
    partitions = s.census.partitions.size();
    return s.census.nodes.find(node) != s.census.nodes.end();
}

void on_ready(ip::ModuleData& md) {
    np::ProcessorModule* self = np::kp::op_kp_module();
    if (self == nullptr) return;
    const np::Network& net = self->network();
    State& s = state();
    std::size_t partitions = 0;
    void* shell = nullptr;
    {
        std::lock_guard lk(s.mu);
        if (!client_node(s, net, md.node, partitions)) return;
        auto it = s.nodes.find(static_cast<long long>(md.node));
        if (it != s.nodes.end()) shell = it->second.iprmd;
    }
    // Finding K50, the lifetime half: the module data and its tables are reference state, one set
    // per process, and belong to the Network that began while no other was alive.
    if (!owns_reference_state(net))
        unimplemented("the IP support layer's bridge in a second Network while another is alive (the reference "
                      "library's state is one per process)");
    if (partitions > 1)
        unimplemented("the IP support layer's bridge with reference models of the layer in more than one partition "
                      "(the reference keeps its module-data table and route-table pools as C objects for the whole network)");

    std::vector<NetlabIpbIface> ifaces;
    ifaces.reserve(md.ifaces.size());
    for (const ip::Iface& f : md.ifaces.all()) {
        NetlabIpbIface d{};
        d.name = f.name.c_str();
        d.has_address = f.has_address ? 1 : 0;
        d.addr = f.has_address ? f.primary.addr.value() : 0u;
        d.mask = f.has_address ? mask_bits(f.primary.prefix.length()) : 0u;
        d.status = static_cast<int>(f.status);  // IfaceStatus numbers IpT_Interface_Status alike
        d.intf_type = static_cast<int>(f.type);  // and IfaceType IpT_Interface_Type
        d.mtu = static_cast<int>(f.mtu);
        d.link_bandwidth = f.link_bandwidth;
        d.link_up = f.link_up ? 1 : 0;
        d.reliability = f.reliability;
        d.routing_protocols = f.routing_protocols;
        d.in_strm = f.in_strm;
        d.out_strm = f.out_strm;
        d.slot_index = f.slot_index;
        d.addr_index = f.addr_index;
        // This product's interface record keeps no link. The reference reads it in
        // ip_rte_intf_conn_link_objid_get; nothing the bridge carries today does.
        d.link_objid = static_cast<int>(np::kInvalidObjId);
        ifaces.push_back(d);
    }
    NetlabIpbNode n{};
    n.node_objid = static_cast<int>(md.node);
    n.module_objid = static_cast<int>(md.module);
    n.node_name = md.node_name.c_str();
    n.gateway = md.gateway ? 1 : 0;
    n.first_loopback = reference_first_loopback(md.ifaces);
    n.num_ifaces = static_cast<int>(ifaces.size());
    n.ifaces = ifaces.data();
    void* iprmd = netlab_ipb_build(&n, shell);
    {
        std::lock_guard lk(s.mu);
        s.nodes[n.node_objid] = Bridged{&md, iprmd};
    }
    md.fib.set_call_observer([iprmd](const ip::FibCall& c) { push(iprmd, c); });
}

// This product's IP has handled a failure or recovery and relayed it to its own clients; the
// reference's observer relays it to the clients of its registry (src/ip_rte_bridge.c,
// netlab_ipb_fail_rec). Only a node the bridge built module data for has such clients: a
// reference model registers through ip_observer_client_register only after asking for its
// node's module data.
void on_fail_rec(ip::ModuleData& md, const ip::FailRecEvent& ev) {
    Bridged* b = find(static_cast<long long>(md.node));
    if (b == nullptr || b->md != &md) return;
    netlab_ipb_fail_rec(b->iprmd, ev.code, static_cast<int>(ev.iface_index), static_cast<long long>(ev.object));
}

}  // namespace

void ip_bridge_install() {
    ip::set_module_data_ready_hook(&on_ready);
    ip::set_fail_rec_hook(&on_fail_rec);
}

void ip_bridge_client(std::string_view process_model) {
    State& s = state();
    std::lock_guard lk(s.mu);
    s.clients.emplace(process_model);
}

void* ip_bridge_module_data(long long node) {
    Bridged* b = find(node);
    return b == nullptr || b->md == nullptr ? nullptr : b->iprmd;
}

// ip_dispatch publishes the address of its module data when it initialises (ip_dispatch.pr.c:954)
// and fills it over its wake-up phases; a reference model that reads the pointer at begsim --
// hsrp_group's init_one does (ref/src/hsrp_group.pr.c:3391) -- holds it from then on. This
// product's IP builds its interface table later in the same instant, so for a client's node the
// first reader is given a shell, and the bridge builds the module data in that shell.
void* ip_bridge_module_data_early(long long node) {
    np::ProcessorModule* self = np::kp::op_kp_module();
    State& s = state();
    std::lock_guard lk(s.mu);
    epoch_check(s);
    if (auto it = s.nodes.find(node); it != s.nodes.end()) return it->second.iprmd;
    if (self == nullptr) return nullptr;
    std::size_t partitions = 0;
    if (!client_node(s, self->network(), static_cast<np::ObjId>(node), partitions)) return nullptr;
    void* shell = netlab_ipb_shell(node);
    s.nodes[node] = Bridged{nullptr, shell};
    return shell;
}

namespace {

ip::RouteSpec spec_of(unsigned int dest, int len, int proto, long long source_id) {
    ip::RouteSpec spec;
    spec.prefix = netaddr::Ipv4Prefix{netaddr::Ipv4Address{dest}, static_cast<unsigned>(len)};
    spec.proto = static_cast<ip::RouteProto>(proto);
    spec.source_id = source_id;
    return spec;
}

std::atomic<long long> g_native_calls{0};

// One call into ip::Fib on the mirror's behalf, with the observer muted for it alone.
template <typename F>
void native_call(long long node, F&& call) {
    Bridged* b = find(node);
    if (b == nullptr || b->md == nullptr) return;
    g_native_calls.fetch_add(1, std::memory_order_relaxed);
    ip::RouteApi api(b->md);
    b->md->fib.mute_next_call();
    call(api);
    b->md->fib.unmute();
}

}  // namespace

}  // namespace netlab::refport

// ---- The reference's half calls these (src/ip_rte_bridge.h) -----------------------------------
extern "C" {

void netlab_ipb_native_add(long long node_objid, unsigned int dest, int len, unsigned int next_hop, int iface,
                           int minor_port, double metric, int proto, long long source_id, int admin_distance,
                           int indirect_next_hop) {
    using namespace netlab;  // NOLINT(google-build-using-namespace)
    ip::RouteSpec spec = refport::spec_of(dest, len, proto, source_id);
    spec.next_hop = netaddr::Ipv4Address{next_hop};
    spec.out_iface = iface >= 0 ? iface : ip::kIfaceInvalid;
    spec.minor_port = minor_port;
    spec.metric = metric;
    spec.admin_distance = static_cast<std::uint32_t>(admin_distance);
    spec.indirect_next_hop = indirect_next_hop != 0;
    refport::native_call(node_objid, [&](ip::RouteApi& api) { (void)api.install(spec); });
}

void netlab_ipb_native_route_delete(long long node_objid, unsigned int dest, int len, int proto, long long source_id) {
    using namespace netlab;  // NOLINT(google-build-using-namespace)
    const ip::RouteSpec spec = refport::spec_of(dest, len, proto, source_id);
    refport::native_call(node_objid,
                         [&](ip::RouteApi& api) { (void)api.withdraw(spec.prefix, spec.proto, spec.source_id); });
}

void netlab_ipb_native_entry_delete(long long node_objid, unsigned int dest, int len, unsigned int next_hop, int proto,
                                    long long source_id) {
    using namespace netlab;  // NOLINT(google-build-using-namespace)
    const ip::RouteSpec spec = refport::spec_of(dest, len, proto, source_id);
    refport::native_call(node_objid, [&](ip::RouteApi& api) {
        (void)api.withdraw_next_hop(spec.prefix, netaddr::Ipv4Address{next_hop}, spec.proto, spec.source_id);
    });
}

long long netlab_ipb_native_calls() { return netlab::refport::g_native_calls.load(std::memory_order_relaxed); }

void* netlab_ipb_module_data_of(long long node_objid) { return netlab::refport::ip_bridge_module_data(node_objid); }

void* netlab_ipb_module_data_early(long long node_objid) {
    return netlab::refport::ip_bridge_module_data_early(node_objid);
}

int netlab_ipb_node_has_ip(long long node_objid) {
    using namespace netlab::process;  // NOLINT(google-build-using-namespace)
    auto h = oms::oms_pr_process_discover(static_cast<ObjId>(node_objid), "ip",
                                          {{"protocol", AttrValue{std::string("ip")}}});
    return (h && !h->empty()) ? 1 : 0;
}

}  // extern "C"
