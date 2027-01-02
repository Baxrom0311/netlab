#include "netlab/ethernet/bridge.hpp"

#include <algorithm>
#include <format>
#include <utility>

#include "netlab/ethernet/formats.hpp"
#include "netlab/ethernet/stp.hpp"
#include "netlab/ethernet/topology.hpp"
#include "netlab/ethernet/transceiver.hpp"

namespace netlab::ethernet {

using namespace process::kp;
using process::IntrptType;

namespace {
double attr_dbl(ObjId obj, std::string_view name, double fallback) {
    double v = fallback;
    if (auto r = op_ima_obj_attr_get(obj, name, v); !r) return fallback;
    return v;
}
std::int64_t attr_int(ObjId obj, std::string_view name, std::int64_t fallback) {
    std::int64_t v = fallback;
    if (auto r = op_ima_obj_attr_get(obj, name, v); !r) return fallback;
    return v;
}
// The one row of a compound `MAC Parameters` attribute, or invalid when the module has none.
ObjId mac_parameters_row(ObjId module) {
    auto* m = op_kp_module();
    if (m == nullptr) return process::kInvalidObjId;
    const process::Network& net = m->network();
    const auto comp = net.attr(module, "MAC Parameters");
    if (!comp || !std::holds_alternative<ObjId>(*comp)) return process::kInvalidObjId;
    const auto& rows = net.object(std::get<ObjId>(*comp)).children;
    return rows.size() == 1 ? rows.front() : process::kInvalidObjId;
}
// The "address" a process of `module` registered in the process registry, or kUninitAddr.
std::int64_t registered_address_of(ObjId module) {
    auto found = op_pro_registry_discover("", {{"module objid", process::AttrValue{module}}});
    if (!found) return kUninitAddr;
    for (const process::ProHandle& h : *found) {
        auto v = op_pro_registry_attr_get(h, "address");
        if (v && std::holds_alternative<std::int64_t>(*v)) return std::get<std::int64_t>(*v);
    }
    return kUninitAddr;
}
// The "mac_type" a process of `module` registered, or empty. The reference's bridge tells a port's
// technology by this record of its MAC (bridges/bridge_dispatch_v2.pr.c:1835-1868); the reference's
// WLAN MAC registers "wireless_lan" (wireless_lan/wlan_mac.pr.c:7347-7368).
std::string registered_mac_type_of(ObjId module) {
    auto found = op_pro_registry_discover("", {{"module objid", process::AttrValue{module}}});
    if (!found) return {};
    for (const process::ProHandle& h : *found) {
        auto v = op_pro_registry_attr_get(h, "mac_type");
        if (v && std::holds_alternative<std::string>(*v)) return std::get<std::string>(*v);
    }
    return {};
}
std::string attr_str(ObjId obj, std::string_view name) {
    std::string v;
    if (auto r = op_ima_obj_attr_get(obj, name, v); !r) return {};
    return v;
}
bool sim_toggle(std::string_view name, bool fallback) {
    auto v = op_ima_sim_attr_get(name);
    if (!v) return fallback;
    auto t = process::attr_as_toggle(*v);
    return t ? *t : fallback;
}
// "10:untagged,20:tagged" -> VLAN membership of a port.
std::vector<VlanMember> parse_vlans(const std::string& spec) {
    std::vector<VlanMember> out;
    std::size_t pos = 0;
    while (pos < spec.size()) {
        std::size_t comma = spec.find(',', pos);
        if (comma == std::string::npos) comma = spec.size();
        std::string item = spec.substr(pos, comma - pos);
        pos = comma + 1;
        if (item.empty()) continue;
        VlanMember m;
        const std::size_t colon = item.find(':');
        try {
            m.vid = std::stoi(item.substr(0, colon));
        } catch (...) {
            continue;
        }
        if (colon != std::string::npos) m.send_tagged = item.find("tagged") != std::string::npos &&
                                                        item.find("untagged") == std::string::npos;
        out.push_back(m);
    }
    return out;
}
}  // namespace

// ---- PortInfo / BridgeShared ------------------------------------------------------------------

const VlanMember* PortInfo::vlan(int vid) const {
    for (const VlanMember& m : vlans)
        if (m.vid == vid) return &m;
    return nullptr;
}
bool PortInfo::member_of(int vid) const { return vlan(vid) != nullptr; }

PortInfo* BridgeShared::port_by_number(int port_no) {
    for (PortInfo& p : ports)
        if (p.used && p.port_no == port_no) return &p;
    return nullptr;
}
const PortInfo* BridgeShared::port_by_number(int port_no) const {
    for (const PortInfo& p : ports)
        if (p.used && p.port_no == port_no) return &p;
    return nullptr;
}
PortInfo* BridgeShared::port_by_stream(int stream) {
    if (stream < 0 || static_cast<std::size_t>(stream) >= ports.size()) return nullptr;
    return &ports[static_cast<std::size_t>(stream)];
}

// ---- filtering database -----------------------------------------------------------------------

std::size_t FilteringDatabase::bucket_of(std::int64_t address) {
    const std::uint64_t v = static_cast<std::uint64_t>(address);
    return static_cast<std::size_t>(v % kFdbBuckets);
}

bool FilteringDatabase::aged(const Entry& e, SimTime now, double aging, double forward_delay) const {
    const double elapsed = (now - e.stamp).seconds();
    if (elapsed > aging) return true;
    return e.early_aging && elapsed > forward_delay;
}

const FilteringDatabase::Entry* FilteringDatabase::search(std::int64_t address, int vid, bool remove_if_aged,
                                                          SimTime now, double aging, double forward_delay,
                                                          bool shared_vlan) {
    if (address == kBroadcastAddr || address == kPvstMcastAddr) return nullptr;
    auto& bucket = buckets_[bucket_of(address)];
    for (std::size_t i = 0; i < bucket.size();) {
        Entry& e = bucket[i];
        const bool match = e.address == address && (shared_vlan || e.vid == vid);
        const bool is_aged = aged(e, now, aging, forward_delay);
        if (!match) {
            if (is_aged) {
                bucket.erase(bucket.begin() + static_cast<std::ptrdiff_t>(i));
                continue;
            }
            ++i;
            continue;
        }
        if (is_aged && remove_if_aged) {
            bucket.erase(bucket.begin() + static_cast<std::ptrdiff_t>(i));
            return nullptr;
        }
        if (is_aged) return nullptr;
        return &e;
    }
    return nullptr;
}

void FilteringDatabase::learn(std::int64_t address, int vid, int port, SimTime now, bool early_aging,
                              bool shared_vlan) {
    auto& bucket = buckets_[bucket_of(address)];
    for (Entry& e : bucket) {
        if (e.address == address && (shared_vlan || e.vid == vid)) {
            e.port = port;
            e.stamp = now;
            e.early_aging = early_aging;
            return;
        }
    }
    bucket.insert(bucket.begin(), Entry{address, vid, port, early_aging, now});
}

void FilteringDatabase::flush_aged(SimTime now, double aging, double forward_delay) {
    for (auto& bucket : buckets_) {
        for (std::size_t i = 0; i < bucket.size();) {
            if (aged(bucket[i], now, aging, forward_delay)) {
                bucket.erase(bucket.begin() + static_cast<std::ptrdiff_t>(i));
            } else {
                bucket[i].early_aging = true;
                ++i;
            }
        }
    }
}

void FilteringDatabase::flush_port(int port) {
    for (auto& bucket : buckets_)
        bucket.erase(std::remove_if(bucket.begin(), bucket.end(), [port](const Entry& e) { return e.port == port; }),
                     bucket.end());
}

void FilteringDatabase::swap_port(int from, int to) {
    for (auto& bucket : buckets_)
        for (Entry& e : bucket)
            if (e.port == from) e.port = to;
}

std::size_t FilteringDatabase::size() const {
    std::size_t n = 0;
    for (const auto& b : buckets_) n += b.size();
    return n;
}

std::vector<FilteringDatabase::Entry> FilteringDatabase::entries() const {
    std::vector<Entry> out;
    for (const auto& b : buckets_)
        for (const Entry& e : b) out.push_back(e);
    return out;
}

// ---- bridge_dispatch_v2 -----------------------------------------------------------------------

const FsmDef& BridgeDispatch::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "bridge_dispatch_v2";
        d.initial = "register";
        d.states = {
            {"register", false, "register_enter", "", "publish protocol = bridge"},
            {"wait", false, "wait_enter", "", "let the port MACs initialise"},
            {"init", false, "init_enter", "init_exit", "parse the configuration and build the port map"},
            {"spawn", false, "spawn_enter", "spawn_exit", "create the relay and the spanning-tree entity"},
            {"idle", false, "", "idle_exit", "accept frames from the ports and dispatch them"},
        };
        d.transitions = {
            {"register", "wait", "SELF", "", "tr_0"},
            {"register", "register", "default", "", "tr_r"},
            {"wait", "init", "SELF", "", "tr_1"},
            {"wait", "wait", "default", "", "tr_w"},
            {"init", "spawn", "SELF", "", "tr_2"},
            {"init", "init", "default", "", "tr_i"},
            {"spawn", "idle", "SELF", "", "tr_3"},
            {"spawn", "spawn", "default", "", "tr_s"},
            {"idle", "idle", "default", "", "tr_4"},
        };
        d.attributes = {
            {"Bridge Configuration.Priority", process::AttrValue{std::int64_t{32768}}, "", "bridge priority", {}},
            {"Bridge Configuration.Spanning Tree Protocol", process::AttrValue{std::int64_t{2}}, "",
             "0 = STP (802.1D), 2 = RSTP (802.1w)", {{"STP (802.1D)", 0.0}, {"RSTP (802.1w)", 2.0}}},
            {"Bridge Configuration.BPDU Service Rate", process::AttrValue{100000.0}, "packets/sec", "", {}},
            {"Bridge Configuration.Packet Service Rate", process::AttrValue{500000.0}, "packets/sec", "", {}},
            {"Bridge Configuration.Timers.Maximum Age", process::AttrValue{20.0}, "sec", "", {}},
            {"Bridge Configuration.Timers.Forward Delay", process::AttrValue{15.0}, "sec", "", {}},
            {"Bridge Configuration.Timers.Hello Interval", process::AttrValue{2.0}, "sec", "", {}},
            {"Bridge Configuration.Timers.Aging Time", process::AttrValue{300.0}, "sec", "", {}},
            {"Bridge Configuration.QoS Parameters.QoS Support", process::AttrValue{std::int64_t{0}}, "", "", {}},
            {"VLAN Configuration.Scheme", process::AttrValue{std::int64_t{0}}, "",
             "0 = No VLANs, 1 = Port-Based VLAN", {{"No VLANs", 0.0}, {"Port-Based VLAN", 1.0}}},
            {"VLAN Configuration.Spanning Tree Creation Mode", process::AttrValue{std::int64_t{1}}, "",
             "0 = Multiple, 1 = Shared, 2 = Per-VLAN", {}},
        };
        // Our own state, in our own names and types -- the convention is in
        // sim/docs/model-authoring.md: this field describes what the class actually holds,
        // never a transliteration of the reference's declarations.
        d.state_vars = {"std::shared_ptr<BridgeShared> shared_",
                        "ObjId self_, node_",
                        "ProHandle relay_, bpe_",
                        "Stathandle dropped_, gdropped_, rcv_bitsec_, rcv_pksec_"};
        d.intrpts.begsim = true;
        // Network wide, so that the bridge also hears about the node at the far end of a port.
        d.intrpts.failure = process::FailMode::NetworkWide;
        d.intrpts.recovery = process::FailMode::NetworkWide;
        d.subqueue_count = 2;
        d.doc = "Bridge/switch root process: configuration, port map, frame dispatching.";
        return d;
    }();
    return def;
}

void BridgeDispatch::bind(Binder& b) {
    b.exec("register_enter", &BridgeDispatch::register_enter);
    b.exec("wait_enter", &BridgeDispatch::wait_enter);
    b.exec("init_enter", &BridgeDispatch::init_enter);
    b.exec("init_exit", &BridgeDispatch::init_exit);
    b.exec("spawn_enter", &BridgeDispatch::spawn_enter);
    b.exec("spawn_exit", &BridgeDispatch::spawn_exit);
    b.exec("idle_exit", &BridgeDispatch::idle_exit);
    b.cond("SELF", &BridgeDispatch::c_self);
}

bool BridgeDispatch::c_self() const { return intrpt().type == IntrptType::Self; }

void BridgeDispatch::log(std::string line) const { module().network().log_at(module(), std::move(line)); }

void BridgeDispatch::register_enter() {
    if (entered_[0]) return;
    entered_[0] = true;
    self_ = op_id_self().value_or(process::kInvalidObjId);
    node_ = node_of(self_);
    shared_ = std::make_shared<BridgeShared>();
    shared_->dispatch = self_;
    shared_->eth = EthShared::of(module().network());
    (void)op_pro_registry_register("bridge");
    (void)op_pro_registry_attr_set(self(), "protocol", process::AttrValue{std::string("bridge")});
    // As the reference's dispatch registers itself (bridges/bridge_dispatch_v2.pr.c:1442-1445):
    // a port MAC that is not this module's own finds the streams to and from its higher layer by
    // discovering a neighbour at "mac_if" (tr/tr_mac_op_v2.pr.c:2843-2864). Our Ethernet MAC does
    // not look, so until a token-ring MAC sat under this bridge nothing missed the attribute.
    (void)op_pro_registry_attr_set(self(), "location", process::AttrValue{std::string("mac_if")});
    (void)op_pro_registry_attr_set(self(), "module objid", process::AttrValue{std::int64_t{self_}});
    (void)op_intrpt_schedule_self(op_sim_time().value_or(SimTime{}), 0);
}

void BridgeDispatch::wait_enter() {
    if (entered_[1]) return;
    entered_[1] = true;
    (void)op_intrpt_schedule_self(op_sim_time().value_or(SimTime{}), 0);
}
void BridgeDispatch::init_enter() {
    if (entered_[2]) return;
    entered_[2] = true;
    (void)op_intrpt_schedule_self(op_sim_time().value_or(SimTime{}), 0);
}

void BridgeDispatch::parse_configuration() {
    BridgeConfig& c = shared_->cfg;
    c.priority = static_cast<int>(attr_int(self_, "Bridge Configuration.Priority", 32768));
    c.stp = attr_int(self_, "Bridge Configuration.Spanning Tree Protocol", 2) == 0 ? StpVersion::Stp
                                                                                   : StpVersion::Rstp;
    c.bpdu_service_rate = attr_dbl(self_, "Bridge Configuration.BPDU Service Rate", 100000.0);
    c.packet_service_rate = attr_dbl(self_, "Bridge Configuration.Packet Service Rate", 500000.0);
    c.aging_time = attr_dbl(self_, "Bridge Configuration.Timers.Aging Time", 300.0);
    c.qos = attr_int(self_, "Bridge Configuration.QoS Parameters.QoS Support", 0) != 0;
    c.vlan = attr_int(self_, "VLAN Configuration.Scheme", 0) == 0 ? VlanScheme::None : VlanScheme::PortBased;
    const std::int64_t mode = attr_int(self_, "VLAN Configuration.Spanning Tree Creation Mode", 1);
    c.tree_mode = mode == 0 ? TreeMode::Multiple : (mode == 2 ? TreeMode::PerVlan : TreeMode::Shared);
    c.sim_efficiency = sim_toggle("Switch Sim Efficiency", true);

    if (c.bpdu_service_rate <= 0 || c.packet_service_rate <= 0 || c.aging_time <= 0) {
        (void)op_sim_end("Bridge: a configured rate or timer is not positive");
        return;
    }
    if (c.sim_efficiency) {
        // `Switch Sim Efficiency` keeps the tree from re-converging: the hello and max-age timers
        // never expire and a port forwards after two forward delays of 2 s. The three timer
        // attributes are then neither read nor range-checked, exactly as in the studied model.
        c.max_age = process::kInfiniteDouble;
        c.hello_time = process::kInfiniteDouble;
        c.forward_delay = 2.0;
    } else {
        c.max_age = attr_dbl(self_, "Bridge Configuration.Timers.Maximum Age", 20.0);
        c.forward_delay = attr_dbl(self_, "Bridge Configuration.Timers.Forward Delay", 15.0);
        c.hello_time = attr_dbl(self_, "Bridge Configuration.Timers.Hello Interval", 2.0);
        if (c.max_age <= 0 || c.forward_delay <= 0 || c.hello_time <= 0) {
            (void)op_sim_end("Bridge: a configured rate or timer is not positive");
            return;
        }
    }
    shared_->current_aging = c.aging_time;
}

void BridgeDispatch::build_port_map() {
    auto* m = op_kp_module();
    if (m == nullptr) return;
    const int streams = m->max_in_stream() + 1;
    shared_->ports.assign(static_cast<std::size_t>(std::max(streams, 0)), PortInfo{});
    int port_no = 0;
    for (const StreamRef& s : in_streams_of(self_)) {
        if (s.index < 0 || static_cast<std::size_t>(s.index) >= shared_->ports.size()) continue;
        PortInfo& p = shared_->ports[static_cast<std::size_t>(s.index)];
        p.stream = s.index;
        p.mac = s.module;
        const auto has_mac = op_ima_obj_attr_exists(s.module, "MAC Parameters.Address");
        // A port MAC of the reference's (tr_mac_op_v2) carries `MAC Parameters` as a compound
        // attribute with one row, not as dotted scalars; its address and duplex mode are read
        // from where that model publishes them (below).
        const ObjId ref_row = has_mac && *has_mac ? process::kInvalidObjId : mac_parameters_row(s.module);
        // A WLAN port: the reference's bridge takes it for RADIO_CONNECTED, and connected when its
        // MAC has a radio transmitter at all (bridge_dispatch_v2.pr.c:1855-1858, :2009-2022).
        const bool wlan = ref_row == process::kInvalidObjId && (!has_mac || !*has_mac) &&
                          registered_mac_type_of(s.module) == "wireless_lan";
        if ((!has_mac || !*has_mac) && ref_row == process::kInvalidObjId && !wlan) continue;  // not a MAC: unconnected or an RSM port
        auto tx = wlan ? std::optional<StreamRef>{} : out_stream_to_transceiver(s.module);
        // A port on a coax segment is connected when its transmitter is tapped onto a bus: the
        // reference counts the transmitter's taps (bridges/bridge_dispatch_v2.pr.c:1903-1931,
        // `op_topo_assoc_count (tx_id, OUT, LKTAP)`), and a bus has no single peer.
        const bool tapped = tx && m->network().tap_of(tx->module).has_value();
        const bool connected = wlan ? op_topo_assoc(s.module, OPC_TOPO_ASSOC_OUT, OPC_OBJTYPE_RATX, 0).has_value()
                                    : tx && (tapped || peer_receiver_of(tx->module) != process::kInvalidObjId);
        if (tx && !tapped) p.link = m->network().link_of(tx->module).value_or(process::kInvalidObjId);
        const std::string prefix = std::format("Port Configuration.{}.", s.index);
        p.enabled = attr_int(self_, prefix + "Status", 1) != 0;
        p.oper_up = attr_int(self_, prefix + "Operational Status", 1) != 0;
        p.active = p.enabled && p.oper_up;
        p.priority = static_cast<int>(attr_int(self_, prefix + "Priority", 128));
        p.cost = static_cast<int>(attr_int(self_, prefix + "Cost", kCostLinkSpeedBased));
        const std::int64_t cfg_addr = attr_int(self_, prefix + "MAC Address", -1);
        p.mac_address_configured = cfg_addr >= 0;
        if (p.mac_address_configured) p.mac_address = cfg_addr;  // an unconnected row's too (W70)
        p.fast_start = static_cast<FastStart>(attr_int(self_, prefix + "Fast Start Mode", 2));
        p.link_type = static_cast<LinkType>(attr_int(self_, prefix + "Link Type", 0));
        p.type = static_cast<PortType>(attr_int(self_, prefix + "VLAN Parameters.Port Type", -1));
        p.pvid = static_cast<int>(attr_int(self_, prefix + "VLAN Parameters.Port VLAN Identifier", 1));
        p.vlans = parse_vlans(attr_str(self_, prefix + "VLAN Parameters.Supported VLANs"));
        if (p.vlans.empty()) p.vlans.push_back(VlanMember{p.pvid, p.type == PortType::Trunk, 0, kCostLinkSpeedBased});
        // The MAC's *derived* duplex mode, not the configured attribute: a port MAC on a hub
        // or on a half-duplex neighbour is downgraded during its own initialisation and
        // publishes the result in `effective operational mode` (and in its registry record).
        // Every port MAC of this node has finished that step before the dispatch reaches `init`
        // exit, because all events of one timestamp run in module order and the port MACs are
        // created before the queue module. A shared segment must not be treated as an RSTP
        // point-to-point link.
        std::int64_t duplex = attr_int(s.module, "effective operational mode", -1);
        if (duplex < 0)  // the MAC has not published it yet: fall back to the configured value
            duplex = attr_int(s.module, "MAC Parameters.Operational Mode", 1);
        // The reference's token-ring MAC writes the mode it settled on back onto its row
        // (Switched = 1, Shared = 0; tr/tr_mac_op_v2.pr.c:2379-2383).
        if (ref_row != process::kInvalidObjId) duplex = attr_int(ref_row, "Operational Mode", 1);
        // A tap is a shared segment whatever the MAC says: the reference's RSTP port set-up treats
        // a TAP_CONNECTED port as shared (bridge_dispatch_v2.pr.c:1127-1136), and the coax MAC's
        // row has no `Operational Mode` to read (ethcoax/eth_mac_v2.pr.m).
        if (tapped) duplex = 0;
        // ...and so is a radio port (bridge_dispatch_v2.pr.c:1132-1136).
        if (wlan) duplex = 0;
        p.full_duplex = duplex != 0;
        if (tx) p.link_speed = attr_dbl(tx->module, "data rate", 0.0);
        if (shared_->eth != nullptr)
            p.mac_address = cfg_addr >= 0 ? cfg_addr : shared_->eth->addresses().address_of(s.module).value_or(kUninitAddr);
        // A reference MAC is not in this module's address registry. It publishes the address its
        // ring gave it in its own process-registry record (tr/tr_mac_op_v2.pr.c:2669-2672), which
        // is where the reference's bridge reads a port's address from as well.
        if ((ref_row != process::kInvalidObjId || wlan) && cfg_addr < 0) p.mac_address = registered_address_of(s.module);
        if (!connected) continue;
        p.used = true;
        p.port_no = ++port_no;
        // A WLAN port's cost is that of the lowest rate of its set, 1 Mbit/s, whatever it runs at
        // (bridge_dispatch_v2.pr.c:1011-1017).
        if (p.cost == kCostLinkSpeedBased) p.cost = wlan ? 500 : path_cost_for_rate(p.link_speed);
        shared_->used_ports.push_back(s.index);
    }
    shared_->num_ports = port_no;
    if (port_no > 255) (void)op_sim_end("Bridge: more than 255 used ports");
}

void BridgeDispatch::choose_bridge_address() {
    EthShared* eth = shared_->eth;
    std::int64_t address = kUninitAddr;
    // A configured port MAC address wins: the lowest ROW's, whether its port is connected or not.
    // Finding W70: the reference parses every row's `MAC Address`, an unconnected port's too
    // (`port_mac_addr_arr [out_strm_index] = stb_port_MAC_address_parse (row_objid)` in both
    // branches of its port map), and stb_bridge_id_determine takes the first configured entry
    // from row 0 (bridges/bridge_dispatch_v2.pr.m). This walked the used ports by port number
    // until W70, so an unconnected row's address was never the bridge's.
    for (const PortInfo& p : shared_->ports) {
        if (!p.mac_address_configured) continue;
        address = p.mac_address;
        break;
    }
    if (address == kUninitAddr) {
        // The first connected port's MAC address with the 16 "unknown OUI" bits set, so that an
        // auto-addressed bridge loses a root election against a configured one. The port MAC
        // addresses are unique, so this needs no "try the next one" fallback - which would make
        // the identifier depend on the order in which the bridges of a partitioned run
        // initialise.
        for (int n = 1; n <= shared_->num_ports; ++n) {
            const PortInfo* p = shared_->port_by_number(n);
            if (p == nullptr || p->mac_address < 0) continue;
            address = p->mac_address + kBridgeAddrPrefix;
            break;
        }
    }
    if (eth != nullptr && !eth->claim_bridge_address(address))
        (void)op_sim_end("Bridge: duplicate bridge address");
    shared_->bridge_address = address;
    shared_->bridge_id = make_bridge_id(shared_->cfg.priority, address);
}

void BridgeDispatch::init_exit() {
    parse_configuration();
    build_port_map();
    choose_bridge_address();
    auto reg = [&](std::string_view name, process::StatScope scope) {
        auto h = op_stat_reg(name, OPC_STAT_INDEX_NONE, scope);
        return h ? *h : Stathandle{};
    };
    dropped_ = reg("Bridge.Traffic Dropped (packets)", OPC_STAT_LOCAL);
    gdropped_ = reg("Bridge.Traffic Dropped (packets)", OPC_STAT_GLOBAL);
    rcv_bitsec_ = reg("Bridge.Traffic Received (bits/sec)", OPC_STAT_LOCAL);
    rcv_pksec_ = reg("Bridge.Traffic Received (packets/sec)", OPC_STAT_LOCAL);
}

void BridgeDispatch::spawn_enter() {
    if (entered_[3]) return;
    entered_[3] = true;
    (void)op_intrpt_schedule_self(op_sim_time().value_or(SimTime{}), 0);
}

void BridgeDispatch::spawn_exit() {
    if (auto h = op_pro_create("bridge_mac_relay_entity_v2", shared_.get())) {
        relay_ = *h;
        (void)op_pro_invoke(relay_, nullptr);
    }
    if (auto h = op_pro_create("bridge_protocol_entity", shared_.get())) {
        bpe_ = *h;
        (void)op_pro_invoke(bpe_, nullptr);
    }
}

// A link failed or recovered: the port on it changes its operational state and the spanning tree
// re-evaluates the roles.
//
// Only a LINK, as the reference: op_intrpt_source() is the failing link, and the port is the one
// whose `connected_link_objid` it is; any other source -- a node, this module, another link -- is
// not an adjacent link and is ignored (bridges/bridge_dispatch_v2.pr.c:1047-1056). A node's failure
// reaches a port as the failures of that node's links, which the Failure Recovery node writes by
// its `Node Failure Mode` (oms_failrec_support.ex.c:547-594; here src/refport_failrec.cpp reads
// them into the timeline). Until 2026-12-25 a failing node was also matched against each port's
// far end and this bridge's own node took every port down -- ours, and wrong for the reference's
// default `Node Only` mode, so removed (finding K151). A network built without link objects
// (EthBuilder's default) therefore has nothing a failure can name here.
void BridgeDispatch::handle_failrec(bool recover, ObjId source) {
    bool touched = false;
    for (PortInfo& p : shared_->ports) {
        if (!p.used) continue;
        if (source == process::kInvalidObjId || p.link != source) continue;
        if (!p.active) continue;  // an inactive port is not touched by a failure or a recovery
        p.oper_up = recover;
        // On a recovery the port starts BLOCKING and the spanning tree re-runs role selection;
        // on a failure the spanning-tree entity's `make_disabled` owns the port state.
        if (recover) p.state = PortState::Blocking;
        touched = true;
        if (bpe_.valid()) {
            // The port number travels in the invocation argument.
            static thread_local int port_arg = 0;
            port_arg = p.port_no;
            (void)op_pro_invoke(bpe_, &port_arg);
        }
    }
    if (touched && !bpe_.valid()) log("spanning tree entity missing on failure handling");
}

void BridgeDispatch::idle_exit() {
    const process::Interrupt& in = intrpt();
    if (in.type == IntrptType::Fail || in.type == IntrptType::Recover) {
        handle_failrec(in.type == IntrptType::Recover, in.source);
        return;
    }
    if (in.type != IntrptType::Stream) return;
    auto got = op_pk_get(in.strm);
    if (!got) return;
    packet::Packet pk = std::move(*got);

    PortInfo* port = shared_->port_by_stream(in.strm);
    if (port == nullptr || !port->used || !port->active || !port->oper_up) {
        (void)op_stat_write(dropped_, 1.0);
        (void)op_stat_write(gdropped_, 1.0);
        (void)op_pk_destroy(pk);
        return;
    }
    if (!in.ici) {
        (void)op_pk_destroy(pk);
        (void)op_sim_end("Bridge dispatch: frame without an indication ICI");
        return;
    }
    const std::int64_t src = op_ici_attr_get_int64(*in.ici, "src_addr").value_or(0);
    const std::int64_t dst = op_ici_attr_get_int64(*in.ici, "dest_addr").value_or(0);
    const std::int64_t proto = op_ici_attr_get_int64(*in.ici, "protocol_type").value_or(0);

    const double bits = static_cast<double>(pk.size_bits());
    (void)op_stat_write(rcv_bitsec_, bits);
    (void)op_stat_write(rcv_bitsec_, 0.0);
    (void)op_stat_write(rcv_pksec_, 1.0);
    (void)op_stat_write(rcv_pksec_, 0.0);

    if (dst == kSlowProtocolAddr) {  // LACP PDU on a port that does not run LACP
        (void)op_stat_write(dropped_, 1.0);
        (void)op_stat_write(gdropped_, 1.0);
        (void)op_pk_destroy(pk);
        return;
    }

    // The serviced-packet record travels with the frame.
    if (auto ind = create_ici(fmt_name::kBridgeIndication)) {
        (void)op_ici_attr_set_int64(*ind, "src_addr", src);
        (void)op_ici_attr_set_int64(*ind, "dest_addr", dst);
        (void)op_ici_attr_set_int64(*ind, "protocol_type", proto);
        (void)op_ici_attr_set_int64(*ind, "port_no", port->port_no);
        (void)op_ici_attr_set_int64(*ind, "in_strm", in.strm);
        (void)op_ici_attr_set_dbl(*ind, "time_stamp", op_sim_time_sec().value_or(0.0));
        (void)op_ici_attr_set_int64(*ind, "pvid", port->pvid);
        std::int64_t user_priority = 0;
        if (shared_->cfg.qos) {
            if (has_vlan_tag(pk)) user_priority = get_vlan_tag(pk).pcp;
        }
        (void)op_ici_attr_set_int64(*ind, "user_priority", user_priority);
        pk.set_ici(std::move(*ind));
    }

    const bool is_bpdu = dst == kBridgeBroadcastAddr ||
                         (dst == kPvstMcastAddr && shared_->cfg.tree_mode == TreeMode::PerVlan);
    const int subq = is_bpdu ? 0 : 1;
    const auto ins = op_subq_pk_insert(subq, std::move(pk), OPC_QPOS_TAIL);
    if (!ins || *ins != OPC_QINS_OK) {
        (void)op_stat_write(dropped_, 1.0);
        (void)op_stat_write(gdropped_, 1.0);
        return;
    }
    (void)op_stat_write(dropped_, 0.0);
    (void)op_stat_write(gdropped_, 0.0);
    if (is_bpdu) {
        if (!shared_->bpe_busy && bpe_.valid()) (void)op_pro_invoke(bpe_, nullptr);
    } else {
        if (!shared_->relay_busy && relay_.valid()) (void)op_pro_invoke(relay_, nullptr);
    }
}

// ---- bridge_mac_relay_entity_v2 ---------------------------------------------------------------

const FsmDef& BridgeRelay::table() {
    static const FsmDef def = [] {
        FsmDef d;
        d.model = "bridge_mac_relay_entity_v2";
        d.initial = "init";
        d.states = {
            {"init", true, "init_enter", "", "service time, statistics, filtering database"},
            {"idle", false, "", "idle_exit", "server idle"},
            {"busy", false, "busy_enter", "busy_exit", "serving one frame"},
        };
        d.transitions = {
            {"init", "idle", "", "", "tr_0"},
            {"idle", "busy", "SERVICE_START", "", "tr_1"},
            {"idle", "idle", "default", "", "tr_2"},
            {"busy", "idle", "SERVICE_COMPLETE_EMPTY", "", "tr_3"},
            {"busy", "busy", "SERVICE_COMPLETE", "", "tr_4"},
            {"busy", "busy", "default", "", "tr_5"},
        };
        d.doc = "Relay entity: one FIFO server, filtering database, forwarding and VLAN rules.";
        return d;
    }();
    return def;
}

void BridgeRelay::bind(Binder& b) {
    b.exec("init_enter", &BridgeRelay::init_enter);
    b.exec("idle_exit", &BridgeRelay::idle_exit);
    b.exec("busy_enter", &BridgeRelay::busy_enter);
    b.exec("busy_exit", &BridgeRelay::busy_exit);
    b.cond("SERVICE_START", &BridgeRelay::c_service_start);
    b.cond("SERVICE_COMPLETE", &BridgeRelay::c_service_complete);
    b.cond("SERVICE_COMPLETE_EMPTY", [this] { return c_service_complete() && c_queue_empty(); });
}

void BridgeRelay::log(std::string line) const { module().network().log_at(module(), std::move(line)); }

bool BridgeRelay::c_service_start() const {
    return invoke_mode() == process::InvokeMode::Direct && !op_subq_empty(1).value_or(true);
}
bool BridgeRelay::c_service_complete() const {
    return intrpt().type == IntrptType::Self && intrpt().code == kRelayServiceCompletion;
}
bool BridgeRelay::c_queue_empty() const { return op_subq_empty(1).value_or(true); }

void BridgeRelay::init_enter() {
    shared_ = static_cast<BridgeShared*>(parmem());
    self_ = op_id_self().value_or(process::kInvalidObjId);
    if (shared_ == nullptr) return;
    service_time_ = SimTime::from_seconds(1.0 / shared_->cfg.packet_service_rate);
    if (auto ici = create_ici(fmt_name::kMacRequest)) req_ = std::move(*ici);
    auto reg = [&](std::string_view name) {
        auto h = op_stat_reg(name, OPC_STAT_INDEX_NONE, OPC_STAT_LOCAL);
        return h ? *h : Stathandle{};
    };
    filtered_ = reg("Bridge.Traffic Filtered (packets)");
    fwd_pk_ = reg("Bridge.Traffic Forwarded (packets)");
    fwd_bits_ = reg("Bridge.Traffic Forwarded (bits)");
    fwd_pksec_ = reg("Bridge.Traffic Forwarded (packets/sec)");
    fwd_bitsec_ = reg("Bridge.Traffic Forwarded (bits/sec)");
}

void BridgeRelay::idle_exit() {
    if (shared_ == nullptr) return;
    if (invoke_mode() == process::InvokeMode::Direct && !op_subq_empty(1).value_or(true)) {
        const SimTime now = op_sim_time().value_or(SimTime{});
        (void)op_intrpt_schedule_self(now + service_time_, kRelayServiceCompletion);
    }
}

void BridgeRelay::busy_enter() {
    if (shared_ != nullptr) shared_->relay_busy = true;
}

void BridgeRelay::busy_exit() {
    if (shared_ == nullptr) return;
    if (!c_service_complete()) return;
    auto pk = op_subq_pk_remove(1, OPC_QPOS_HEAD);
    if (pk) process_pkt(std::move(*pk));
    if (op_subq_empty(1).value_or(true)) {
        shared_->relay_busy = false;
    } else {
        const SimTime now = op_sim_time().value_or(SimTime{});
        (void)op_intrpt_schedule_self(now + service_time_, kRelayServiceCompletion);
    }
}

Stathandle& BridgeRelay::vlan_stat(int vid, int which) {
    for (VlanStats& v : vlan_stats_)
        if (v.vid == vid) return v.h[static_cast<std::size_t>(which)];
    VlanStats v;
    v.vid = vid;
    static constexpr std::array<std::string_view, 6> names = {
        "VLAN.Traffic Received (packets/sec)", "VLAN.Traffic Received (bits/sec)",
        "VLAN.Traffic Dropped (packets/sec)",  "VLAN.Traffic Dropped (bits/sec)",
        "VLAN.Traffic Sent (packets/sec)",     "VLAN.Traffic Sent (bits/sec)"};
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (auto h = op_stat_reg(names[i], vid, OPC_STAT_LOCAL)) {
            v.h[i] = *h;
            (void)op_stat_annotate(v.h[i], std::format("VLAN {}", vid));
        }
    }
    vlan_stats_.push_back(v);
    return vlan_stats_.back().h[static_cast<std::size_t>(which)];
}

void BridgeRelay::process_pkt(packet::Packet pk) {
    const packet::Ici* ind = pk.ici();
    if (ind == nullptr) {
        (void)op_pk_destroy(pk);
        return;
    }
    const int port_no = static_cast<int>(op_ici_attr_get_int64(*ind, "port_no").value_or(0));
    const int pvid = static_cast<int>(op_ici_attr_get_int64(*ind, "pvid").value_or(1));
    const int user_priority = static_cast<int>(op_ici_attr_get_int64(*ind, "user_priority").value_or(0));
    // A port MAC of the reference's token ring hands up the frame's PAYLOAD with the addresses in
    // its indication (tr/tr_mac_op_v2.pr.c:1208-1262), where this module's Ethernet MAC hands a
    // bridge the whole frame. The dispatch copied the indication's three values onto this record
    // either way; they are what a payload is relayed by.
    relayed_ = Addressing{};
    relayed_.whole_frame = pk.format() != nullptr && pk.format()->name() == fmt_name::kEthernetV2;
    if (!relayed_.whole_frame) {
        relayed_.src = op_ici_attr_get_int64(*ind, "src_addr").value_or(0);
        relayed_.dst = op_ici_attr_get_int64(*ind, "dest_addr").value_or(kBroadcastAddr);
        relayed_.type = op_ici_attr_get_int64(*ind, "protocol_type").value_or(0);
    }
    pk.clear_ici();

    PortInfo* in_port = shared_->port_by_number(port_no);
    if (in_port == nullptr || !in_port->active || !in_port->oper_up) {
        (void)op_pk_destroy(pk);
        return;
    }

    int vid = 0;
    const bool vlan_aware = shared_->cfg.vlan == VlanScheme::PortBased;
    if (vlan_aware) {
        vid = has_vlan_tag(pk) ? get_vlan_tag(pk).vid.value() : pvid;
        if (!in_port->member_of(vid)) {
            (void)op_stat_write(filtered_, 1.0);
            (void)op_pk_destroy(pk);
            return;
        }
        (void)op_stat_write(vlan_stat(vid, 0), 1.0);
        (void)op_stat_write(vlan_stat(vid, 1), static_cast<double>(pk.size_bits()));
    }

    const std::int64_t src = relayed_.whole_frame ? pk.get_int(eth_fd::kSrcAddr).value_or(0) : relayed_.src;
    const SimTime now = op_sim_time().value_or(SimTime{});
    const bool early = shared_->current_aging == shared_->cfg.forward_delay;
    switch (in_port->state) {
        case PortState::Disabled:
        case PortState::Blocking:
        case PortState::Listening:
            (void)op_stat_write(filtered_, 1.0);
            (void)op_pk_destroy(pk);
            return;
        case PortState::Learning:
            shared_->fdb.learn(src, vid, port_no, now, early, shared_->shared_vlan());
            (void)op_stat_write(filtered_, 1.0);
            (void)op_pk_destroy(pk);
            return;
        case PortState::Forwarding:
            shared_->fdb.learn(src, vid, port_no, now, early, shared_->shared_vlan());
            forward(std::move(pk), *in_port, vid, user_priority);
            return;
    }
}

void BridgeRelay::forward(packet::Packet pk, const PortInfo& in_port, int vid, int user_priority) {
    if (shared_->num_ports == 1) {
        (void)op_pk_destroy(pk);
        return;
    }
    const std::int64_t dst = relayed_.whole_frame ? pk.get_int(eth_fd::kDstAddr).value_or(kBroadcastAddr) : relayed_.dst;
    const SimTime now = op_sim_time().value_or(SimTime{});
    const FilteringDatabase::Entry* e =
        shared_->fdb.search(dst, vid, true, now, shared_->current_aging, shared_->cfg.forward_delay,
                            shared_->shared_vlan());
    if (e != nullptr) {
        const int out_no = e->port;
        if (out_no == in_port.port_no) {
            (void)op_pk_destroy(pk);  // destined for the same LAN
            return;
        }
        PortInfo* out = shared_->port_by_number(out_no);
        if (out == nullptr) {
            (void)op_pk_destroy(pk);
            return;
        }
        send_to_port(std::move(pk), *out, vid, user_priority);
        return;
    }
    flood(std::move(pk), in_port, vid, user_priority);
}

void BridgeRelay::flood(packet::Packet pk, const PortInfo& in_port, int vid, int user_priority) {
    // Highest port number first; copies for all but the last port, which gets the original.
    // `used_ports` holds the stream indices in ascending port-number order, so walking it
    // backwards visits the ports in the order the studied model floods them without looking any
    // port up by number (which was a linear scan per port and made flooding quadratic).
    targets_.clear();
    for (auto it = shared_->used_ports.rbegin(); it != shared_->used_ports.rend(); ++it) {
        PortInfo* out = shared_->port_by_stream(*it);
        if (out == nullptr || !out->used || out->port_no == in_port.port_no) continue;
        targets_.push_back(out);
    }
    if (targets_.empty()) {
        (void)op_pk_destroy(pk);
        return;
    }
    for (std::size_t i = 0; i + 1 < targets_.size(); ++i) {
        if (auto copy = op_pk_copy(pk)) send_to_port(std::move(*copy), *targets_[i], vid, user_priority);
    }
    send_to_port(std::move(pk), *targets_.back(), vid, user_priority);
}

void BridgeRelay::send_to_port(packet::Packet pk, PortInfo& out, int vid, int user_priority) {
    if (out.state != PortState::Forwarding) {
        (void)op_pk_destroy(pk);
        return;
    }
    if (shared_->cfg.vlan == VlanScheme::PortBased) {
        const VlanMember* m = out.vlan(vid);
        if (m == nullptr) {
            (void)op_stat_write(filtered_, 1.0);
            (void)op_stat_write(vlan_stat(vid, 2), 1.0);
            (void)op_stat_write(vlan_stat(vid, 3), static_cast<double>(pk.size_bits()));
            (void)op_pk_destroy(pk);
            return;
        }
        const bool tagged = out.type == PortType::Trunk || (out.type == PortType::Hybrid && m->send_tagged);
        if (tagged) {
            netaddr::VlanTag t;
            t.vid = netaddr::VlanId{static_cast<std::uint16_t>(vid)};
            t.pcp = static_cast<std::uint8_t>(user_priority);
            set_vlan_tag(pk, t);
        } else if (has_vlan_tag(pk)) {
            clear_vlan_tag(pk);
        }
        pad_to_minimum(pk);
        (void)op_stat_write(vlan_stat(vid, 4), 1.0);
        (void)op_stat_write(vlan_stat(vid, 5), static_cast<double>(pk.size_bits()));
    }

    const double bits = static_cast<double>(pk.size_bits());
    (void)op_stat_write(fwd_pk_, 1.0);
    (void)op_stat_write(fwd_bits_, bits);
    (void)op_stat_write(fwd_pksec_, 1.0);
    (void)op_stat_write(fwd_pksec_, 0.0);
    (void)op_stat_write(fwd_bitsec_, bits);
    (void)op_stat_write(fwd_bitsec_, 0.0);

    if (req_) {
        const bool wf = relayed_.whole_frame;
        (void)op_ici_attr_set_int64(*req_, "dest_addr", wf ? pk.get_int(eth_fd::kDstAddr).value_or(kBroadcastAddr) : relayed_.dst);
        (void)op_ici_attr_set_int64(*req_, "src_addr", wf ? pk.get_int(eth_fd::kSrcAddr).value_or(0) : relayed_.src);
        (void)op_ici_attr_set_int64(*req_, "protocol_type", wf ? pk.get_int(eth_fd::kType).value_or(0) : relayed_.type);
        (void)op_ici_install(*req_);
    }
    (void)op_pk_send_forced(std::move(pk), out.stream);
    (void)op_ici_install(std::nullopt);
}

}  // namespace netlab::ethernet
