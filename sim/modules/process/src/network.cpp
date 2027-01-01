#include <algorithm>
#include <array>
#include <atomic>
#include <limits>
#include <map>
#include <set>
#include <string_view>
#include <tuple>
#include <utility>

#include "envelope.hpp"
#include "netlab/process/json.hpp"
#include "netlab/process/module.hpp"

namespace netlab::process {
namespace {
// The one attribute name the kernel owns rather than the store; see Network::attr below.
constexpr std::string_view kObjectNameAttr = "name";
}  // namespace

Network::Network(NetworkConfig cfg) : cfg_(cfg), stream_keys_(cfg.stream_key_hash) {
    if (cfg_.partitions == 0) cfg_.partitions = 1;
    if (cfg_.threads == 0) cfg_.threads = 1;
    if (cfg_.end_lookahead < SimTime{}) cfg_.end_lookahead = SimTime{};
    // The kernel's run-ahead cap is what makes `op_sim_end` a simulation-time fact rather than a
    // race: with it, no partition can have executed an event later than end_cutoff() when the end
    // time becomes known, so the delivered set is the same for every partition count. A model that
    // lets `op_sim_end` drop nothing (end_lookahead == max) needs no cap.
    kernel::Config kc;
    kc.partitions = cfg_.partitions;
    kc.threads = cfg_.threads;
    kc.max_run_ahead = cfg_.end_lookahead;
    sim_ = std::make_unique<kernel::Simulation>(kc);
    attrs_ = std::make_shared<MapAttrStore>();
    // The top object is a fixed subnet named "top", as the reference's is. MEASURED on OPNET
    // Modeler 14.5.A (the probe ~/netlab-oracles/opnet/ema/src/NLENDmk.em.c, mode 10): object 0
    // answers OPC_OBJTYPE_SUBNET_FIX to op_id_to_type, so does the subnet a node sits in, and
    // op_topo_object_count (OPC_OBJTYPE_SUBNET_FIX) counts the top one with the rest. Until
    // finding K70 this was an object type of our own, ObjType::Network, which no kernel constant
    // names; the sources that ask (applications/gna_sup_lib.ex.c:696-716 climbs from a node until
    // the name is "top") found a parent of a type they could not match.
    objects_.push_back(Object{ObjType::SubnetFix, "top", kInvalidObjId, {}, nullptr, {}});
    for (std::uint32_t p = 0; p < cfg_.partitions; ++p) pk_ids_.emplace_back(static_cast<std::uint16_t>(p + 1));
}

Network::~Network() = default;

bool Network::note_foreign_read(ObjId obj) {
    std::lock_guard lk(attr_cross_mu_);
    if (attr_runtime_written_.contains(obj)) return false;
    attr_foreign_read_.insert(obj);
    return true;
}
bool Network::note_shared_state_use(std::string_view name, kernel::PartitionId partition, bool write) {
    std::lock_guard lk(attr_cross_mu_);
    auto it = shared_state_use_.find(name);
    if (it == shared_state_use_.end()) it = shared_state_use_.emplace(std::string(name), SharedUse{}).first;
    it->second.partitions.insert(partition);
    it->second.written = it->second.written || write;
    return !(it->second.written && it->second.partitions.size() > 1);
}
bool Network::note_runtime_write(ObjId obj) {
    std::lock_guard lk(attr_cross_mu_);
    if (attr_foreign_read_.contains(obj)) return false;
    attr_runtime_written_.insert(obj);
    return true;
}

namespace {
struct LifeHooks {
    std::array<std::pair<Network::LifeHook, Network::LifeHook>, 8> hooks{};
    std::atomic<std::size_t> count{0};
};
// Function-local, so an observer registering from another translation unit's static initialiser
// finds it constructed.
LifeHooks& life_hooks() {
    static LifeHooks h;
    return h;
}
}  // namespace

void Network::observe_lifetimes(LifeHook created, LifeHook destroyed) {
    LifeHooks& h = life_hooks();
    const std::size_t i = h.count.load();
    if (i >= h.hooks.size()) return;
    h.hooks[i] = {created, destroyed};
    h.count.store(i + 1);
}

Network::Life::Life(const Network* n) : net(n) {
    LifeHooks& h = life_hooks();
    for (std::size_t i = 0; i < h.count.load(); ++i)
        if (h.hooks[i].first) h.hooks[i].first(net);
}

Network::Life::~Life() {
    LifeHooks& h = life_hooks();
    for (std::size_t i = h.count.load(); i-- > 0;)
        if (h.hooks[i].second) h.hooks[i].second(net);
}

ObjId Network::new_object(ObjType t, std::string name, ObjId parent) {
    const auto id = static_cast<ObjId>(objects_.size());
    objects_.push_back(Object{t, std::move(name), parent, {}, nullptr, {}});
    if (parent != kInvalidObjId && parent < id) objects_[parent].children.push_back(id);
    return id;
}

// ---- topology ---------------------------------------------------------------------------------

KpResult<ObjId> Network::add_node(std::string name, kernel::PartitionId partition) {
    if (started_) return kp_fail(KpError::Running);
    if (partition >= cfg_.partitions) return kp_fail(KpError::InvalidArgument);
    if (name.empty() || find_child(0, ObjType::Node, name)) return kp_fail(KpError::Duplicate);
    // The node's random stream key is its name's, claimed before the node exists: two names of
    // one key would share a stream, so the second is refused here, loudly and by both names.
    const auto key = stream_keys_.claim(name);
    if (!key) {
        report(RunError{RunError::Kind::Kp, kInvalidObjId, "add_node '" + name + "': " + key.error(), SimTime{}});
        return kp_fail(KpError::Duplicate);
    }
    const ObjId id = new_object(ObjType::Node, std::move(name), 0);
    node_part_[id] = partition;
    node_key_[id] = *key;
    return id;
}

KpResult<ObjId> Network::add_module(ObjId node, std::string name, ModuleKind kind, ModuleAttrs attrs) {
    if (started_) return kp_fail(KpError::Running);
    if (!valid(node) || objects_[node].type != ObjType::Node) return kp_fail(KpError::InvalidObject);
    if (name.empty()) return kp_fail(KpError::InvalidArgument);
    for (ObjType t : {ObjType::Processor, ObjType::Queue, ObjType::PtTx, ObjType::PtRx, ObjType::BusTx, ObjType::BusRx,
                      ObjType::RaTx, ObjType::RaRx})
        if (find_child(node, t, name)) return kp_fail(KpError::Duplicate);
    const bool transceiver = kind == ModuleKind::PtTx || kind == ModuleKind::PtRx || kind == ModuleKind::BuTx ||
                             kind == ModuleKind::BuRx || kind == ModuleKind::RaTx || kind == ModuleKind::RaRx;
    if (transceiver && attrs.channels == 0) return kp_fail(KpError::InvalidArgument);
    const ProcessFactory* f = models_.find(attrs.process_model);
    if (!f) return kp_fail(KpError::NotFound);
    InterruptSettings intr;
    if (attrs.intrpts) {
        intr = *attrs.intrpts;
    } else {
        std::unique_ptr<Process> probe = (*f)();
        if (!probe) return kp_fail(KpError::InvalidArgument);
        intr = probe->fsm().intrpts;
    }
    const kernel::PartitionId part = partition_of_node(node);
    ObjType otype = ObjType::Processor;
    if (kind == ModuleKind::Queue) otype = ObjType::Queue;
    if (kind == ModuleKind::PtTx) otype = ObjType::PtTx;
    if (kind == ModuleKind::PtRx) otype = ObjType::PtRx;
    if (kind == ModuleKind::BuTx) otype = ObjType::BusTx;
    if (kind == ModuleKind::BuRx) otype = ObjType::BusRx;
    if (kind == ModuleKind::RaTx) otype = ObjType::RaTx;
    if (kind == ModuleKind::RaRx) otype = ObjType::RaRx;
    // The module's random stream key is its full name's (`node.module`), claimed before the
    // module exists; a name that collides with another's key is refused by both names.
    const std::string full = hname(node) + "." + name;
    const auto key = stream_keys_.claim(full);
    if (!key) {
        report(RunError{RunError::Kind::Kp, node, "add_module '" + full + "': " + key.error(), SimTime{}});
        return kp_fail(KpError::Duplicate);
    }
    const ObjId id = new_object(otype, std::move(name), node);
    auto mod = std::make_unique<ProcessorModule>(*this, id, node, kind, attrs, intr);
    ProcessorModule* raw = mod.get();
    auto kid = sim_->add_module(part, [raw](kernel::Context& c, const kernel::Message& m) { raw->handle(c, m); });
    if (!kid) return kp_fail(KpError::Kernel);
    mod->kid_ = *kid;
    mod->part_ = part;
    mod->hname_ = hname(id);
    mod->stream_key_ = *key;
    if (kind == ModuleKind::Queue) {
        for (std::uint32_t i = 0; i < attrs.subqueues; ++i) {
            new_object(ObjType::Subqueue, "subq_" + std::to_string(i), id);
            mod->subq_.emplace_back(attrs.pk_capacity, attrs.bit_capacity, SimTime{});
        }
    }
    attrs_->set(id, "process model", AttrValue{attrs.process_model});
    {  // the model's attribute defaults, unless the caller set them already
        std::unique_ptr<Process> probe = (*f)();
        if (probe)
            for (const AttrDef& a : probe->fsm().attributes)
                if (!attrs_->exists(id, a.name)) attrs_->set(id, a.name, a.default_value);
    }
    attrs_->set(id, "begsim intrpt", AttrValue{static_cast<std::int64_t>(intr.begsim ? 1 : 0)});
    attrs_->set(id, "endsim intrpt", AttrValue{static_cast<std::int64_t>(intr.endsim ? 1 : 0)});
    attrs_->set(id, "failure intrpts", AttrValue{std::string(to_string(intr.failure))});
    attrs_->set(id, "recovery intrpts", AttrValue{std::string(to_string(intr.recovery))});
    attrs_->set(id, "intrpt interval",
                AttrValue{intr.interval > SimTime{} ? intr.interval.seconds() : kDisabledDouble});
    attrs_->set(id, "priority", AttrValue{static_cast<std::int64_t>(intr.priority)});
    attrs_->set(id, "super priority", AttrValue{static_cast<std::int64_t>(intr.super_priority ? 1 : 0)});
    if (transceiver) add_channels(id, kind, attrs.channels);
    mod_index_[id] = mods_.size();
    mods_.push_back(std::move(mod));
    if (auto r = raw->init_root(); !r) return kp_fail(r.error());
    return id;
}

// The reference's shape, read off its own walk in utilities/oms/oms_pipeline.ex.c:180-182
// (channel -> op_topo_parent -> the compound -> op_topo_parent -> the transmitter) and off the nine
// `op_topo_child (<compound>, OPC_OBJTYPE_PTTXCH, i)` call sites, every one of which reaches the
// compound through `op_ima_obj_attr_get (tx, "channel", &comp)`. A bus transmitter is walked the
// same way: ethcoax/eth_mac_v2.pr.m as op_mko generates it, :768-776 (`channel`, then
// `op_topo_child (comp, OPC_OBJTYPE_BUTXCH, 0)`).
void Network::add_channels(ObjId id, ModuleKind kind, std::uint32_t channels) {
    const ObjId comp = new_object(ObjType::Generic, "channel", id);
    attrs_->set(id, "channel", AttrValue{comp});
    attrs_->set(id, "channel count", AttrValue{static_cast<std::int64_t>(channels)});
    ObjType ch = ObjType::PtRxCh;
    if (kind == ModuleKind::PtTx) ch = ObjType::PtTxCh;
    if (kind == ModuleKind::BuTx) ch = ObjType::BusTxCh;
    if (kind == ModuleKind::BuRx) ch = ObjType::BusRxCh;
    if (kind == ModuleKind::RaTx) ch = ObjType::RaTxCh;
    if (kind == ModuleKind::RaRx) ch = ObjType::RaRxCh;
    for (std::uint32_t i = 0; i < channels; ++i) new_object(ch, "channel_" + std::to_string(i), comp);
    // `data rate` is the CHANNEL's attribute in the reference and the module's in this product's
    // own transceiver models, which read channel 0's rate off themselves. One value under both
    // names, kept in step by set_attr.
    if (auto v = attrs_->get(id, "data rate")) attrs_->set(objects_[comp].children.front(), "data rate", *v);
}

KpStatus Network::make_bus_transceiver(ObjId id, ModuleKind kind, std::uint32_t channels) {
    if (started_) return kp_fail(KpError::Running);
    ProcessorModule* m = module(id);
    if (!m || objects_[id].type != ObjType::Processor) return kp_fail(KpError::InvalidObject);
    if ((kind != ModuleKind::BuTx && kind != ModuleKind::BuRx) || channels == 0) return kp_fail(KpError::InvalidArgument);
    objects_[id].type = kind == ModuleKind::BuTx ? ObjType::BusTx : ObjType::BusRx;
    m->kind_ = kind;
    m->attrs_.channels = channels;
    add_channels(id, kind, channels);
    return {};
}

KpStatus Network::make_radio_transceiver(ObjId id, ModuleKind kind, std::uint32_t channels) {
    if (started_) return kp_fail(KpError::Running);
    ProcessorModule* m = module(id);
    if (!m || objects_[id].type != ObjType::Processor) return kp_fail(KpError::InvalidObject);
    if ((kind != ModuleKind::RaTx && kind != ModuleKind::RaRx) || channels == 0) return kp_fail(KpError::InvalidArgument);
    objects_[id].type = kind == ModuleKind::RaTx ? ObjType::RaTx : ObjType::RaRx;
    m->kind_ = kind;
    m->attrs_.channels = channels;
    add_channels(id, kind, channels);
    return {};
}

void Network::on_attr_set(AttrListener l) {
    if (l) attr_listeners_.push_back(std::move(l));
}

void Network::before_start(StartHook hook) {
    if (hook) start_hooks_.push_back(std::move(hook));
}

std::optional<std::pair<ObjId, int>> Network::command(ObjId obj, std::string_view command) const {
    if (!valid(obj)) return std::nullopt;
    // A channel's transceiver is two parents up: the channel, the `channel` compound, the module.
    ObjId owner = obj;
    for (int up = 0; up < 2 && module(owner) == nullptr && valid(objects_[owner].parent); ++up)
        owner = objects_[owner].parent;
    const ProcessorModule* m = module(owner);
    if (!m || !matches(objects_[owner].type, ObjType::MetaXmit)) return std::nullopt;
    const Process* p = m->process(m->root());
    if (!p) return std::nullopt;
    for (const auto& [name, code] : p->fsm().commands)
        if (name == command) return std::pair{owner, code};
    return std::nullopt;
}

KpResult<ObjId> Network::add_bus(std::string name, BusAttrs attrs) {
    if (started_) return kp_fail(KpError::Running);
    if (name.empty()) return kp_fail(KpError::InvalidArgument);
    if (find_child(0, ObjType::LinkBus, name)) return kp_fail(KpError::Duplicate);
    BusRec rec;
    if (attrs.medium != kInvalidObjId) {
        const ProcessorModule* m = module(attrs.medium);
        if (!m) return kp_fail(KpError::InvalidObject);
        for (const auto& [id, b] : buses_)
            if (b.medium == attrs.medium) return kp_fail(KpError::Duplicate);
        rec.medium = attrs.medium;
        rec.partition = m->part_;
    }
    const ObjId id = new_object(ObjType::LinkBus, std::move(name), 0);
    if (attrs.data_rate > 0) attrs_->set(id, "data rate", AttrValue{attrs.data_rate});
    attrs_->set(id, "condition", AttrValue{static_cast<std::int64_t>(attrs.condition ? 1 : 0)});
    if (!attrs.packet_formats.empty()) attrs_->set(id, "packet formats", AttrValue{attrs.packet_formats});
    buses_[id] = std::move(rec);
    return id;
}

KpResult<ObjId> Network::add_tap(std::string name, ObjId bus_id, TapEnds e) {
    if (started_) return kp_fail(KpError::Running);
    auto b = buses_.find(bus_id);
    if (name.empty() || b == buses_.end()) return kp_fail(KpError::InvalidObject);
    const auto is = [this](ObjId o, ObjType t) { return valid(o) && objects_[o].type == t; };
    if (e.tx == kInvalidObjId && e.rx == kInvalidObjId) return kp_fail(KpError::InvalidArgument);
    if (e.tx != kInvalidObjId && !is(e.tx, ObjType::BusTx)) return kp_fail(KpError::InvalidObject);
    if (e.rx != kInvalidObjId && !is(e.rx, ObjType::BusRx)) return kp_fail(KpError::InvalidObject);
    const ObjId node = objects_[e.tx != kInvalidObjId ? e.tx : e.rx].parent;
    if (e.tx != kInvalidObjId && e.rx != kInvalidObjId && objects_[e.rx].parent != node)
        return kp_fail(KpError::InvalidArgument);
    for (ObjId o : {e.tx, e.rx})
        if (o != kInvalidObjId && tap_of_.contains(o)) return kp_fail(KpError::Duplicate);
    if (find_child(0, ObjType::LinkTap, name)) return kp_fail(KpError::Duplicate);
    // One partition for a bus and everything on it: the first tap (or the medium) fixes it.
    const kernel::PartitionId part = partition_of_node(node);
    if (b->second.partition && *b->second.partition != part) return kp_fail(KpError::CrossPartition);
    b->second.partition = part;
    const ObjId id = new_object(ObjType::LinkTap, std::move(name), 0);
    for (ObjId o : {e.tx, e.rx})
        if (o != kInvalidObjId) tap_of_[o] = id;
    taps_[id] = TapRec{bus_id, e, node};
    b->second.taps.push_back(id);
    return id;
}

// A demand (sim/docs/process.md 8.1d). Topology only: no module, no partition, no kernel object;
// what the reference's sources do with one is read its attributes and walk to its two nodes.
KpResult<ObjId> Network::add_demand(std::string name, ObjType kind, ObjId src, ObjId dst, DemandAttrs attrs) {
    if (started_) return kp_fail(KpError::Running);
    if (kind != ObjType::DemandConn && kind != ObjType::DemandFlow) return kp_fail(KpError::InvalidArgument);
    if (name.empty()) return kp_fail(KpError::InvalidArgument);
    const auto is_node = [this](ObjId o) { return valid(o) && matches(objects_[o].type, ObjType::MetaNode); };
    if (!is_node(src) || !is_node(dst)) return kp_fail(KpError::InvalidObject);
    if (src == dst) return kp_fail(KpError::InvalidArgument);
    if (find_child(0, kind, name)) return kp_fail(KpError::Duplicate);
    const ObjId id = new_object(kind, std::move(name), 0);
    if (!attrs.technology.empty()) attrs_->set(id, "technology", AttrValue{std::move(attrs.technology)});
    for (auto& [n, v] : attrs.attrs) attrs_->set(id, n, std::move(v));
    demands_[id] = DemandRec{src, dst};
    return id;
}

KpStatus Network::connect_kernel(ProcessorModule& a, ProcessorModule& b, SimTime delay) {
    const auto key = std::pair<kernel::ModuleId, kernel::ModuleId>{a.kid_, b.kid_};
    SimTime la = delay;
    if (auto it = lookahead_.find(key); it != lookahead_.end()) la = std::min(it->second, delay);
    if (a.part_ != b.part_ && la <= SimTime{}) return kp_fail(KpError::CrossPartition);
    auto r = sim_->connect(a.kid_, b.kid_, la);
    if (!r) return kp_fail(KpError::Kernel);
    lookahead_[key] = la;
    return {};
}

KpResult<ObjId> Network::add_stream(ObjId from, ObjId to, StreamAttrs attrs) {
    if (started_) return kp_fail(KpError::Running);
    ProcessorModule* a = module(from);
    ProcessorModule* b = module(to);
    if (!a || !b) return kp_fail(KpError::InvalidObject);
    if (attrs.delay < SimTime{} || attrs.src_index < 0 || attrs.dest_index < 0) return kp_fail(KpError::InvalidArgument);
    const bool cross = a->part_ != b->part_;
    if (cross && (attrs.delay <= SimTime{} || attrs.method == IntrptMethod::Forced)) return kp_fail(KpError::CrossPartition);
    if (static_cast<std::size_t>(attrs.src_index) < a->out_.size() &&
        a->out_[static_cast<std::size_t>(attrs.src_index)].stream != kInvalidObjId)
        return kp_fail(KpError::Duplicate);
    if (static_cast<std::size_t>(attrs.dest_index) < b->in_.size() &&
        b->in_[static_cast<std::size_t>(attrs.dest_index)].stream != kInvalidObjId)
        return kp_fail(KpError::Duplicate);
    const ObjId parent = a->node_ == b->node_ ? a->node_ : ObjId{0};
    const ObjId id = new_object(ObjType::Stream, "strm_" + std::to_string(objects_.size()), parent);
    if (auto r = a->add_out_stream(attrs.src_index, id, to, attrs.dest_index, attrs.delay, attrs.method); !r)
        return kp_fail(r.error());
    if (auto r = b->add_in_stream(attrs.dest_index, id, from, attrs.src_index); !r) return kp_fail(r.error());
    streams_[id] = StreamRec{from, to, attrs};
    attrs_->set(id, "src stream", AttrValue{static_cast<std::int64_t>(attrs.src_index)});
    attrs_->set(id, "dest stream", AttrValue{static_cast<std::int64_t>(attrs.dest_index)});
    attrs_->set(id, "delay", AttrValue{attrs.delay.seconds()});
    attrs_->set(id, "interrupt method",
                AttrValue{std::string(attrs.method == IntrptMethod::Forced ? "forced" : "scheduled")});
    if (auto r = connect_kernel(*a, *b, attrs.delay); !r) return kp_fail(r.error());
    return id;
}

KpResult<ObjId> Network::add_statwire(ObjId from, ObjId to, StatwireAttrs attrs) {
    if (started_) return kp_fail(KpError::Running);
    ProcessorModule* a = module(from);
    ProcessorModule* b = module(to);
    if (!a || !b) return kp_fail(KpError::InvalidObject);
    if (attrs.delay < SimTime{} || attrs.dest_index < 0 || attrs.src_stat.empty()) return kp_fail(KpError::InvalidArgument);
    const bool cross = a->part_ != b->part_;
    if (cross && (attrs.delay <= SimTime{} || attrs.method == IntrptMethod::Forced)) return kp_fail(KpError::CrossPartition);
    if (static_cast<std::size_t>(attrs.dest_index) < b->instat_.size() &&
        b->instat_[static_cast<std::size_t>(attrs.dest_index)].wire != kInvalidObjId)
        return kp_fail(KpError::Duplicate);
    const ObjId parent = a->node_ == b->node_ ? a->node_ : ObjId{0};
    const ObjId id = new_object(ObjType::Statwire, "stat_" + std::to_string(objects_.size()), parent);
    if (auto r = a->add_out_statwire(id, attrs.src_stat, to, attrs.dest_index, attrs.delay, attrs.method, attrs.triggers,
                                    attrs.src_index);
        !r)
        return kp_fail(r.error());
    if (auto r = b->add_in_statwire(attrs.dest_index, id, from); !r) return kp_fail(r.error());
    wires_[id] = WireRec{from, to, attrs};
    const auto toggle = [](bool on) { return AttrValue{std::string(on ? "enabled" : "disabled")}; };
    attrs_->set(id, "src stat", AttrValue{attrs.src_stat});
    attrs_->set(id, "dest stat", AttrValue{"instat [" + std::to_string(attrs.dest_index) + "]"});
    attrs_->set(id, "delay", AttrValue{attrs.delay.seconds()});
    attrs_->set(id, "interrupt method",
                AttrValue{std::string(attrs.method == IntrptMethod::Forced ? "forced" : "scheduled")});
    attrs_->set(id, "rising edge trigger", toggle(attrs.triggers.rising));
    attrs_->set(id, "falling edge trigger", toggle(attrs.triggers.falling));
    attrs_->set(id, "repeated value trigger", toggle(attrs.triggers.repeated));
    attrs_->set(id, "zero crossing trigger", toggle(attrs.triggers.zero_crossing));
    attrs_->set(id, "low threshold trigger", AttrValue{attrs.triggers.low});
    attrs_->set(id, "high threshold trigger", AttrValue{attrs.triggers.high});
    if (auto r = connect_kernel(*a, *b, attrs.delay); !r) return kp_fail(r.error());
    return id;
}

KpResult<ObjId> Network::add_compound(ObjId owner, std::string name) {
    if (started_) return kp_fail(KpError::Running);
    if (!valid(owner) || name.empty()) return kp_fail(KpError::InvalidObject);
    const ObjId id = new_object(ObjType::Generic, name, owner);
    attrs_->set(owner, name, AttrValue{id});
    return id;
}

KpResult<ObjId> Network::add_link(std::string name, LinkEnds e, LinkAttrs attrs) {
    if (started_) return kp_fail(KpError::Running);
    if (name.empty() || attrs.channel_count == 0 || attrs.delay < SimTime{}) return kp_fail(KpError::InvalidArgument);
    const auto is = [this](ObjId o, ObjType t) { return valid(o) && objects_[o].type == t; };
    const bool duplex = e.rx_a != kInvalidObjId || e.tx_b != kInvalidObjId;
    if (!is(e.tx_a, ObjType::PtTx) || !is(e.rx_b, ObjType::PtRx)) return kp_fail(KpError::InvalidObject);
    if (duplex && (!is(e.rx_a, ObjType::PtRx) || !is(e.tx_b, ObjType::PtTx))) return kp_fail(KpError::InvalidObject);
    LinkRec rec;
    rec.ends = e;
    rec.duplex = duplex;
    rec.node_a = objects_[e.tx_a].parent;
    rec.node_b = objects_[e.rx_b].parent;
    if (duplex && (objects_[e.rx_a].parent != rec.node_a || objects_[e.tx_b].parent != rec.node_b))
        return kp_fail(KpError::InvalidArgument);
    for (ObjId o : {e.tx_a, e.rx_a, e.tx_b, e.rx_b})
        if (o != kInvalidObjId && link_of_.contains(o)) return kp_fail(KpError::Duplicate);
    for (ObjType t : {ObjType::LinkSimplex, ObjType::LinkDuplex})
        if (find_child(0, t, name)) return kp_fail(KpError::Duplicate);
    if (attrs.carry) {
        // Checked before anything is created, so a refused link leaves no object behind.
        const auto can = [this, &attrs](ObjId tx, ObjId rx) -> KpStatus {
            const ProcessorModule* a = module(tx);
            const ProcessorModule* b = module(rx);
            if (!a || !b) return kp_fail(KpError::InvalidObject);
            if (a->part_ != b->part_ && attrs.delay <= SimTime{}) return kp_fail(KpError::CrossPartition);
            for (std::uint32_t i = 0; i < std::min(a->attrs_.channels, b->attrs_.channels); ++i) {
                if (i < a->out_.size() && a->out_[i].stream != kInvalidObjId) return kp_fail(KpError::Duplicate);
                if (i < b->in_.size() && b->in_[i].stream != kInvalidObjId) return kp_fail(KpError::Duplicate);
            }
            return {};
        };
        if (auto r = can(e.tx_a, e.rx_b); !r) return kp_fail(r.error());
        if (duplex)
            if (auto r = can(e.tx_b, e.rx_a); !r) return kp_fail(r.error());
    }
    const ObjId id = new_object(duplex ? ObjType::LinkDuplex : ObjType::LinkSimplex, std::move(name), 0);
    for (ObjId o : {e.tx_a, e.rx_a, e.tx_b, e.rx_b})
        if (o != kInvalidObjId) link_of_[o] = id;
    // The built-in attributes the reference's models read off a link, most-read first (the count
    // is in sim/docs/process.md): `name` is answered by Network::attr for every object.
    const auto end_name = [this](ObjId o) { return AttrValue{hname(o)}; };
    if (attrs.data_rate > 0) attrs_->set(id, "data rate", AttrValue{attrs.data_rate});
    // A transceiver whose rate nobody stated takes the link's. 9735 of the device library's 9987
    // transceiver modules state none (model/src/device_instance.cpp), and the reference's models
    // read the rate off the transmitter's CHANNEL, not off the link (tr/tr_mac_op_v2.pr.c:2721),
    // so without this a 16 Mbit/s token-ring link between two library devices ran at whatever the
    // transceiver's process model defaults to. "Stated" means Network::set_attr was called for it;
    // the process model's declared default (add_module) is not a statement. That an unstated
    // channel rate follows the link is MEASURED on the reference twice: the validated case
    // ptp-link-throughput-delay leaves both channels unspecified and runs at the link's rate, and
    // NLTRmk.em.c mode 3 (2026-12-22) joins two tr_station_adv, whose channels the node model
    // leaves unspecified, by a 16 Mbit/s link and measures 1168 bits in 73 us. A rate that was
    // stated is left alone, matching the link's or not -- that half is not measured.
    // A transceiver of several channels takes the link's rate on each of them (channel 0 is the
    // module's own `data rate`, kept in step by apply_channel_attr); a channel whose rate the
    // device stated keeps it.
    if (attrs.data_rate > 0)
        for (ObjId o : {e.tx_a, e.rx_a, e.tx_b, e.rx_b})
            if (o != kInvalidObjId && !rate_stated_.contains(o)) {
                attrs_->set(o, "data rate", AttrValue{attrs.data_rate});
                apply_channel_attr(o, "data rate", AttrValue{attrs.data_rate});
                if (auto comp = attrs_->get(o, "channel"); comp && comp->index() == 3) {
                    const auto& ch = objects_[std::get<3>(*comp)].children;
                    for (std::size_t i = 1; i < ch.size(); ++i)
                        if (!rate_stated_.contains(ch[i])) attrs_->set(ch[i], "data rate", AttrValue{attrs.data_rate});
                }
            }
    attrs_->set(id, "condition", AttrValue{static_cast<std::int64_t>(attrs.condition ? 1 : 0)});
    attrs_->set(id, "delay", AttrValue{attrs.delay.seconds()});
    attrs_->set(id, "channel count", AttrValue{static_cast<std::int64_t>(attrs.channel_count)});
    attrs_->set(id, "ber", AttrValue{attrs.ber});
    if (!attrs.packet_formats.empty()) attrs_->set(id, "packet formats", AttrValue{attrs.packet_formats});
    // `<node>.<module>`, which is what atm/ams_atm_signaling.pr.c:412-415 searches for "pt_" in.
    attrs_->set(id, "transmitter a", end_name(e.tx_a));
    attrs_->set(id, "receiver b", end_name(e.rx_b));
    if (duplex) {
        attrs_->set(id, "receiver a", end_name(e.rx_a));
        attrs_->set(id, "transmitter b", end_name(e.tx_b));
    }
    if (attrs.carry) {
        // One carrier per channel the two ends share: the transmitter's channel i, its output
        // stream i, reaches the receiver's channel i, its input stream i. A one-channel end gives
        // the one carrier on stream 0 this has always made. Channel i of a multi-channel end with
        // no counterpart at the far end has no carrier, so what is sent on it is refused.
        const auto carry = [this, id, &attrs](ObjId tx, ObjId rx) -> KpResult<ObjId> {
            ProcessorModule* a = module(tx);
            ProcessorModule* b = module(rx);
            ObjId first = kInvalidObjId;
            const std::uint32_t n = std::min(a->attrs_.channels, b->attrs_.channels);
            for (std::uint32_t i = 0; i < n; ++i) {
                const int k = static_cast<int>(i);
                const ObjId s = new_object(ObjType::Stream, "strm_" + std::to_string(objects_.size()), id);
                const StreamAttrs sa{k, k, attrs.delay, IntrptMethod::Scheduled};
                if (auto r = a->add_out_stream(k, s, rx, k, sa.delay, sa.method); !r) return kp_fail(r.error());
                a->out_[i].link = id;
                if (auto r = b->add_in_stream(k, s, tx, k); !r) return kp_fail(r.error());
                streams_[s] = StreamRec{tx, rx, sa};
                attrs_->set(s, "src stream", AttrValue{std::int64_t{k}});
                attrs_->set(s, "dest stream", AttrValue{std::int64_t{k}});
                attrs_->set(s, "delay", AttrValue{sa.delay.seconds()});
                attrs_->set(s, "interrupt method", AttrValue{std::string("scheduled")});
                if (i == 0) {
                    if (auto r = connect_kernel(*a, *b, sa.delay); !r) return kp_fail(r.error());
                    first = s;
                }
            }
            return first;
        };
        auto ab = carry(e.tx_a, e.rx_b);
        if (!ab) return kp_fail(ab.error());
        rec.carrier_ab = *ab;
        if (duplex) {
            auto ba = carry(e.tx_b, e.rx_a);
            if (!ba) return kp_fail(ba.error());
            rec.carrier_ba = *ba;
        }
    }
    rec.up_at_start = attrs.condition;
    links_[id] = rec;
    if (!attrs.condition) mark_link_may_fail(id);  // created disabled: it carries nothing until recovered
    return id;
}

KpResult<ObjId> Network::add_row(ObjId compound) {
    if (started_) return kp_fail(KpError::Running);
    if (!valid(compound) || objects_[compound].type != ObjType::Generic) return kp_fail(KpError::InvalidObject);
    const auto n = objects_[compound].children.size();
    return new_object(ObjType::Generic, "row_" + std::to_string(n), compound);
}

// ---- attributes ------------------------------------------------------------------------------

void Network::set_attr(ObjId obj, std::string_view name, AttrValue v) {
    attrs_->set(obj, name, v);
    if (!valid(obj)) return;
    if (name == "data rate") rate_stated_.insert(obj);  // see add_link
    if (objects_[obj].type == ObjType::Statwire) apply_statwire_attr(obj, name, v);
    if (objects_[obj].type == ObjType::Stream) apply_stream_attr(obj, name, v);
    apply_channel_attr(obj, name, v);
    for (const auto& l : attr_listeners_) l(obj, name, v);
}

// `data rate` of a point transceiver and of its channel 0 are one value (see add_module).
void Network::apply_channel_attr(ObjId obj, std::string_view name, const AttrValue& v) {
    if (name != "data rate") return;
    const ObjType t = objects_[obj].type;
    if (t == ObjType::PtTx || t == ObjType::PtRx || t == ObjType::BusTx || t == ObjType::BusRx || t == ObjType::RaTx ||
        t == ObjType::RaRx) {
        if (auto comp = attrs_->get(obj, "channel"); comp && comp->index() == 3) {
            const auto& ch = objects_[std::get<3>(*comp)].children;
            if (!ch.empty()) attrs_->set(ch.front(), name, v);
        }
    } else if (t == ObjType::PtTxCh || t == ObjType::PtRxCh || t == ObjType::BusTxCh || t == ObjType::BusRxCh ||
               t == ObjType::RaTxCh || t == ObjType::RaRxCh) {
        const ObjId comp = objects_[obj].parent;
        if (valid(comp) && !objects_[comp].children.empty() && objects_[comp].children.front() == obj)
            attrs_->set(objects_[comp].parent, name, v);
    }
}

// Statistic-wire attributes a model may read or rewrite at run time (the WLAN and Ethernet MAC
// models do both). The wire object holds them; this keeps the owning module's copy in step.
void Network::apply_statwire_attr(ObjId wire, std::string_view name, const AttrValue& v) {
    auto it = wires_.find(wire);
    if (it == wires_.end()) return;
    ProcessorModule* src = module(it->second.from);
    if (!src) return;
    for (auto& w : src->wires_out_) {
        if (w.wire != wire) continue;
        StatwireTriggers& t = w.trig;
        if (name == "rising edge trigger") {
            if (auto b = attr_as_toggle(v)) t.rising = *b;
        } else if (name == "falling edge trigger") {
            if (auto b = attr_as_toggle(v)) t.falling = *b;
        } else if (name == "repeated value trigger") {
            if (auto b = attr_as_toggle(v)) t.repeated = *b;
        } else if (name == "zero crossing trigger") {
            if (auto b = attr_as_toggle(v)) t.zero_crossing = *b;
        } else if (name == "low threshold trigger") {
            if (auto d = attr_as_double(v)) t.low = *d;
        } else if (name == "high threshold trigger") {
            if (auto d = attr_as_double(v)) t.high = *d;
        } else if (name == "delay") {
            if (auto d = attr_as_double(v); d && *d >= 0) w.delay = SimTime::from_seconds(*d);
        } else if (name == "interrupt method") {
            if (auto str = attr_as_string(v))
                w.method = *str == "forced" ? IntrptMethod::Forced : IntrptMethod::Scheduled;
        }
        it->second.attrs.triggers = w.trig;
        it->second.attrs.delay = w.delay;
        it->second.attrs.method = w.method;
    }
}

void Network::apply_stream_attr(ObjId stream_id, std::string_view name, const AttrValue& v) {
    auto it = streams_.find(stream_id);
    if (it == streams_.end()) return;
    ProcessorModule* src = module(it->second.from);
    if (!src) return;
    for (auto& o : src->out_) {
        if (o.stream != stream_id) continue;
        if (name == "delay") {
            if (auto d = attr_as_double(v); d && *d >= 0) o.delay = SimTime::from_seconds(*d);
        } else if (name == "interrupt method") {
            if (auto str = attr_as_string(v))
                o.method = *str == "forced" ? IntrptMethod::Forced : IntrptMethod::Scheduled;
        }
        it->second.attrs.delay = o.delay;
        it->second.attrs.method = o.method;
    }
}
// `name` is every object's own name, not something a caller stored. The reference answers it for
// every object there is, and the corpus reads it more than any other attribute: 177 of the
// single-line `op_ima_obj_attr_get (<obj>, "<attr>", ...)` call sites in the 555 reference sources
// name it, against 56 for the next (`process model`), across 65 files -- among them `tpal_v3.pr.c`,
// `tcp_manager_v3.pr.c` and `ip_arp_v4.pr.c`, which are the first, fifth and eighth entries of the
// device library's ranked-missing list (214, 203 and 173 devices). Every other intrinsic attribute
// of an object is written into the store when the object is created -- `process model`,
// `begsim intrpt`, `src stream`, `delay` and the rest, all in add_module/add_stream/add_statwire
// above -- and `name` alone was not, so `op_ima_obj_attr_get (node, "name", buf)` answered
// KpError::NotFound for all 177.
//
// It is answered HERE rather than written into the store at creation so that this and the object's
// actual name cannot disagree: the name is the object's identity (find_child, hname and the
// statistic owners are all built from it), and a stored copy is a second truth. Measured, both
// directions: no process model in this tree declares an attribute called `name` and nothing in the
// tree sets one, and the reference corpus sets it nowhere either -- 0 `op_ima_obj_attr_set*(...,
// "name", ...)` call sites in all 555 sources -- so nothing is shadowed and nothing is dropped.
// A rename at simulation time has no analogue here and the reference does not perform one.
std::optional<AttrValue> Network::attr(ObjId obj, std::string_view name) const {
    if (name == kObjectNameAttr && valid(obj)) return AttrValue{objects_[obj].name};
    return attrs_->get(obj, name);
}
bool Network::attr_exists(ObjId obj, std::string_view name) const {
    if (name == kObjectNameAttr && valid(obj)) return true;
    return attrs_->exists(obj, name);
}
std::optional<double> Network::attr_symbol(ObjId obj, std::string_view name, std::string_view text) const {
    const ProcessorModule* m = module(obj);
    if (!m) return std::nullopt;
    const Process* p = m->process(m->root());
    if (!p) return std::nullopt;
    for (const AttrDef& a : p->fsm().attributes) {
        if (a.name != name) continue;
        for (const auto& [sym, value] : a.symbols)
            if (sym == text) return value;
        return std::nullopt;
    }
    return std::nullopt;
}

void Network::set_sim_attr(std::string_view name, AttrValue v) { sim_attrs_[std::string(name)] = std::move(v); }
std::optional<AttrValue> Network::sim_attr(std::string_view name) const {
    auto it = sim_attrs_.find(name);
    if (it == sim_attrs_.end()) return std::nullopt;
    return it->second;
}

// ---- external posts ---------------------------------------------------------------------------

KpStatus Network::post_type(ProcessorModule& m, SimTime at, IntrptType t, int code, ObjId source, kernel::Priority prio) {
    auto env = std::make_shared<ProcessorModule::Envelope>();
    env->type = t;
    env->code = code;
    env->source = source;
    kernel::Message msg;
    msg.kind = static_cast<std::uint32_t>(t);
    msg.a = static_cast<std::uint64_t>(static_cast<std::uint32_t>(code));
    msg.payload = std::move(env);
    auto r = sim_->post(m.kid_, at, std::move(msg), prio);
    if (!r) return kp_fail(KpError::Kernel);
    return {};
}

// `local only` modules hear about their own node/module, `network wide` modules about every
// failing object; op_intrpt_source() is the node of the failing object.
KpStatus Network::post_failure(ObjId obj, SimTime at, bool recover) {
    if (!valid(obj)) return kp_fail(KpError::InvalidObject);
    const Object& o = objects_[obj];
    if (o.type == ObjType::LinkSimplex || o.type == ObjType::LinkDuplex) return post_link_failure(obj, at, recover);
    if (o.type != ObjType::Node && module(obj) == nullptr) return kp_fail(KpError::InvalidObject);
    const ObjId src_node = o.type == ObjType::Node ? obj : o.parent;
    if (o.type == ObjType::Node) {
        // The node's `condition` timeline, under a link's rules (post_link_failure), checked
        // before anything is posted so that a refused call posts nothing.
        if (in_run_) return kp_fail(KpError::Running);
        if (at < sim_->now()) return kp_fail(KpError::InvalidArgument);
        auto [it, fresh] = node_conds_.try_emplace(obj);
        NodeCondRec& rec = it->second;
        if (fresh) {
            const auto c = attr(obj, "condition");
            rec.up_at_start = !(c && std::holds_alternative<std::int64_t>(*c) && std::get<std::int64_t>(*c) == 0);
        }
        const bool up_now = rec.changes.size() % 2 == 0 ? rec.up_at_start : !rec.up_at_start;
        if (up_now == recover || (!rec.changes.empty() && at <= rec.changes.back())) {
            if (fresh) node_conds_.erase(it);
            return kp_fail(KpError::InvalidArgument);
        }
        rec.changes.push_back(at);
        mark_node_may_fail(obj);
    }
    failures_posted_ = true;
    for (auto& m : mods_) {
        const FailMode mode = recover ? m->intrpts_.recovery : m->intrpts_.failure;
        if (mode == FailMode::Disabled) continue;
        const bool local = (o.type == ObjType::Node && m->node_ == obj) || m->self_ == obj;
        if (mode == FailMode::LocalOnly && !local) continue;
        const IntrptType t = recover ? IntrptType::Recover : IntrptType::Fail;
        if (auto r = post_type(*m, at, t, 0, src_node, 0); !r) return r;
    }
    return {};
}

// A link's failure or recovery (Network::fail, module.hpp): the timeline first, so that a refused
// call posts nothing, then the interrupts. Only `network wide` modules hear it: a link is no
// module's own object and no node's, so `local only` does not reach it. The reference's
// bridge_dispatch_v2 declares both modes `network wide` (bridge_dispatch_v2.pr.m) and filters by
// the source itself; that `local only` excludes a link is our reading, the kernel being binary.
KpStatus Network::post_link_failure(ObjId link, SimTime at, bool recover) {
    auto it = links_.find(link);
    if (it == links_.end()) return kp_fail(KpError::InvalidObject);
    if (in_run_) return kp_fail(KpError::Running);
    if (at < sim_->now()) return kp_fail(KpError::InvalidArgument);
    LinkRec& rec = it->second;
    const bool up_now = rec.changes.size() % 2 == 0 ? rec.up_at_start : !rec.up_at_start;
    if (up_now == recover) return kp_fail(KpError::InvalidArgument);  // already in that state
    if (!rec.changes.empty() && at <= rec.changes.back()) return kp_fail(KpError::InvalidArgument);
    rec.changes.push_back(at);
    mark_link_may_fail(link);
    failures_posted_ = true;
    for (auto& m : mods_) {
        const FailMode mode = recover ? m->intrpts_.recovery : m->intrpts_.failure;
        if (mode != FailMode::NetworkWide) continue;
        if (auto r = post_type(*m, at, recover ? IntrptType::Recover : IntrptType::Fail, 0, link, 0); !r) return r;
    }
    return {};
}

// A node with a `condition` timeline: each of its modules but a transceiver reads it before an
// interrupt is delivered (ProcessorModule::node_withholds, finding K154). A transceiver is exempt
// because the reference's has no process -- its pipeline is the kernel's, and it refuses what
// arrives while the node is down itself (finding K152) -- so withholding its interrupts would
// leave a frame in its stream that the reference never has.
void Network::mark_node_may_fail(ObjId node) {
    for (auto& m : mods_) {
        if (m->node_ != node) continue;
        const ModuleKind k = m->kind_;
        const bool transceiver = k == ModuleKind::PtTx || k == ModuleKind::PtRx || k == ModuleKind::BuTx ||
                                 k == ModuleKind::BuRx || k == ModuleKind::RaTx || k == ModuleKind::RaRx ||
                                 models_.kernel_transceiver(m->attrs().process_model);
        // Assigned, not only set: a module a start hook turns into a transceiver after the node
        // was first marked (Network::make_radio_transceiver) is exempt from then on.
        m->node_may_fail_ = !transceiver;
    }
}

void Network::mark_link_may_fail(ObjId link) {
    auto it = links_.find(link);
    if (it == links_.end()) return;
    for (ObjId tx : {it->second.ends.tx_a, it->second.ends.tx_b}) {
        ProcessorModule* m = module(tx);
        if (!m) continue;
        for (auto& o : m->out_)
            if (o.link == link) o.link_may_fail = true;
    }
}

bool Network::link_has_timeline(ObjId link) const {
    auto it = links_.find(link);
    return it != links_.end() && (!it->second.up_at_start || !it->second.changes.empty());
}

bool Network::condition_has_timeline(ObjId obj) const {
    if (auto it = node_conds_.find(obj); it != node_conds_.end()) return true;
    return link_has_timeline(obj);
}

bool Network::condition_at(ObjId obj, SimTime t) const {
    if (auto it = node_conds_.find(obj); it != node_conds_.end()) {
        const NodeCondRec& r = it->second;
        const auto k = static_cast<std::size_t>(std::upper_bound(r.changes.begin(), r.changes.end(), t) - r.changes.begin());
        return k % 2 == 0 ? r.up_at_start : !r.up_at_start;
    }
    if (valid(obj) && objects_[obj].type == ObjType::Node) {
        // No timeline: the node's own `condition`, enabled when it has none.
        const auto c = attr(obj, "condition");
        return !(c && std::holds_alternative<std::int64_t>(*c) && std::get<std::int64_t>(*c) == 0);
    }
    return link_up(obj, t);
}

bool Network::condition_changes_at(ObjId obj, SimTime t) const {
    const std::vector<SimTime>* changes = nullptr;
    if (auto it = node_conds_.find(obj); it != node_conds_.end()) changes = &it->second.changes;
    else if (auto l = links_.find(obj); l != links_.end()) changes = &l->second.changes;
    return changes != nullptr && std::binary_search(changes->begin(), changes->end(), t);
}

bool Network::takes_condition_change(const ProcessorModule& m, ObjId obj, bool recover) const {
    if (!valid(obj)) return false;
    const FailMode mode = recover ? m.intrpts_.recovery : m.intrpts_.failure;
    const ObjType t = objects_[obj].type;
    if (t == ObjType::LinkSimplex || t == ObjType::LinkDuplex) return mode == FailMode::NetworkWide;
    if (mode == FailMode::Disabled) return false;
    return mode == FailMode::NetworkWide || m.node_ == obj || m.self_ == obj;
}

bool Network::node_down_at(ObjId node, SimTime t) const {
    auto it = node_conds_.find(node);
    if (it == node_conds_.end()) return false;
    const NodeCondRec& r = it->second;
    const auto k = static_cast<std::size_t>(std::upper_bound(r.changes.begin(), r.changes.end(), t) - r.changes.begin());
    return k % 2 == 0 ? !r.up_at_start : r.up_at_start;
}

std::optional<Network::NodeOutage> Network::node_outage_within(ObjId node, SimTime from, SimTime to) const {
    auto it = node_conds_.find(node);
    if (it == node_conds_.end()) {
        // Once the run has started, a node without a timeline is enabled throughout (run_until
        // gave every node disabled at the start one). Before it, its own `condition` decides.
        if (started_ || condition_at(node, from)) return std::nullopt;
        return NodeOutage{from, std::nullopt};
    }
    const NodeCondRec& r = it->second;
    if (to < from) to = from;
    // The state after the k-th flip is the start's when k is even (link_up's rule).
    auto first = std::upper_bound(r.changes.begin(), r.changes.end(), from);
    const auto k = static_cast<std::size_t>(first - r.changes.begin());
    const bool up_at_from = k % 2 == 0 ? r.up_at_start : !r.up_at_start;
    SimTime down = from;
    if (up_at_from) {
        // Up at `from`: the next flip, if it is within (from, to], is a failure.
        if (first == r.changes.end() || *first > to) return std::nullopt;
        down = *first;
        ++first;
    }
    // Down from `down`: the next flip is the recovery, if it is still within the reception.
    if (first != r.changes.end() && *first <= to) return NodeOutage{down, *first};
    return NodeOutage{down, std::nullopt};
}

bool Network::link_up(ObjId link, SimTime t) const {
    auto it = links_.find(link);
    if (it == links_.end()) return true;
    const LinkRec& r = it->second;
    // The number of flips at or before t decides: the state after the k-th is the start's when k
    // is even.
    const auto k = static_cast<std::size_t>(std::upper_bound(r.changes.begin(), r.changes.end(), t) - r.changes.begin());
    return k % 2 == 0 ? r.up_at_start : !r.up_at_start;
}

std::uint64_t Network::link_drops(ObjId link) const {
    auto it = links_.find(link);
    if (it == links_.end()) return 0;
    std::uint64_t n = 0;
    for (ObjId tx : {it->second.ends.tx_a, it->second.ends.tx_b}) {
        const ProcessorModule* m = module(tx);
        if (!m) continue;
        for (const auto& o : m->out_)
            if (o.link == link) n += o.link_drops;
    }
    return n;
}

KpStatus Network::set_fail_mode(ObjId module_id, bool recovery, FailMode mode) {
    ProcessorModule* m = module(module_id);
    if (!m) return kp_fail(KpError::InvalidObject);
    if (failures_posted_) return kp_fail(KpError::Unimplemented);
    (recovery ? m->intrpts_.recovery : m->intrpts_.failure) = mode;
    attrs_->set(module_id, recovery ? "recovery intrpts" : "failure intrpts", AttrValue{std::string(to_string(mode))});
    return {};
}

KpStatus Network::fail(ObjId obj, SimTime at) { return post_failure(obj, at, false); }
KpStatus Network::recover(ObjId obj, SimTime at) { return post_failure(obj, at, true); }

KpStatus Network::post_remote(ObjId module_id, SimTime at, int code) {
    ProcessorModule* m = module(module_id);
    if (!m) return kp_fail(KpError::InvalidObject);
    return post_type(*m, at, IntrptType::Remote, code, kInvalidObjId, 0);
}

// ---- which statistics this run collects (findings U1 and K5) ----------------------------------

namespace {
// "*" matches anything; otherwise the whole string must be equal. Deliberately not a glob: the
// reference's probe file names a statistic outright, and a half-glob invites a selection whose
// meaning depends on how the matcher was written.
bool pattern_match(std::string_view pat, std::string_view s) { return pat == "*" || pat == s; }
bool listed(const std::vector<std::pair<std::string, std::string>>& v, std::string_view owner,
            std::string_view name) {
    for (const auto& [o, n] : v)
        if (pattern_match(o, owner) && pattern_match(n, name)) return true;
    return false;
}
}  // namespace

void Network::request_statistic(std::string owner, std::string name) {
    stat_requested_.emplace_back(std::move(owner), std::move(name));
}
void Network::suppress_statistic(std::string owner, std::string name) {
    stat_suppressed_.emplace_back(std::move(owner), std::move(name));
}

bool Network::statistic_collected(ObjId owner_id, std::string_view name, StatScope scope) const {
    // The owner a selection matches on is the one the results file prints, so what a user reads in
    // the output is what they write in the scenario. A global statistic belongs to no object; an
    // object statistic belongs to the object, not to the module that registered it, which is the
    // same rule `write_results` follows (network.cpp, the LOCAL loop).
    const std::string hier = scope == StatScope::Global ? std::string() : hname(owner_id);
    const std::string_view owner = scope == StatScope::Global ? kGlobalOwner : std::string_view(hier);
    if (listed(stat_suppressed_, owner, name)) return false;
    if (!stats_exhaustive_) return true;
    return listed(stat_requested_, owner, name);
}

// ---- declared statistic dimensions (finding U5) ------------------------------------------------

void Network::declare_statistic(StatDef d) { stat_decls_.push_back(std::move(d)); }

std::optional<int> Network::declared_stat_dim(ObjId module_id, std::string_view full_name, StatScope scope) const {
    if (const ProcessorModule* m = module(module_id))
        if (auto d = m->declared_stat_dim(full_name, scope)) return d;
    for (const StatDef& d : stat_decls_)
        if (d.scope == scope && d.full_name() == full_name) return d.dimension;
    // A GLOBAL statistic is one network-wide name (`oms_dim_stat_support.ex.c:118-121`), so a
    // dimension any model declares for it answers for every module. Module creation order, so the
    // answer does not depend on which module asked or on the partitioning.
    if (scope == StatScope::Global)
        for (const auto& m : mods_)
            if (auto d = m->declared_stat_dim(full_name, scope)) return d;
    return std::nullopt;
}

// ---- run -------------------------------------------------------------------------------------

std::vector<ProcessorModule*> Network::begsim_order() const {
    // The node's `priority` as it stands now: run_until reads the same attribute into each
    // module before it posts, and refuses a value outside what the kernel packs.
    const auto node_priority = [this](const ProcessorModule* m) -> std::int64_t {
        if (const auto v = attr(m->node(), "priority"); v && std::holds_alternative<std::int64_t>(*v))
            return std::get<std::int64_t>(*v);
        return 0;
    };
    std::vector<ProcessorModule*> first;
    for (const auto& m : mods_)
        if (!m->disabled_ && m->intrpts_.begsim) first.push_back(m.get());
    const auto rank = [&node_priority](const ProcessorModule* m) {
        const int kind = m->kind() == ModuleKind::Processor ? 0 : m->kind() == ModuleKind::Queue ? 1 : 2;
        return std::tuple{-node_priority(m), -static_cast<std::int64_t>(m->intrpts().priority), kind};
    };
    std::stable_sort(first.begin(), first.end(),
                     [&rank](const ProcessorModule* a, const ProcessorModule* b) { return rank(a) < rank(b); });
    return first;
}

KpStatus Network::read_as(ObjId module, const std::function<void()>& fn) {
    if (started_) return kp_fail(KpError::Running);
    ProcessorModule* m = this->module(module);
    if (m == nullptr) return kp_fail(KpError::InvalidObject);
    if (!fn) return kp_fail(KpError::InvalidArgument);
    // No kernel context: before the run there is none, and every KP that needs one already
    // answers NoContext without it (ProcessorModule::post, deliver_now, invoke, ev_cancel, the
    // stream sends).
    m->run_read_only(fn);
    return {};
}

KpStatus Network::run_until(SimTime end, bool final) {
    if (finished_) return kp_fail(KpError::SimEnded);
    if (end < sim_->now()) return kp_fail(KpError::InvalidArgument);
    const SimTime entered_at = sim_->now();
    if (!started_) {
        // Objects a builder left until every module had its id (Network::before_start).
        for (std::size_t i = 0; i < start_hooks_.size(); ++i)
            if (auto r = start_hooks_[i](*this); !r) return r;
        start_hooks_.clear();
        // Compound attribute defaults (ProcessModelRegistry::add_declarer), in module creation
        // order, before anything runs and while the object tree may still grow.
        for (std::size_t i = 0; i < mods_.size(); ++i) {
            const auto* declare = models_.declarer(mods_[i]->attrs().process_model);
            if (!declare) continue;
            if (auto r = (*declare)(*this, mods_[i]->objid()); !r) return r;
        }
        // Network-wide initialisations (ProcessModelRegistry::add_network_init), after every
        // declarer, so that they read the configuration the modules will read.
        for (const auto& [name, init] : models_.network_inits())
            if (auto r = init(*this); !r) return r;
        // The "MAC Addresses" table the initialisations filled, read-only from here on.
        mac_addresses_.freeze();
        // The kernel's own statistics of every queue module (finding W51), in module creation
        // order and before any model runs, so a queue nothing ever enters still has its series.
        for (auto& m : mods_) m->queue_stats_register();
        // The node's and the module's `priority`, as they stand now. Out of what the kernel's one
        // number can pack is refused rather than clamped: a clamped priority is a wrong order.
        for (auto& m : mods_) {
            std::int64_t np = 0;
            if (const auto v = attr(m->node(), "priority"); v && std::holds_alternative<std::int64_t>(*v))
                np = std::get<std::int64_t>(*v);
            const std::int64_t mp = m->intrpts_.priority;
            if (np < -ProcessorModule::kNodePriorityLimit || np > ProcessorModule::kNodePriorityLimit ||
                mp < -ProcessorModule::kModulePriorityLimit || mp > ProcessorModule::kModulePriorityLimit) {
                report(RunError{RunError::Kind::Kp, m->objid(),
                                m->hname() + ": node priority " + std::to_string(np) + " or module priority " +
                                    std::to_string(mp) + " is outside what this kernel packs (+-" +
                                    std::to_string(ProcessorModule::kNodePriorityLimit) + ", +-" +
                                    std::to_string(ProcessorModule::kModulePriorityLimit) + ")",
                                sim_->now()});
                return kp_fail(KpError::InvalidArgument);
            }
            m->node_priority_ = static_cast<std::int32_t>(np);
        }
        // A node disabled from the start and never failed or recovered gets its constant
        // timeline now, so that node_outage_within reads no attribute during the run (finding
        // K152). Its `condition` reads the same from it (condition_at).
        for (std::size_t i = 0; i < objects_.size(); ++i) {
            const auto id = static_cast<ObjId>(i);
            if (objects_[i].type != ObjType::Node || node_conds_.contains(id)) continue;
            if (!condition_at(id, sim_->now())) node_conds_.try_emplace(id, NodeCondRec{false, {}});
        }
        // Which modules a disabled node withholds interrupts from (finding K154), now that every
        // module's kind is final: the start hooks above may have made a radio module a
        // transceiver (the wireless medium's make_radio_objects) after a failure marked its node.
        for (const auto& [id, rec] : node_conds_) mark_node_may_fail(id);
        started_ = true;
        const SimTime t0 = sim_->now();
        run_start_ = t0;
        // The order of the begin-simulation interrupts. MEASURED on the reference in three
        // networks (finding K72; ~/netlab-oracles/opnet/ema/README.md, modes 0, 4 and 5): node
        // priority, then module priority, higher first; then every PROCESSOR before every QUEUE;
        // then object id. Until 2026-12-22 this was module creation order and nothing else. A
        // transceiver has no process in the reference and so no place in that measurement; here
        // one may run a model, and it goes after the queues, in creation order -- OURS, a choice.
        for (ProcessorModule* m : begsim_order())
            if (auto r = post_type(*m, t0, IntrptType::BeginSim, 0, kInvalidObjId, std::numeric_limits<kernel::Priority>::min()); !r)
                return r;
        for (auto& m : mods_) {
            if (m->disabled_ || m->intrpts_.begsim) continue;
            if (m->intrpts_.interval > SimTime{}) {
                if (auto r = post_type(*m, t0 + m->intrpts_.interval, IntrptType::Regular, 0, kInvalidObjId, 0); !r) return r;
            }
        }
    }
    // The last step of a run stops short of `end`: the reference ends a run when its clock would
    // have to ADVANCE to a time at or past the duration, so an event at exactly the duration is
    // never executed. MEASURED on the reference kernel with the K54 probe
    // (~/netlab-oracles/opnet/ema/src/NLENDmk.em.c): a self interrupt for t = 1.0 under
    // -duration 1 (modes 0 and 1), for 0.5 under -duration 0.5 and for 0.25 under -duration 0.25
    // (mode 3) each produce no line, while the interrupt before each does, and the event count is
    // the same with the first of them and without. Until finding K60 this ran such an event and
    // then the end phase, so everything periodic whose period divides the duration fired once
    // more than the reference's. A step that is not the last (`final == false`) still includes
    // its bound, because the run goes on from there.
    // A run of NO duration is the same rule and looks like the opposite: the clock never has to
    // advance, so everything at the starting instant runs. Under -duration 0 both begsim
    // interrupts and a self interrupt one of them scheduled for the current time all printed
    // (mode 9), then the end.
    const bool zero_length = final && end == entered_at;
    in_run_ = true;
    auto r = (final && !zero_length) ? sim_->run_before(end) : sim_->run_until(end);
    in_run_ = false;
    if (!r) {
        report(RunError{RunError::Kind::Kernel, kInvalidObjId, std::string("kernel: ") + std::string(kernel::to_string(r.error()))});
        return kp_fail(KpError::Kernel);
    }
    if (final || sim_ended()) {
        const SimTime t = sim_->now();
        // The end of a run, in the reference kernel's order. MEASURED 2026-12-22 on OPNET Modeler
        // 14.5.A (development kernel, -duration 1 -seed 11) with a probe written for the purpose
        // (~/netlab-oracles/opnet/ema/src/NLENDmk.em.c, seven modes; captures beside it under
        // refroot/endsim-order-k54-k56/). Until then this ran the endsim interrupts FIRST, and
        // that was wrong (finding K54):
        //   1. every procedure scheduled with OPC_INTRPT_SCHED_CALL_ENDSIM, one after another, in
        //      the order they were scheduled across the WHOLE simulation -- two modules' calls at
        //      t = 0 in the order the modules ran, then one scheduled at 0.25 by the second
        //      module, then one scheduled at 0.5 by the first;
        //   2. one scheduled from INSIDE such a procedure runs too, behind all of those;
        //   3. only then the endsim interrupts, in module order;
        //   4. one scheduled from inside an endsim interrupt is refused (`Cannot schedule endsim
        //      procedure call during delivery of ENDSIM interrupts`), never runs, and the run goes
        //      on to the next module's endsim interrupt.
        //   5. the NUMBER of things the end runs is fixed when the end begins: the procedures
        //      pending at that moment plus the endsim interrupts. Every procedure of (2) therefore
        //      takes the place of something at the back of the line -- first the endsim
        //      interrupts, from the end of the module order, and once those are gone the later
        //      procedures of (2) themselves. Measured in five modes of the same probe: one late
        //      procedure and the second module's endsim interrupt is never delivered (mode 2); two
        //      and neither module gets one (mode 5); three or four and the third and fourth never
        //      run either (modes 7 and 8); the event count is 14 in every one. It reads as a
        //      defect of the reference kernel, and it is what the reference does, so it is what
        //      this does (finding K59; until 2026-12-22 every procedure ran and every interrupt
        //      was delivered here).
        // Ours in one respect. The tie between two modules scheduling at the same instant is
        // module creation order here; the reference's is the order their events executed, which
        // a partitioned run does not have.
        //
        // Each procedure is posted and run to completion before the next is posted: the
        // reference's models share file-scope state across modules in these procedures (the OT
        // file of utilities/oms/oms_ot_support.ex.c is opened by one node and closed by the
        // last), so the order has to hold between partitions, not only within one.
        struct PendingCall {
            ProcessorModule* module;
            ProcessorModule::EndCall call;
        };
        auto take_end_calls = [&]() {
            std::vector<PendingCall> pending;
            for (auto& m : mods_) {
                std::vector<ProcessorModule::EndCall> calls;
                calls.swap(m->end_calls_);
                if (m->disabled_) continue;
                for (auto& c : calls) pending.push_back(PendingCall{m.get(), std::move(c)});
            }
            std::stable_sort(pending.begin(), pending.end(),
                             [](const PendingCall& x, const PendingCall& y) { return x.call.at < y.call.at; });
            return pending;
        };
        // From here on the kernel is only stepped at `t` to run what the end phase posts. What the
        // models themselves left queued for `t` is still in those queues and comes out first; each
        // module drops it unexecuted (ProcessorModule::handle), which is the reference's behaviour.
        end_phase_.store(true, std::memory_order_relaxed);
        bool kernel_ok = true;
        // (5): how many things the end may still run. Counted in the first round, before any
        // procedure has had the chance to schedule another.
        std::size_t end_budget = 0;
        for (auto& m : mods_)
            if (!m->disabled_ && m->intrpts_.endsim) ++end_budget;
        for (int round = 0; kernel_ok; ++round) {
            auto pending = take_end_calls();
            if (pending.empty()) break;
            if (round == 0) end_budget += pending.size();
            if (end_budget == 0) break;  // (5): the rest never run; take_end_calls has discarded them
            for (auto& p : pending) {
                if (end_budget == 0) break;
                --end_budget;
                auto& c = p.call;
                auto env = std::make_shared<ProcessorModule::Envelope>();
                env->type = IntrptType::Procedure;
                env->code = c.code;
                env->target = c.target;
                env->fn = std::move(c.fn);
                env->arg = c.arg;
                env->at_end = true;
                kernel::Message msg;
                msg.kind = static_cast<std::uint32_t>(IntrptType::Procedure);
                msg.a = static_cast<std::uint64_t>(static_cast<std::uint32_t>(c.code));
                msg.payload = std::move(env);
                if (!sim_->post(p.module->kid_, t, std::move(msg), std::numeric_limits<kernel::Priority>::max()))
                    return kp_fail(KpError::Kernel);
                if (!sim_->run_until(t)) {
                    kernel_ok = false;
                    break;
                }
            }
        }
        if (kernel_ok) {
            delivering_endsim_.store(true, std::memory_order_relaxed);
            std::size_t posted = 0;
            for (auto& m : mods_) {
                if (m->disabled_ || !m->intrpts_.endsim) continue;
                if (end_budget == 0) break;  // (5): lost, from the end of the module order
                --end_budget;
                if (auto p = post_type(*m, t, IntrptType::EndSim, 0, kInvalidObjId, std::numeric_limits<kernel::Priority>::max()); !p) {
                    delivering_endsim_.store(false, std::memory_order_relaxed);
                    return p;
                }
                ++posted;
            }
            // With nothing posted the kernel is not stepped at all: what the models left queued
            // for `t` stays queued, unexecuted, and the run costs no window for it.
            if (posted != 0) kernel_ok = static_cast<bool>(sim_->run_until(t));
            delivering_endsim_.store(false, std::memory_order_relaxed);
            // Refused, and said so; nothing is left behind to run in a later call.
            for (auto& m : mods_) m->end_calls_.clear();
        }
        finished_ = true;
        // The termination blocks, after the last endsim interrupt and before anything reads the
        // results: a model's end-of-run obligation is the last thing the run does. The order is
        // module creation order and then slot order, which is a property of the topology and not
        // of the partitioning, so it is the same for every thread count. They run even when the
        // kernel ended badly - a counter that has to be flushed still has to be flushed.
        for (auto& m : mods_) m->run_terminations();
        if (!kernel_ok) return kp_fail(KpError::Kernel);
    }
    return {};
}

KpStatus Network::diagnose(ObjId module_id) {
    ProcessorModule* m = module(module_id);
    if (!m) return kp_fail(KpError::InvalidObject);
    return m->diagnose();
}

void Network::diagnose_all() {
    for (auto& m : mods_) (void)m->diagnose();
}

void Network::set_field_print_proc(std::string format, std::string field, FieldPrintProc proc) {
    std::lock_guard lk(mu_);
    if (proc)
        print_procs_[{std::move(format), std::move(field)}] = std::move(proc);
    else
        print_procs_.erase({std::move(format), std::move(field)});
}

Network::FieldPrintProc Network::field_print_proc(std::string_view format, std::string_view field) const {
    std::lock_guard lk(mu_);
    auto it = print_procs_.find(std::pair{std::string(format), std::string(field)});
    return it == print_procs_.end() ? FieldPrintProc{} : it->second;
}

void Network::register_odb_command(std::string label, std::string command, std::string help, OdbCommand proc,
                                   void* state) {
    std::lock_guard lk(mu_);
    odb_cmds_[std::move(command)] = OdbEntry{std::move(label), std::move(help), std::move(proc), state};
}

KpResult<int> Network::run_odb_command(std::string_view command, std::string_view arg) {
    OdbCommand proc;
    void* state = nullptr;
    {
        std::lock_guard lk(mu_);
        auto it = odb_cmds_.find(command);
        if (it == odb_cmds_.end()) return kp_fail(KpError::NotFound);
        proc = it->second.proc;
        state = it->second.state;
    }
    if (!proc) return kp_fail(KpError::InvalidArgument);
    return proc(arg, state);
}

// ---- ODB debug state ---------------------------------------------------------------------
// Both predicates test debug_mode_ first, as `op_kp_cover.h:1564-1565` does with `SimE_Debug`.
void Network::set_debug_mode(bool on) {
    std::lock_guard lk(mu_);
    debug_mode_ = on;
}

bool Network::debug_mode() const {
    std::lock_guard lk(mu_);
    return debug_mode_;
}

void Network::set_global_trace(bool on) {
    std::lock_guard lk(mu_);
    global_trace_ = on;
}

void Network::enable_trace_label(std::string label) {
    std::lock_guard lk(mu_);
    trace_labels_.insert(std::move(label));
}

void Network::disable_trace_label(std::string_view label) {
    std::lock_guard lk(mu_);
    if (auto it = trace_labels_.find(label); it != trace_labels_.end()) trace_labels_.erase(it);
}

bool Network::trace_label_active(std::string_view label) const {
    std::lock_guard lk(mu_);
    if (!debug_mode_) return false;
    return trace_labels_.find(label) != trace_labels_.end();
}

bool Network::global_trace_active() const {
    std::lock_guard lk(mu_);
    return debug_mode_ && global_trace_;
}

std::vector<std::string> Network::trace_labels() const {
    std::lock_guard lk(mu_);
    return {trace_labels_.begin(), trace_labels_.end()};
}

std::vector<std::string> Network::odb_commands() const {
    std::lock_guard lk(mu_);
    std::vector<std::string> out;
    out.reserve(odb_cmds_.size());
    for (const auto& [name, e] : odb_cmds_) out.push_back(name);
    return out;
}

void* Network::object_state(ObjId id) const { return valid(id) ? objects_[id].state : nullptr; }

KpStatus Network::set_object_state(ObjId id, void* state) {
    if (!valid(id)) return kp_fail(KpError::InvalidObject);
    objects_[id].state = state;
    return {};
}
KpStatus Network::set_selfdesc(ObjId node, std::vector<SelfdescCharacteristic> characteristics) {
    if (!valid(node) || objects_[node].type != ObjType::Node) return kp_fail(KpError::InvalidObject);
    objects_[node].selfdesc = std::move(characteristics);
    return {};
}

// ---- errors / messages ------------------------------------------------------------------------

std::vector<RunError> Network::errors() const {
    std::lock_guard lk(mu_);
    std::vector<RunError> out = errors_;
    std::stable_sort(out.begin(), out.end(), [](const RunError& a, const RunError& b) {
        if (a.time != b.time) return a.time < b.time;
        return a.module < b.module;
    });
    return out;
}
// The cutoff is a model constant: the end time plus NetworkConfig::end_lookahead, the same for one
// partition and for many (the kernel's run-ahead cap makes that enforceable - see the ctor).
SimTime Network::end_cutoff() const {
    const SimTime e = end_time();
    if (e == SimTime::max() || cfg_.end_lookahead.ps() > SimTime::max().ps() - e.ps()) return SimTime::max();
    return e + cfg_.end_lookahead;
}
ObjId Network::end_module() const {
    std::lock_guard lk(mu_);
    return end_module_;
}
std::string Network::end_message() const {
    std::lock_guard lk(mu_);
    return end_message_;
}
// The earliest call wins (ties by module objid), so the end time does not depend on which
// partition's thread got there first.
void Network::end_simulation(ObjId module_id, std::string message, SimTime at) {
    std::lock_guard lk(mu_);
    const SimTime cur = end_time();
    const bool first = cur == SimTime::max();
    if (first || at < cur || (at == cur && module_id < end_module_)) {
        end_message_ = std::move(message);
        end_module_ = module_id;
        end_ps_.store(at.ps(), std::memory_order_relaxed);
    }
    log_.push_back(LogEntry{at, module_id, log_seq_++,
                            (module_id != kInvalidObjId ? hname(module_id) : std::string("(external)")) +
                                ": simulation ended: " + end_message_,
                            std::string{}, 0});
}
void Network::report(RunError e) {
    std::lock_guard lk(mu_);
    errors_.push_back(std::move(e));
}
void Network::log_at(const ProcessorModule& m, std::string line) { log(std::move(line), m.objid(), m.now()); }
void Network::log_at(const ProcessorModule& m, const ProcessorModule::LogHandle& h, std::string line) {
    std::lock_guard lk(mu_);
    log_.push_back(LogEntry{m.now(), m.objid(), log_seq_++, std::move(line),
                            h.category + "/" + h.subcategory + "/" + std::to_string(h.severity),
                            h.max_entries});
}
void Network::log(std::string line, ObjId module_id, SimTime at) {
    std::lock_guard lk(mu_);
    log_.push_back(LogEntry{at, module_id, log_seq_++, std::move(line), std::string{}, 0});
}
// **Determinism, finding R2 (and the mechanism deviation 26.4q records for G3).** A notification
// log handle's entry budget is image-wide, so the modules spending it sit in different partitions
// on different threads and there is no thread-independent ARRIVAL order to spend it in. Two
// mechanisms do two jobs instead, exactly as `McastLog` does. `mu_` guards every write and buys
// memory integrity only; nothing may depend on the physical order of `log_`. The order comes from
// the read side: every entry carries (time, writing module's object id, that module's own place in
// the shared sequence), this sort is on that key, and the budget is spent on the SORTED order
// rather than the arrival order. `log_seq_` is shared, but it only ever breaks a tie between two
// entries of the SAME module in the SAME instant, and those are written one after the other by one
// thread, so their relative order is the module's own and not the interleaving's.
//
// The residual is the one U6 and 26.4p already declare: where two modules write in the same
// instant our order is by object id and the reference's is by write order. It changes which lines
// survive a spent budget only in a tie.
std::vector<std::string> Network::logs() const {
    std::lock_guard lk(mu_);
    std::vector<const LogEntry*> rows;
    rows.reserve(log_.size());
    for (const LogEntry& e : log_) rows.push_back(&e);
    std::sort(rows.begin(), rows.end(), [](const LogEntry* a, const LogEntry* b) {
        if (a->time != b->time) return a->time < b->time;
        if (a->module != b->module) return a->module < b->module;
        return a->seq < b->seq;
    });
    std::vector<std::string> out;
    out.reserve(rows.size());
    // Ordered, not hashed: nothing here iterates the map, but a hashed container in the kernel's
    // output path is the kind of thing that grows an iteration later.
    std::map<std::string, int> spent;
    logs_capped_ = 0;
    for (const LogEntry* e : rows) {
        if (e->limit > 0) {
            int& n = spent[e->handle];
            if (n >= e->limit) {
                ++logs_capped_;
                continue;
            }
            ++n;
        }
        out.push_back(e->text);
    }
    return out;
}
std::size_t Network::logs_capped() const {
    std::lock_guard lk(mu_);
    return logs_capped_;
}

// ---- objects ---------------------------------------------------------------------------------

std::uint64_t Network::stream_key(ObjId id) const {
    if (const auto n = node_key_.find(id); n != node_key_.end()) return n->second;
    if (const ProcessorModule* m = module(id)) return m->stream_key();
    return 0;
}

std::string Network::hname(ObjId id) const {
    if (!valid(id)) return {};
    std::vector<std::string_view> parts;
    for (ObjId cur = id; cur != kInvalidObjId && cur != 0 && valid(cur); cur = objects_[cur].parent)
        parts.push_back(objects_[cur].name);
    std::string out;
    for (auto it = parts.rbegin(); it != parts.rend(); ++it) {
        if (!out.empty()) out.push_back('.');
        out += *it;
    }
    return out;
}

std::optional<ObjId> Network::find_child(ObjId parent, ObjType type, std::string_view name) const {
    if (!valid(parent)) return std::nullopt;
    for (ObjId c : objects_[parent].children)
        if (objects_[c].type == type && objects_[c].name == name) return c;
    return std::nullopt;
}

std::vector<ObjId> Network::objects_of(ObjType type) const {
    std::vector<ObjId> out;
    for (ObjId i = 0; i < objects_.size(); ++i)
        if (matches(objects_[i].type, type)) out.push_back(i);
    return out;
}

ProcessorModule* Network::module(ObjId id) {
    auto it = mod_index_.find(id);
    return it == mod_index_.end() ? nullptr : mods_[it->second].get();
}
const ProcessorModule* Network::module(ObjId id) const {
    auto it = mod_index_.find(id);
    return it == mod_index_.end() ? nullptr : mods_[it->second].get();
}

kernel::PartitionId Network::partition_of_node(ObjId node) const {
    auto it = node_part_.find(node);
    return it == node_part_.end() ? 0 : it->second;
}

const Network::StreamRec* Network::stream(ObjId id) const {
    auto it = streams_.find(id);
    return it == streams_.end() ? nullptr : &it->second;
}
const Network::WireRec* Network::statwire(ObjId id) const {
    auto it = wires_.find(id);
    return it == wires_.end() ? nullptr : &it->second;
}

const Network::LinkRec* Network::link(ObjId id) const {
    auto it = links_.find(id);
    return it == links_.end() ? nullptr : &it->second;
}
std::optional<ObjId> Network::link_of(ObjId transceiver) const {
    auto it = link_of_.find(transceiver);
    if (it == link_of_.end()) return std::nullopt;
    return it->second;
}
const Network::BusRec* Network::bus(ObjId id) const {
    auto it = buses_.find(id);
    return it == buses_.end() ? nullptr : &it->second;
}
const Network::TapRec* Network::tap(ObjId id) const {
    auto it = taps_.find(id);
    return it == taps_.end() ? nullptr : &it->second;
}
const Network::DemandRec* Network::demand(ObjId id) const {
    auto it = demands_.find(id);
    return it == demands_.end() ? nullptr : &it->second;
}
std::optional<ObjId> Network::tap_of(ObjId transceiver) const {
    auto it = tap_of_.find(transceiver);
    if (it == tap_of_.end()) return std::nullopt;
    return it->second;
}
// A point link's own stream, or a stream between a tapped bus transceiver and its bus's medium.
bool Network::is_carrier(ObjId stream) const {
    if (links_.contains(objects_[stream].parent)) return true;
    if (tap_of_.empty()) return false;
    const auto s = streams_.find(stream);
    if (s == streams_.end()) return false;
    const auto medium_of = [this](ObjId trx) {
        const auto t = tap_of_.find(trx);
        return t == tap_of_.end() ? kInvalidObjId : buses_.at(taps_.at(t->second).bus).medium;
    };
    const ObjId a = medium_of(s->second.from), b = medium_of(s->second.to);
    return (a != kInvalidObjId && a == s->second.to) || (b != kInvalidObjId && b == s->second.from);
}

std::vector<ObjId> Network::associations(ObjId obj, TopoAssoc assoc, ObjType type) const {
    std::vector<ObjId> out;
    if (!valid(obj)) return out;
    const bool want_in = assoc == TopoAssoc::In || assoc == TopoAssoc::Through;
    const bool want_out = assoc == TopoAssoc::Out || assoc == TopoAssoc::Through;
    const auto add = [&](ObjId x) {
        if (x == kInvalidObjId || !matches(objects_[x].type, type)) return;
        if (std::find(out.begin(), out.end(), x) == out.end()) out.push_back(x);
    };
    const ObjType self = objects_[obj].type;
    // MEASURED 2026-12-23 on the reference (finding K88, sim/tools/opnet/probes/k88-k89-bus/run.txt):
    // a tapped bus transceiver answers no statistic wire it is the source of (`tx OUT STATWIRE` is 0
    // and `tx OUT MODULE` is the bus's receivers only, though the node model wires bus_tx0 to the
    // MAC), and THROUGH asks a transceiver for nothing on the bus side.
    const bool bus_trx = (self == ObjType::BusTx || self == ObjType::BusRx) && tap_of_.contains(obj);
    if (module(obj) != nullptr) {
        // Its connections and the module at the far end of each; a link's own carrier is neither.
        for (const auto& [id, rec] : streams_) {
            if (is_carrier(id)) continue;
            if (want_in && rec.to == obj) {
                add(id);
                add(rec.from);
            }
            if (want_out && rec.from == obj) {
                add(id);
                add(rec.to);
            }
        }
        for (const auto& [id, rec] : wires_) {
            if (want_in && rec.to == obj) {
                add(id);
                add(rec.from);
            }
            if (want_out && rec.from == obj && !bus_trx) {
                add(id);
                add(rec.to);
            }
        }
        if (auto l = link_of_.find(obj); l != link_of_.end()) {
            const LinkRec& rec = links_.at(l->second);
            if (self == ObjType::PtTx && want_out) {
                add(l->second);
                add(obj == rec.ends.tx_a ? rec.ends.rx_b : rec.ends.rx_a);  // the far receiver
            }
            // MEASURED (finding K43, NLTRmk.em.c mode 0): a receiver's IN associations are its link
            // AND the transmitter at the far end -- `rx IN PTTX` is one object, where this answered
            // none until the measurement.
            if (self == ObjType::PtRx && want_in) {
                add(l->second);
                add(obj == rec.ends.rx_a ? rec.ends.tx_b : rec.ends.tx_a);  // the far transmitter
            }
        }
        // A bus transceiver, finding K88: its tap, the bus the tap joins, and the transceivers at
        // the bus's other ends. Read from bridges/bridge_dispatch_v2.pr.c:1933 (tx OUT LKTAP),
        // bridges/bridge_gw.ex.c:170 (IN LKTAP of what it took from an IN association) and
        // docsis/docsis_support.ex.c:338-342 (tx OUT LKBUS); and MEASURED 2026-12-23
        // (probes/k88-k89-bus/run.txt): a transmitter's OUT receivers are EVERY receiver tapped
        // onto its bus, its own included, and a receiver's IN transmitters every transmitter, in
        // object-id order; its links of the LINK meta type are the bus and not the tap (`tx OUT
        // MTYPE_LINK` is the bus alone, `tx OUT LKTAP` the tap); THROUGH answers none of these.
        if (auto tp = tap_of_.find(obj); tp != tap_of_.end() && assoc != TopoAssoc::Through) {
            if ((self == ObjType::BusTx && want_out) || (self == ObjType::BusRx && want_in)) {
                if (type != ObjType::MetaLink) add(tp->second);
                const ObjId b = taps_.at(tp->second).bus;
                add(b);
                std::vector<ObjId> far;
                for (ObjId t : buses_.at(b).taps) {
                    const TapRec& r = taps_.at(t);
                    const ObjId end = self == ObjType::BusTx ? r.ends.rx : r.ends.tx;
                    if (end != kInvalidObjId) far.push_back(end);
                }
                std::sort(far.begin(), far.end());
                for (ObjId x : far) add(x);
            }
        }
    } else if (const auto* s = stream(obj)) {
        if (want_in) add(s->from);
        if (want_out) add(s->to);
    } else if (const auto* w = statwire(obj)) {
        if (want_in) add(w->from);
        if (want_out) add(w->to);
    } else if (const auto* l = link(obj)) {
        // MEASURED (finding K43, NLTRmk.em.c mode 0, link l1 whose `a` end is the node created
        // later): a link's two ends come in OBJECT ID order, not `a` first -- transmitters, receivers
        // and nodes alike. Until the measurement the `a` end was index 0 here.
        const auto add2 = [&](ObjId x, ObjId y) {
            if (x != kInvalidObjId && y != kInvalidObjId && y < x) std::swap(x, y);
            add(x);
            add(y);
        };
        if (want_in) add2(l->ends.tx_a, l->ends.tx_b);
        if (want_out) add2(l->ends.rx_a, l->ends.rx_b);
        // A duplex link's two nodes are each both of its ends; a simplex link runs a -> b.
        if (l->duplex) {
            add2(l->node_a, l->node_b);
        } else {
            if (want_in) add(l->node_a);
            if (want_out) add(l->node_b);
        }
    } else if (const auto* tp = tap(obj)) {
        // MEASURED 2026-12-23 (probes/k88-k89-bus/run.txt): a tap lies on the path transmitter ->
        // tap -> bus -> tap -> receiver, so its IN ends are its transmitter and -- when it has a
        // receiver -- the bus, and its OUT ends its receiver and -- when it has a transmitter --
        // the bus. A receive-only tap answers `OUT LKBUS` with 0. THROUGH: not measured, the union.
        if (want_in) add(tp->ends.tx);
        if (want_out) add(tp->ends.rx);
        if ((want_in && tp->ends.rx != kInvalidObjId) || (want_out && tp->ends.tx != kInvalidObjId)) add(tp->bus);
    } else if (const auto* bu = bus(obj)) {
        // Taps, transceivers and nodes, each in object-id order: transmitting ones IN, receiving
        // ones OUT. `op_topo_connect_count (tx, bus, LKTAP)` and `(bus, rx, LKTAP)` at
        // ip/ip_auto_addr_sup_v4.ex.c:1877 and :1892 are the two the sources ask; every one of these
        // was MEASURED 2026-12-23 (probes/k88-k89-bus/run.txt). THROUGH, measured too, is not their
        // union: the taps in object-id order and the nodes in the order of their taps, and no
        // transceiver at all (`bus THROUGH NDFIX` answered s1, s0, s2 for taps made s1's first).
        std::vector<ObjId> found;
        if (assoc == TopoAssoc::Through) {
            std::vector<ObjId> taps(bu->taps.begin(), bu->taps.end());
            std::sort(taps.begin(), taps.end());
            found = taps;
            for (ObjId t : taps) found.push_back(taps_.at(t).node);
        } else {
            for (ObjId t : bu->taps) {
                const TapRec& r = taps_.at(t);
                if (want_in && r.ends.tx != kInvalidObjId) found.insert(found.end(), {t, r.ends.tx, r.node});
                if (want_out && r.ends.rx != kInvalidObjId) found.insert(found.end(), {t, r.ends.rx, r.node});
            }
            std::sort(found.begin(), found.end());
        }
        for (ObjId x : found) add(x);
    } else if (const auto* d = demand(obj)) {
        // sim/docs/process.md 8.1d: OUT is the source node and IN the destination, as every
        // reference source that walks one reads it (atm/atm_spvx_conf.pr.c:4061 and :4070,
        // ip/ip_support.ex.c:1542-1543, applications/app_demand.pr.c:222-223). THROUGH: no source
        // asks it; both, the source first.
        if (want_out) add(d->src);
        if (want_in) add(d->dst);
    } else if (self == ObjType::Node) {
        // Its demands: OUT those it is the source of, IN those it is the destination of, in
        // object-id order (applications/app_demand.pr.c:114-120 and :169-174,
        // atm/ams_atm_call_control.pr.c:376-379). Not measured on the reference: the order among
        // several, which no source depends on -- each walks them all.
        for (const auto& [id, rec] : demands_)
            if ((want_out && rec.src == obj) || (want_in && rec.dst == obj)) add(id);
        for (const auto& [id, rec] : links_) {
            const bool a = rec.node_a == obj, b = rec.node_b == obj;
            if (rec.duplex ? (a || b) : ((want_out && a) || (want_in && b))) add(id);
        }
        // Its buses and NOT its taps: ip/ip_auto_addr_sup_v4.ex.c:4876-4899 ("this finds all types
        // of links except taps") and :1971, which expects a bus among what that walk returned.
        // MEASURED 2026-12-23 (probes/k88-k89-bus/run.txt), with the nodes it reaches over them:
        // OUT, every OTHER node tapped with a receiver onto a bus this one transmits onto; IN, every
        // other node tapped with a transmitter onto a bus this one listens to; object-id order. A
        // node's THROUGH answered nothing at all, so none of this is added for it.
        if (assoc != TopoAssoc::Through) {
            std::vector<ObjId> found, peers;
            for (const auto& [id, rec] : taps_) {
                if (rec.node != obj) continue;
                const bool o = want_out && rec.ends.tx != kInvalidObjId, i = want_in && rec.ends.rx != kInvalidObjId;
                if (!o && !i) continue;
                found.push_back(rec.bus);
                for (ObjId t : buses_.at(rec.bus).taps) {
                    const TapRec& r = taps_.at(t);
                    if (r.node == obj) continue;
                    if ((o && r.ends.rx != kInvalidObjId) || (i && r.ends.tx != kInvalidObjId)) peers.push_back(r.node);
                }
            }
            std::sort(found.begin(), found.end());
            std::sort(peers.begin(), peers.end());
            for (ObjId x : found) add(x);
            for (ObjId x : peers) add(x);
        }
    }
    return out;
}

std::vector<ObjId> Network::connections(ObjId from, ObjId to, ObjType type) const {
    std::vector<ObjId> out;
    const std::vector<ObjId> into = associations(to, TopoAssoc::In, type);
    for (ObjId x : associations(from, TopoAssoc::Out, type))
        if (std::find(into.begin(), into.end(), x) != into.end()) out.push_back(x);
    return out;
}

// ---- statistics -------------------------------------------------------------------------------

const std::vector<Sample>* Network::local_stat(ObjId module_id, std::string_view name, int index) const {
    const ProcessorModule* m = module(module_id);
    if (!m) return nullptr;
    const auto* rec = m->find_stat(name, index, StatScope::Local);
    return rec ? &rec->samples : nullptr;
}

const std::vector<Sample>* Network::object_stat(ObjId module_id, ObjId object, std::string_view name,
                                                int index) const {
    const ProcessorModule* m = module(module_id);
    if (!m) return nullptr;
    const auto* rec = m->find_obj_stat(object, name, index, StatScope::Local);
    return rec ? &rec->samples : nullptr;
}

// A global statistic is network-wide: every module that registers the name contributes to one
// series, which is measured -- a global statistic's hierarchical name is a bare
// `<group>.<statistic>` with no node path (sim/docs/validation.md, section on name composition).
// What was missing is the other half of its identity. The reference registers a global with a
// dimension index exactly as it registers a local one:
//
//     *stathandle_ptr = op_stat_reg (stat_name_str, dim_stat_desc_handle_ptr->next_dim_index,
//                                    (SimT_Stat_Scope) stat_type);
//
// -- oms_dim_stat_support.ex.c:366, the `else` arm of a branch whose `if` is the LOCAL case and
// calls `op_stat_obj_reg` with the same `next_dim_index`. We stored `dim_index` on every
// `StatRec` and then ignored it here, so a model registering one name across several indices got
// one interleaved mixture back and no way to ask for a single index. OSPF registers four names
// across `kMaxAreaStat` = 16 areas (ospf/src/stats.cpp:87-93), so sixty-four series were being
// written, kept, and left unreachable. Finding U4.
//
// `kAnyStatIndex` is deliberately NOT `kStatIndexNone`: `kStatIndexNone` (-1) is a real index,
// the one an undimensioned statistic carries, so it cannot also mean "every index". A bare
// `global_stat(name)` keeps its old meaning -- every index merged -- so no existing caller and no
// determinism digest moves.
std::vector<Sample> Network::global_stat(std::string_view name, int index) const {
    struct Row {
        SimTime t;
        ObjId module;
        std::size_t seq;
        double v;
    };
    std::vector<Row> rows;
    for (const auto& m : mods_)
        for (const auto& rec : m->stats_) {
            if (rec.scope != StatScope::Global || rec.name != name) continue;
            if (index != kAnyStatIndex && rec.dim_index != index) continue;
            for (std::size_t i = 0; i < rec.samples.size(); ++i)
                rows.push_back(Row{rec.samples[i].time, m->self_, i, rec.samples[i].value});
        }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        if (a.t != b.t) return a.t < b.t;
        if (a.module != b.module) return a.module < b.module;
        return a.seq < b.seq;
    });
    std::vector<Sample> out;
    out.reserve(rows.size());
    for (const auto& r : rows) out.push_back(Sample{r.t, r.v});
    return out;
}

std::vector<std::string> Network::global_stat_names() const {
    std::set<std::string> names;
    for (const auto& m : mods_)
        for (const auto& rec : m->stats_)
            if (rec.scope == StatScope::Global) names.insert(rec.name);
    return {names.begin(), names.end()};
}

// The names above with their dimension indices, which is what a harness needs to walk every global
// series rather than every global name. Sorted by name then index, and deduplicated across
// modules, because a network-wide global that three modules write is still one series per index.
//
// NOT measured, and so NOT asserted anywhere: whether the reference's own `-record_gstats TRUE`
// capture emits one row per (name, index) or one row per name for a dimensioned global. Answering
// that needs an OSPF scenario on the reference install, which this change did not run. Until it is
// answered, `global_stat_names()` keeps its name-only meaning and nothing is re-keyed on the
// strength of a guess.
std::vector<std::pair<std::string, int>> Network::global_stat_keys() const {
    std::set<std::pair<std::string, int>> keys;
    for (const auto& m : mods_)
        for (const auto& rec : m->stats_)
            if (rec.scope == StatScope::Global) keys.emplace(rec.name, rec.dim_index);
    return {keys.begin(), keys.end()};
}

std::vector<ScalarRecord> Network::scalars() const {
    std::vector<ScalarRecord> out;
    for (const auto& m : mods_) out.insert(out.end(), m->scalars_.begin(), m->scalars_.end());
    return out;
}

results::Result<void> Network::write_results(results::RunWriter& w) const {
    const SimTime t_end = sim_ ? sim_->now() : run_start_;
    // Two modules CAN land on one vector: an object statistic (op_stat_obj_reg) is owned by the
    // topology object, so two modules registering the same name against the same object share the
    // series. The opening row belongs to the series, not to a registrant, so it is written once -
    // and this set is also what keeps a never-written second registration from adding a second one.
    std::set<std::pair<std::string, std::string>> opened;
    for (const auto& m : mods_) {
        for (const auto& rec : m->stats_) {
            if (rec.scope != StatScope::Local) continue;
            // A statistic the model never wrote is still a SERIES: the opening row is written
            // whether or not the writer ever writes again, so it comes out as exactly that one
            // row. Measured on three reference vectors (a counter, a rate and a filtered-frame
            // count) that no model in their scenario ever wrote.
            if (!rec.written && !rec.bounds.writes_anything()) continue;
            std::string name = rec.name;
            if (rec.dim_index != kStatIndexNone) name += " [" + std::to_string(rec.dim_index) + "]";
            // An object statistic belongs to the object it was registered against, not to the
            // module that registered it.
            const std::string owner = rec.owner == kInvalidObjId ? m->hname_ : hname(rec.owner);
            auto v = w.open_vector(owner, name);
            if (!v) return std::unexpected(v.error());
            results::SeriesBounds b = rec.bounds;
            if (!opened.insert({owner, name}).second) b.opening = false;
            results::write_series(**v, b, run_start_, t_end,
                                  [&] { for (const auto& s : rec.samples) (*v)->record(s.time, s.value); });
        }
    }
    // No opening row here, and that is the measured half of the rule rather than an omission: the
    // same statistic collected locally and globally in ONE run of the reference - same model, same
    // module, same conversion - gave 10002 elements opening `0 Undefined` against 10001 opening
    // with the first real sample. A global statistic is attached to no object, so there is no
    // object whose value at the run's start the row could carry.
    // One vector per (name, dimension index), with the same `" [i]"` suffix the LOCAL loop above
    // puts on a dimensioned local statistic -- that convention is already ours and already
    // measured, so the globals now follow it rather than inventing a second one. Walking
    // `global_stat_names()` here wrote one vector per NAME, so OSPF's four per-area statistics
    // came out as four vectors holding sixteen areas' samples interleaved by time and any
    // per-area reduction was unrecoverable from the output. Finding U4.
    //
    // OSPF is the only producer of indexed globals in the tree -- machine-checked across every
    // `op_stat_reg` call site: every other indexed registration is LOCAL, and BGP's four indexed
    // traffic statistics in particular are all `StatScope::Local` with its globals undimensioned.
    // No validation case reads an OSPF per-area global vector, so this renames nothing that is
    // compared today.
    for (const auto& [name, index] : global_stat_keys()) {
        std::string vname = name;
        if (index != kStatIndexNone) vname += " [" + std::to_string(index) + "]";
        auto v = w.open_vector(std::string(kGlobalOwner), vname);
        if (!v) return std::unexpected(v.error());
        for (const auto& s : global_stat(name, index)) (*v)->record(s.time, s.value);
    }
    for (const auto& s : scalars())
        if (auto r = w.write_scalar(s.owner, s.name, s.value); !r) return r;
    return w.flush();
}

KpResult<std::string> Network::model_json(std::string_view model) const {
    const ProcessFactory* f = models_.find(model);
    if (!f) return kp_fail(KpError::NotFound);
    std::unique_ptr<Process> p = (*f)();
    if (!p) return kp_fail(KpError::InvalidArgument);
    return fsm_to_json(p->fsm());
}

}  // namespace netlab::process
