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
#include <memory>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "netlab/ip/config.hpp"
#include "netlab/ip/iface_plan.hpp"
#include "netlab/ip/module_data.hpp"
#include "netlab/ip/processes.hpp"
#include "netlab/ip/routing_api.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_state.hpp"
#include "netlab/refport/unimplemented.hpp"

#include "ip_rte_bridge.h"

namespace netlab::refport {
namespace {

namespace np = netlab::process;

// The reference's interface table holds this product's interfaces less those it would not have
// (reference_keeps, below), so an interface index differs between the two once one is left out.
struct IndexMap {
    std::vector<int> to_ref;   // by this product's index: the reference's, or -1 when left out
    std::vector<int> to_ours;  // by the reference's index
};

struct Bridged {
    ip::ModuleData* md = nullptr;
    void* iprmd = nullptr;
    std::shared_ptr<const IndexMap> map;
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
    std::vector<IpBridgeReady> ready;    // ip_bridge_ready_log, for the same epoch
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
        s.ready.clear();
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

// Whether the reference's interface table holds an interface of this product's. The reference's
// phase 2 skips a physical interface with no output stream (ip/ip_dispatch.pr.c:1585-1592; a
// physical interface's status there is Active or Shutdown and nothing else, :9359-9372), and keeps
// every loopback. This product's IP keeps such a row, as Unconnected or Shutdown, for itself.
// The reference also leaves out a Shutdown interface with no link (:1863-2393, entered only with a
// link or as Unconnected, Loopback, Tunnel or Group); this product's interface knows no link, so
// that rule is not applied: finding K107.
bool reference_keeps(bool logical, std::int32_t out_strm) { return logical || out_strm != ip::kPortNumInvalid; }

int mapped(const std::vector<int>& v, int index) {
    if (index < 0) return index;  // the invalid indices of both sides mean the same
    return static_cast<std::size_t>(index) < v.size() ? v[static_cast<std::size_t>(index)] : -1;
}

unsigned int mask_bits(unsigned len) { return len == 0 ? 0u : (len >= 32 ? 0xFFFFFFFFu : (0xFFFFFFFFu << (32 - len))); }

// ip::Fib's call, into the mirror. The metric is an integer there: every protocol that installs a
// fractional metric here would lose the fraction, and none does (RIP hops, OSPF costs and the
// composite metrics of EIGRP and IGRP are integers in the reference too).
void push(void* iprmd, const IndexMap& map, const ip::FibCall& c) {
    const unsigned int dest = c.prefix.network().value();
    const int len = static_cast<int>(c.prefix.length());
    const int proto = static_cast<int>(c.proto);
    switch (c.kind) {
        case ip::FibCallKind::Add: {
            // A route out of an interface the reference's table does not hold is not the
            // reference's: it is not mirrored.
            const int ours = c.hop.effective_iface();
            const int iface = mapped(map.to_ref, ours);
            if (ours >= 0 && iface < 0) break;
            netlab_ipb_push_add(iprmd, dest, len, c.hop.addr.value(), iface, c.hop.port.minor_port,
                                static_cast<int>(c.hop.metric), proto, c.source_id,
                                static_cast<int>(c.admin_distance));
            break;
        }
        case ip::FibCallKind::RouteDelete:
            netlab_ipb_push_route_delete(iprmd, dest, len, proto, c.source_id);
            break;
        case ip::FibCallKind::EntryDelete:
            netlab_ipb_push_entry_delete(iprmd, dest, len, c.hop.addr.value(), proto, c.source_id);
            break;
    }
}

// The reference's first_loopback_intf_index (ip_dispatch.pr.c:8427-8741): the first loopback
// not shut down with an address (:8542-8558), past any loopback before it that has none; failing
// one, the first interface not shut down with an address of its own (:8615-8626, :8694-8705; an
// unnumbered row has none here); failing that, the first IPv4 interface (:8728-8741).
// ip_cmn_rte_table_create reads it as "IPv4 is active on this node" (ip_rte_support.h,
// ip_rte_node_ipv4_active). Until 2026-12-30 the first step stopped at the first loopback even
// when it had no address, as this product's IfaceTable::first_loopback does.
int reference_first_loopback(const std::vector<const ip::Iface*>& kept) {
    for (std::size_t k = 0; k < kept.size(); ++k)
        if (kept[k]->is_loopback() && kept[k]->status != ip::IfaceStatus::Shutdown && kept[k]->has_address)
            return static_cast<int>(k);
    for (std::size_t k = 0; k < kept.size(); ++k)
        if (kept[k]->status != ip::IfaceStatus::Shutdown && kept[k]->has_address) return static_cast<int>(k);
    return kept.empty() ? ip::kIfaceInvalid : 0;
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
        epoch_check(s);
        IpBridgeReady r{static_cast<long long>(md.node), {}};
        for (const ip::Iface& f : md.ifaces.all())
            if (reference_keeps(f.config_row < 0, f.out_strm) && f.has_address &&
                f.primary.addr != netaddr::Ipv4Address::unspecified())
                r.networks.push_back(f.primary.prefix.network().value());
        s.ready.push_back(std::move(r));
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
    auto map = std::make_shared<IndexMap>();
    std::vector<const ip::Iface*> kept;
    for (const ip::Iface& f : md.ifaces.all()) {
        if (!reference_keeps(f.config_row < 0, f.out_strm)) {
            map->to_ref.push_back(-1);
            continue;
        }
        map->to_ref.push_back(static_cast<int>(kept.size()));
        map->to_ours.push_back(static_cast<int>(map->to_ref.size() - 1));
        kept.push_back(&f);
        NetlabIpbIface d{};
        d.name = f.name.c_str();
        d.has_address = f.has_address ? 1 : 0;
        d.addr = f.has_address ? f.primary.addr.value() : 0u;
        // A row with no address has 0.0.0.0 and the mask 255.255.255.255 in the reference
        // (ip_dispatch.pr.c:1816-1822, :2893-2899); src/ip_rte_bridge.c applies the same rule.
        d.mask = f.has_address ? mask_bits(f.primary.prefix.length()) : 0xFFFFFFFFu;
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
    n.first_loopback = reference_first_loopback(kept);
    n.num_ifaces = static_cast<int>(ifaces.size());
    n.ifaces = ifaces.data();
    void* iprmd = netlab_ipb_build(&n, shell);
    {
        std::lock_guard lk(s.mu);
        s.nodes[n.node_objid] = Bridged{&md, iprmd, map};
    }
    md.fib.set_call_observer([iprmd, map](const ip::FibCall& c) { push(iprmd, *map, c); });
}

// This product's IP has handled a failure or recovery and relayed it to its own clients; the
// reference's observer relays it to the clients of its registry (src/ip_rte_bridge.c,
// netlab_ipb_fail_rec). Only a node the bridge built module data for has such clients: a
// reference model registers through ip_observer_client_register only after asking for its
// node's module data.
void on_fail_rec(ip::ModuleData& md, const ip::FailRecEvent& ev) {
    Bridged* b = find(static_cast<long long>(md.node));
    if (b == nullptr || b->md != &md) return;
    // An interface the reference's table does not hold has no event there.
    const int ours = static_cast<int>(ev.iface_index);
    const int iface = b->map ? mapped(b->map->to_ref, ours) : ours;
    if (ours >= 0 && iface < 0) return;
    netlab_ipb_fail_rec(b->iprmd, ev.code, iface, static_cast<long long>(ev.object));
}

// ---- The IP networks table, before the run -----------------------------------------------------
//
// The reference's ip_dispatch registers its interfaces' networks in the network-wide networks table
// in its wake-up phase 2 (ip/ip_dispatch.pr.c:2177-2184) and, on a gateway or a passive-RIP node,
// its static routes' destinations (:2664); src/ip_rte_bridge.c says what is copied. This product's
// IP does not, so the bridge builds the table before the run, for a network that holds a client
// model, from each IP module's own configuration and streams, through the procedure this product's
// phase 2 decides its interfaces by (ip::plan_interfaces), less what the reference's table would
// not hold (reference_keeps). The ORDER is the reference's:
//   - IP modules in the order their begin-simulation interrupts are delivered (np::Network::
//     begsim_order: node priority, module priority, then object id; measured, finding K72). Every
//     step from ip_dispatch's begsim to ip_dispatch_init_phase_2 is a self interrupt at the same
//     instant (init -> wait -> wait_1 -> wait_2 -> cmn_rte_tbl, ip_dispatch.pr.c:12817-13111), so
//     the reference runs every module's phase 2 in that order (sim/docs/kernel.md, "the
//     reference's key": an instant's events in order of their parents);
//   - within a module, interface-table order (ip_dispatch_intf_info_objid_get, :9332-9380:
//     aggregates, physical rows, loopbacks, tunnels -- this product's IP has the middle two), then
//     the static routes;
//   - a network already registered is not registered again (:5449-5450), and the first read
//     appends the classful network of every subnetted one (nato.ex.c, nato_table_build_complete),
//     which the bridge does here, so that no reader writes the table during the run.
// The first reader in the reference is a routing protocol woken by a remote interrupt that phase 2
// schedules at the same instant (:5345), one generation after every module's phase 2, so the
// table it reads is this one. Tested against the order this product's phase 2 runs in, in one
// partition under the reference's event order (tests/test_ip_bridge.cpp, "the networks table").
// ---- The address table, before the run ---------------------------------------------------------
//
// The reference fills the network-wide address table `ip_table` at the first instant from two
// places, and the bridge does both here, before the run, in the reference's order
// (src/ip_rte_bridge.c, "The address table, before the run", says what is copied):
//   - first, every HSRP group's configured virtual address. hsrp_group registers it on entering
//     Initial, three self interrupts after its creation (init_one -> init_two -> init_three ->
//     Initial, ref/src/hsrp_group.pr.c:3407, :3450, :3466), and hsrp creates and invokes every
//     group from rrp_mgr's begsim (ref/src/rrp_mgr.pr.c:364-367; ref/src/hsrp.pr.c:1672, :157,
//     :742): the registrations are the fourth generation of the instant, rrp modules in begsim
//     order and, in a module, groups in the order hsrp_groups_start creates them (hsrp_groups,
//     below);
//   - then every numbered interface's address, at ip_dispatch_init_phase_2, the FIFTH generation
//     (init -> wait -> wait_1 -> wait_2 -> cmn_rte_tbl: self interrupts at ip/ip_dispatch.pr.c:850,
//     :1302, :13062 and :13091, and phase 2 on the transition at :13111), in the order and with
//     the filters of the networks table below (:2177-2181 registers the address beside the
//     network).
// An instant's events run in order of their parents (sim/docs/kernel.md, "the reference's key"),
// so every event of one generation runs before any of the next: every virtual address precedes
// every interface address. The reference's other sites are not reached here, and finding K106
// says why for each: subinterfaces and secondary addresses (:3121-3134, :9579) and the router id
// (:6299), which this product's IP has no configuration for; dual-MSFC (:11669, :11697) and DHCP
// (:12271).

std::int64_t attr_int(np::ObjId obj, std::string_view name) {
    auto v = np::kp::op_ima_obj_attr_get(obj, name);
    if (!v) return 0;
    if (const auto* i = std::get_if<std::int64_t>(&*v)) return *i;
    if (const auto* d = std::get_if<double>(&*v)) return static_cast<std::int64_t>(*d);
    return 0;
}

int rows_of(np::ObjId compound) {
    return np::kp::op_topo_child_count(compound, np::kp::OPC_OBJTYPE_GENERIC).value_or(0);
}

np::ObjId row_of(np::ObjId compound, int index) {
    return np::kp::op_topo_child(compound, np::kp::OPC_OBJTYPE_GENERIC, index).value_or(np::kInvalidObjId);
}

np::ObjId compound_of(np::ObjId obj, std::string_view name) {
    return np::kp::op_ima_obj_attr_get_objid(obj, name).value_or(np::kInvalidObjId);
}

// The groups hsrp_groups_start creates, in its order (ref/src/hsrp.pr.c:363-742): for each row of
// `params`, its subinterfaces' groups first (the same procedure on `Subinterface Information`,
// :424-454), then -- with the row's `Status` on -- each of its `Group Information` rows (:488-742),
// unless a group of the same "<interface>:<number>" has been created already (:503-511; the hash
// table is the process's, shared by the recursion). A row's interface is `Interface Name` for a
// physical row and `Name` for a subinterface (:387, :408). What is kept of each group is the text
// of its first `Virtual Address Information` row's `Primary IP Address` (:524-530).
void hsrp_groups(np::ObjId params, bool subinterfaces, std::set<std::string, std::less<>>& created,
                 std::vector<std::string>& vips) {
    const int n = rows_of(params);
    for (int index = 0; index < n; ++index) {
        const np::ObjId row = row_of(params, index);
        const std::string iface =
            np::kp::op_ima_obj_attr_get_str(row, subinterfaces ? "Name" : "Interface Name").value_or("");
        const bool status = attr_int(row, "Status") != 0;
        const np::ObjId groups = status ? compound_of(row, "Group Information") : np::kInvalidObjId;
        if (np::kp::op_ima_obj_attr_exists(row, "Subinterface Information").value_or(false)) {
            const np::ObjId subs = compound_of(row, "Subinterface Information");
            if (rows_of(subs) > 0) hsrp_groups(subs, true, created, vips);
        }
        if (!status) continue;
        const int num_groups = rows_of(groups);
        for (int g = 0; g < num_groups; ++g) {
            const np::ObjId group = row_of(groups, g);
            const std::string key = iface + ":" + std::to_string(static_cast<std::int32_t>(attr_int(group, "Number")));
            if (!created.insert(key).second) continue;
            const np::ObjId vaddr = row_of(compound_of(group, "Virtual Address Information"), 0);
            vips.push_back(np::kp::op_ima_obj_attr_get_str(vaddr, "Primary IP Address").value_or(""));
        }
    }
}

bool network_has_client(State& s, const np::Network& net) {
    std::size_t partitions = 0;
    (void)client_node(s, net, np::kInvalidObjId, partitions);  // fills the census
    return !s.census.nodes.empty();
}

np::KpStatus networks_init(np::Network& net) {
    State& s = state();
    {
        std::lock_guard lk(s.mu);
        if (!network_has_client(s, net)) return {};
    }
    // A second Network while another is alive: its client models refuse themselves at their first
    // invocation (src/refport_fsm.cpp), and the statics are not this network's to write.
    if (!owns_reference_state(net)) return {};
    netlab_ipb_networks_table_create();
    for (np::ProcessorModule* m : net.begsim_order()) {
        if (m->attrs().process_model != "rrp_mgr") continue;
        const np::ObjId module = m->objid();
        auto r = net.read_as(module, [&] {
            std::set<std::string, std::less<>> created;
            std::vector<std::string> vips;
            hsrp_groups(compound_of(module, "HSRP Parameters"), false, created, vips);
            for (const std::string& vip : vips)
                netlab_ipb_hsrp_vip_register(vip.c_str(), static_cast<long long>(m->node()),
                                             static_cast<long long>(module));
        });
        if (!r) return r;
    }
    for (np::ProcessorModule* m : net.begsim_order()) {
        if (m->attrs().process_model != ip::kModelDispatch) continue;
        const np::ObjId module = m->objid();
        const auto node = static_cast<long long>(m->node());
        auto r = net.read_as(module, [&] {
            const ip::NodeIpConfig cfg = ip::read_config(module);
            const ip::IfaceStreams streams = ip::discover_iface_streams(module);
            for (const ip::PlannedIface& p : ip::plan_interfaces(cfg, streams.by_addr_index)) {
                if (p.invalid_address || !p.has_address || !reference_keeps(p.logical, p.out_strm)) continue;
                if (p.primary.addr == netaddr::Ipv4Address::unspecified()) continue;  // IpI_No_Ip_Address, :2177
                netlab_ipb_address_register(p.primary.addr.value(), node, static_cast<long long>(module));
                netlab_ipb_network_register(p.primary.prefix.network().value(), node, static_cast<long long>(module));
            }
            if (cfg.gateway || cfg.passive_rip) {
                const auto params =
                    np::kp::op_ima_obj_attr_get_objid(module, cfg.gateway ? "ip router parameters" : "ip host parameters");
                if (params) netlab_ipb_static_networks_register(node, static_cast<long long>(module),
                                                                static_cast<long long>(*params));
            }
        });
        if (!r) return r;
    }
    netlab_ipb_networks_table_complete();
    netlab_ipb_address_table_complete();
    return {};
}

}  // namespace

np::KpStatus ip_bridge_register(np::ProcessModelRegistry& reg) {
    ip_bridge_install();
    if (auto r = reg.add_network_init("refport: the reference's IP networks table", &networks_init);
        !r && r.error() != np::KpError::Duplicate)
        return r;
    return {};
}

void ip_bridge_install() {
    ip::set_module_data_ready_hook(&on_ready);
    ip::set_fail_rec_hook(&on_fail_rec);
}

void ip_bridge_client(std::string_view process_model) {
    State& s = state();
    std::lock_guard lk(s.mu);
    s.clients.emplace(process_model);
}

std::vector<IpBridgeReady> ip_bridge_ready_log() {
    State& s = state();
    std::lock_guard lk(s.mu);
    epoch_check(s);
    return s.ready;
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
bool node_holds_ip(np::ObjId node) {
    const np::Network* net = np::kp::op_kp_network();
    if (net == nullptr) return false;
    for (const auto& m : net->modules())
        if (m->node() == node && m->attrs().process_model == "ip_dispatch") return true;
    return false;
}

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
    s.nodes[node] = Bridged{nullptr, shell, nullptr};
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

// The reference's interface index on `node`, as this product's.
std::int32_t our_iface(long long node, int iface) {
    if (iface < 0) return ip::kIfaceInvalid;
    Bridged* b = find(node);
    if (b == nullptr || !b->map) return iface;
    const int ours = mapped(b->map->to_ours, iface);
    return ours < 0 ? ip::kIfaceInvalid : ours;
}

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
    spec.out_iface = refport::our_iface(node_objid, iface);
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

void netlab_ipb_networks_table_use(int write, const char* who) {
    namespace np = netlab::process;
    // Before the run -- the bridge's own build -- there is one thread and nothing to refuse.
    const np::ProcessorModule* self = np::kp::op_kp_module();
    if (self == nullptr || !self->network().started()) return;
    const auto ok = np::kp::shared_state_use_allowed("ip_networks_table", write != 0);
    if (ok && !*ok)
        netlab::refport::unimplemented(
            (std::string(who) + " (the IP networks table, written during this run and used from two partitions)")
                .c_str());
}

long long netlab_ipb_native_calls() { return netlab::refport::g_native_calls.load(std::memory_order_relaxed); }

void* netlab_ipb_module_data_of(long long node_objid) { return netlab::refport::ip_bridge_module_data(node_objid); }

void* netlab_ipb_module_data_early(long long node_objid) {
    return netlab::refport::ip_bridge_module_data_early(node_objid);
}

int netlab_ipb_node_has_ip(long long node_objid) {
    // From the network's modules, not the registry: a node of another partition registers its IP
    // in its own thread, so a registry lookup would answer by the race (finding K172).
    return netlab::refport::node_holds_ip(static_cast<netlab::process::ObjId>(node_objid)) ? 1 : 0;
}

}  // extern "C"
