#include "netlab/model/device_instance.hpp"

#include "netlab/model/attr_write.hpp"
#include "netlab/model/coverage.hpp"
#include "netlab/process/confinement.hpp"

#include <algorithm>
#include <charconv>
#include <format>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <variant>

namespace netlab::model {
namespace {

std::unexpected<DeviceError> fail(DeviceErrc c, std::string device, std::string msg) {
    return std::unexpected<DeviceError>(DeviceError{c, std::move(device), std::move(msg), {}});
}

std::string join(const std::vector<MissingModel>& v) {
    // Every missing model, with the module that asks for it: the point of this call is that the
    // whole gap is reported once rather than one module per attempt.
    std::string s;
    for (const MissingModel& m : v) {
        if (!s.empty()) s += ", ";
        s += "module '" + m.module + "': no process factory for '" + m.process_model + "'";
    }
    return s;
}

std::optional<process::AttrValue> scalar(const Value& v) {
    switch (v.kind) {
        case ValueKind::Bool: return process::AttrValue{static_cast<std::int64_t>(v.b ? 1 : 0)};
        case ValueKind::Int: return process::AttrValue{v.i};
        case ValueKind::Double: return process::AttrValue{v.d};
        case ValueKind::String:
        case ValueKind::Enum: return process::AttrValue{v.s};
        default: return std::nullopt;
    }
}


// The process models whose carried values instantiate_device applies. The others' are recorded as
// not applied, each with that reason, and the module keeps its model's defaults, as every module
// did until 2026-12-30: they are taken model family by model family, each measured on its own
// (sim/docs/node-models.md 2b).
constexpr std::string_view kCarriedValueModels[] = {"eth_mac_v2", "ethernet_mac_v2", "fddi_mac_v4", "tr_mac_op_v2"};

std::expected<void, std::string> apply_carried_values(process::Network& net, process::ObjId id, const Module& m,
                                                      const std::string& model,
                                                      std::vector<AttrApplication>& report) {
    using How = AttrApplication::How;
    const auto record = [&](const std::string& attr, How how, std::string why = {}) {
        report.push_back(AttrApplication{m.name, attr, how, std::move(why)});
    };
    const bool taken = std::find(std::begin(kCarriedValueModels), std::end(kCarriedValueModels), model) !=
                       std::end(kCarriedValueModels);
    // The model's own declared attributes, off a probe instance, as add_module reads them.
    std::map<std::string, process::AttrValue, std::less<>> declared;
    if (taken)
        if (const process::ProcessFactory* f = net.models().find(model))
            if (std::unique_ptr<process::Process> probe = (*f)())
                for (const process::AttrDef& d : probe->fsm().attributes) declared.emplace(d.name, d.default_value);
    for (const NamedValue& nv : m.attrs) {
        if (!taken) {
            record(nv.name, How::NotApplied, "the values of process model '" + model + "' are not applied yet");
            continue;
        }
        const auto d = declared.find(nv.name);
        if (auto plain = to_attr(nv.value)) {
            if (d != declared.end() && !kinds_agree(d->second, *plain)) {
                record(nv.name, How::NotApplied,
                       "declared as " + std::string(kind_name(d->second)) + ", and the document gives " +
                           std::string(kind_name(*plain)));
                continue;
            }
            net.set_attr(id, nv.name, std::move(*plain));
            record(nv.name, How::Applied);
            continue;
        }
        if (nv.value.kind == ValueKind::List && !rows_of_compounds(nv.value)) {
            record(nv.name, How::NotApplied, "a list of plain values, which has no compound object");
            continue;
        }
        if (d != declared.end() && !std::holds_alternative<process::ObjId>(d->second)) {
            record(nv.name, How::NotApplied, "a compound, and the model declares " + std::string(kind_name(d->second)));
            continue;
        }
        // A model of ours that keeps the compound's one row as flat attributes `<name>.<field>`
        // (ethernet_mac_v2's `MAC Parameters.Promiscuous Mode`, ethernet/src/mac.cpp) gets the row
        // that way: every field must be one it declares, of its kind, or nothing is written.
        const std::string prefix = nv.name + ".";
        const bool flat = std::any_of(declared.begin(), declared.end(),
                                      [&](const auto& e) { return e.first.starts_with(prefix); });
        if (flat) {
            const std::vector<NamedValue>* row = nullptr;
            if (nv.value.kind == ValueKind::Compound) row = &nv.value.fields;
            else if (nv.value.items.size() == 1) row = &nv.value.items.front().fields;
            if (row == nullptr) {
                record(nv.name, How::NotApplied,
                       std::to_string(nv.value.items.size()) + " rows, and the model keeps one row as flat attributes");
                continue;
            }
            std::vector<std::pair<std::string, process::AttrValue>> writes;
            std::string why;
            for (const NamedValue& f : *row) {
                const auto fd = declared.find(prefix + f.name);
                auto fv = to_attr(f.value);
                if (fd == declared.end()) why = "field '" + f.name + "' is not one of the model's flat attributes";
                else if (!fv) why = "field '" + f.name + "' is not a plain value";
                else if (!kinds_agree(fd->second, *fv))
                    why = "field '" + f.name + "' is declared as " + std::string(kind_name(fd->second)) +
                          ", and the document gives " + std::string(kind_name(*fv));
                if (!why.empty()) break;
                writes.emplace_back(prefix + f.name, std::move(*fv));
            }
            if (!why.empty()) {
                record(nv.name, How::NotApplied, std::move(why));
                continue;
            }
            for (auto& [name, v] : writes) net.set_attr(id, name, std::move(v));
            record(nv.name, How::Adapted);
            continue;
        }
        if (auto why = write_compound(net, id, nv.name, nv.value, "module '" + m.name + "'")) return std::unexpected(*why);
        record(nv.name, How::Applied);
    }
    return {};
}

}  // namespace

process::ObjId DeviceInstance::module(std::string_view name) const {
    for (const auto& [n, id] : modules)
        if (n == name) return id;
    return process::kInvalidObjId;
}

std::string document_process_model(const process::ProcessModelRegistry& reg, std::string_view name) {
    if (name.empty()) return {};
    std::string ref = "ref:" + std::string(name);
    if (reg.find(ref) != nullptr) return ref;
    return std::string(name);
}

std::expected<DeviceInstance, DeviceError> instantiate_device(process::Network& net, const NodeModel& nm,
                                                              std::string node_name, kernel::PartitionId partition) {
    if (node_name.empty()) node_name = nm.name;

    // --- refuse before creating anything -------------------------------------------------------
    // Every module's process model, the transceivers' included. A library transceiver carries no
    // `process_model` field - in the reference it is a distinct object kind and runs no process at
    // all - so its model comes from `transceiver_model`, which reads the medium the document
    // records. See netlab/model/coverage.hpp for why that is a reading and not a guess.
    std::vector<std::string> other_kinds;
    std::vector<std::string> tx_refusals;
    std::vector<MissingModel> missing;
    std::map<std::string, std::string, std::less<>> model_of;  // module name -> process model
    for (const Module& m : nm.modules) {
        std::string model;
        switch (m.kind) {
            case ModuleKind::Transmitter:
            case ModuleKind::Receiver: {
                auto t = transceiver_model(nm, m);
                if (t.process_model.empty()) {
                    // Collected, not returned: a device can be short of process models AND carry a
                    // transceiver we cannot realise, and the models are the primary report. Every
                    // refusal is kept so a bus device with eight taps says so eight times rather
                    // than one tap at a time.
                    tx_refusals.push_back(std::move(t.refusal));
                    continue;
                }
                model = std::move(t.process_model);
                break;
            }
            case ModuleKind::Processor:
            case ModuleKind::Queue:
                // The document is the reference's node model, so a module runs the reference's
                // process model wherever the registry holds one as `ref:<name>` beside a model of
                // ours under the bare name -- the rule op_pro_create applies when reference code
                // creates a model by name (sim/docs/process.md section 5, document_process_model).
                model = document_process_model(net.models(), m.process_model);
                break;
            default: other_kinds.push_back(m.name); continue;
        }
        model_of.emplace(m.name, model);
        if (model.empty()) continue;  // a Queue may legitimately carry none
        if (net.models().find(model) == nullptr) missing.push_back(MissingModel{m.name, model});
    }
    if (!missing.empty()) {
        DeviceError e{DeviceErrc::MissingProcessModels, nm.name, {}, std::move(missing)};
        e.message = "device '" + nm.name + "': " + std::to_string(e.missing.size()) +
                    " of its modules name a process model this registry does not hold: " + join(e.missing);
        return std::unexpected<DeviceError>(std::move(e));
    }
    if (!tx_refusals.empty()) {
        std::string msg = "device '" + nm.name + "': " + std::to_string(tx_refusals.size()) +
                          " of its transceivers cannot be realised: ";
        for (std::size_t i = 0; i < tx_refusals.size(); ++i) msg += (i ? "; " : "") + tx_refusals[i];
        return fail(DeviceErrc::MissingTransceiverSupport, nm.name, std::move(msg));
    }
    if (!other_kinds.empty())
        return fail(DeviceErrc::UnsupportedModuleKind, nm.name,
                    "device '" + nm.name + "': module '" + other_kinds.front() +
                        "' is of a kind process::Network cannot host (Generator/Sink/Other)");
    // And every transceiver-sourced statistic wire, before anything is created. A source statistic
    // that matches nothing is accepted by `add_out_statwire` and the wire then carries no value -
    // the hub's own `ethernet_hub_v2` reads exactly these wires to learn a port is receiving, so a
    // dead one is a device that instantiates and does not work.
    for (const Connection& c : nm.connections) {
        if (c.kind != ConnKind::StatWire) continue;
        const Module* src = nullptr;
        for (const Module& m : nm.modules)
            if (m.name == c.src_module) src = &m;
        if (src == nullptr) continue;  // reported as Structure below
        if (auto r = transceiver_statwire_source(*src, c.src_stat); r.stat.empty() && !r.refusal.empty())
            return fail(DeviceErrc::MissingTransceiverSupport, nm.name, "device '" + nm.name + "': " + r.refusal);
    }

    // --- build ---------------------------------------------------------------------------------
    auto node = net.add_node(node_name, partition);
    if (!node) return fail(DeviceErrc::Network, nm.name, "device '" + nm.name + "': add_node refused");

    std::vector<process::SelfdescCharacteristic> sd;
    for (const auto& c : nm.selfdesc) sd.push_back({c.name, static_cast<int>(c.comparator), c.value});
    if (!net.set_selfdesc(*node, std::move(sd)))
        return fail(DeviceErrc::Network, nm.name, "device '" + nm.name + "': set_selfdesc refused");

    DeviceInstance inst;
    inst.node = *node;
    std::map<std::string, process::ObjId, std::less<>> by_name;
    for (const Module& m : nm.modules) {
        process::ModuleAttrs a;
        a.process_model = model_of[m.name];
        // A queue's subqueues. The reference's node model gives each queue module a `subqueue`
        // compound (the .nd.m names it for every queue; its row count is binary and the library
        // document does not carry it), so the count is the one the process model declares it
        // needs: only `bridge_dispatch_v2` declares more than one -- BPDUs in 0, data in 1
        // (ethernet/src/bridge.cpp) -- and with one subqueue every data frame a document-built
        // bridge received was dropped at the insert. One where nothing is declared, as before.
        if (m.kind == ModuleKind::Queue && !a.process_model.empty())
            if (const process::ProcessFactory* f = net.models().find(a.process_model))
                if (auto probe = (*f)(); probe && probe->fsm().subqueue_count > 1)
                    a.subqueues = probe->fsm().subqueue_count;
        // A transmitter or receiver that got this far is point-to-point with the channels it
        // declares, or bus or radio with one channel (transceiver_model refuses the rest above),
        // and is created as the reference's own object type, its channels under its `channel`
        // compound, so that a model walking from a MAC to its transmitter to its link, its tap or
        // its radio channel finds one. Channel i of a point-to-point transmitter is the document's
        // stream into it at index i, and of a receiver its stream out at index i (the streams
        // below keep the document's indices).
        const bool bus = medium_of(m) == Medium::Bus;
        const bool radio = medium_of(m) == Medium::Radio;
        auto kind = process::ModuleKind::Processor;
        if (m.kind == ModuleKind::Queue) kind = process::ModuleKind::Queue;
        if (m.kind == ModuleKind::Transmitter)
            kind = bus ? process::ModuleKind::BuTx : radio ? process::ModuleKind::RaTx : process::ModuleKind::PtTx;
        if (m.kind == ModuleKind::Receiver)
            kind = bus ? process::ModuleKind::BuRx : radio ? process::ModuleKind::RaRx : process::ModuleKind::PtRx;
        if (medium_of(m) == Medium::Ptp) a.channels = static_cast<std::uint32_t>(channel_count(m));
        auto id = net.add_module(*node, m.name, kind, a);
        if (!id)
            return fail(DeviceErrc::Network, nm.name,
                        "device '" + nm.name + "': add_module refused module '" + m.name + "'");
        by_name.emplace(m.name, *id);
        // The one transceiver attribute the document carries a value for. 252 of the library's
        // 9987 transceiver modules declare a `data rate`; the rest leave the channel's rate to the
        // link, which a standalone device has none of, so the model's own default stands. `delay`,
        // `ber` and `ecc threshold` are link properties in the reference too and are left alone.
        if (m.kind == ModuleKind::Transmitter || m.kind == ModuleKind::Receiver)
            for (const NamedValue& nv : m.attrs) {
                if (nv.name != "data rate") continue;
                if (nv.value.kind == ValueKind::Double) {
                    net.set_attr(*id, "data rate", process::AttrValue{nv.value.d});
                    if (bus) inst.bus_rate_stated.push_back(m.name);
                }
                // A bus transceiver's document states it per channel, as a list (every coax
                // device: `[1e7]`), and one channel is all the mapping accepts. Read for the bus
                // only, so that no point-to-point device's rate moves.
                if (bus && nv.value.kind == ValueKind::List && nv.value.items.size() == 1 &&
                    nv.value.items.front().kind == ValueKind::Double) {
                    net.set_attr(*id, "data rate", process::AttrValue{nv.value.items.front().d});
                    inst.bus_rate_stated.push_back(m.name);
                }
                // A point-to-point transceiver of several channels stating one rate per channel:
                // channel 0's is the module's, channel k's its channel object's. (No document of
                // the library does this today; every point-to-point rate it states is one value.)
                if (medium_of(m) == Medium::Ptp && nv.value.kind == ValueKind::List && nv.value.items.size() > 1 &&
                    nv.value.items.size() == a.channels &&
                    std::all_of(nv.value.items.begin(), nv.value.items.end(),
                                [](const Value& x) { return x.kind == ValueKind::Double; })) {
                    net.set_attr(*id, "data rate", process::AttrValue{nv.value.items.front().d});
                    if (auto comp = net.attr(*id, "channel"); comp && std::holds_alternative<process::ObjId>(*comp)) {
                        const auto& chans = net.object(std::get<process::ObjId>(*comp)).children;
                        for (std::size_t k = 1; k < chans.size() && k < nv.value.items.size(); ++k)
                            net.set_attr(chans[k], "data rate", process::AttrValue{nv.value.items[k].d});
                    }
                }
            }
        // The values the document carries for the module (sim/docs/node-models.md 2b): what the
        // reference's node model sets on it, after the model's declared defaults that add_module has
        // just written and before anything a caller sets, which still wins, as a scenario's value
        // does over its node model's. A compound the module now holds is one the model's attribute
        // declarer leaves alone at the start of the run. A transceiver's are link properties and
        // are left to the data rate above.
        if (m.kind != ModuleKind::Transmitter && m.kind != ModuleKind::Receiver)
            if (auto r = apply_carried_values(net, *id, m, a.process_model, inst.attrs); !r)
                return fail(DeviceErrc::Network, nm.name, "device '" + nm.name + "': " + r.error());
    }
    const auto src_mod = [&nm](std::string_view name) -> const Module* {
        for (const Module& m : nm.modules)
            if (m.name == name) return &m;
        return nullptr;
    };
    // A wire fires on what the document says it does (finding K115). The library's documents carry
    // the reference's own triggers; a threshold the document leaves absent is the kernel's
    // disabled value, as OPC_BOOLDBL_DISABLED is the reference's.
    const auto triggers_of = [](const Connection& c) {
        process::StatwireTriggers t;
        t.rising = c.triggers.rising;
        t.falling = c.triggers.falling;
        t.repeated = c.triggers.repeated;
        t.zero_crossing = c.triggers.zero_crossing;
        t.low = c.triggers.low.value_or(process::kDisabledDouble);
        t.high = c.triggers.high.value_or(process::kDisabledDouble);
        return t;
    };
    std::map<std::string, std::size_t, std::less<>> auto_instat;  // fallback numbering per destination
    for (const Connection& c : nm.connections) {
        const auto s = by_name.find(c.src_module);
        const auto d = by_name.find(c.dst_module);
        if (s == by_name.end() || d == by_name.end())
            return fail(DeviceErrc::Structure, nm.name,
                        "device '" + nm.name + "': connection '" + c.name + "' names a module that is not here");
        if (c.kind == ConnKind::Stream) {
            process::StreamAttrs sa;
            sa.src_index = static_cast<int>(c.src_index);
            sa.dest_index = static_cast<int>(c.dst_index);
            const auto strm = net.add_stream(s->second, d->second, sa);
            if (!strm)
                return fail(DeviceErrc::Network, nm.name,
                            "device '" + nm.name + "': add_stream refused connection '" + c.name + "'");
            // The stream's own attributes, as the node model sets them on its stream object: IP's
            // `ip addr index`, the row of `Interface Information` the stream serves, by which our IP
            // binds an interface to its streams (iface_plan.cpp, discover_iface_streams) as the
            // reference's does (ip/ip_dispatch.pr.c:5140-5196). Finding K174: until 2026-12-26 the
            // library carried none and this loop wrote none, so no library IP node's interface had a
            // stream. registry/src/instantiate.cpp writes a scenario's stream attributes the same way.
            for (const NamedValue& nv : c.attrs) {
                auto v = scalar(nv.value);
                if (!v)
                    return fail(DeviceErrc::Structure, nm.name,
                                "device '" + nm.name + "': connection '" + c.name + "' carries attribute '" + nv.name +
                                    "', which is not a plain value (bool, int, double or string)");
                net.set_attr(*strm, nv.name, std::move(*v));
            }
        } else {
            process::StatwireAttrs wa;
            // `[0].point-to-point receiver.busy` -> `point-to-point receiver.busy`: the bracketed
            // number is the channel, and channel k > 0 of a multi-channel point-to-point
            // transceiver registers its statistic under the index k (wa.src_index). Checked
            // above, so this cannot be empty here.
            const StatwireSource from = transceiver_statwire_source(*src_mod(c.src_module), c.src_stat);
            wa.src_stat = from.stat;
            wa.src_index = from.index;
            // The library carries a statistic wire's instat index in `dst_stat`, as a decimal
            // string, and leaves `dst_index` at zero - see the `[devices]` case in
            // test_device_library.cpp, which asserts that the document's order IS the reference's
            // numbering. Taking the document's own number rather than counting arrivals means a
            // document whose order and numbering ever disagree is built the way it is written.
            int dest = static_cast<int>(auto_instat[c.dst_module]);
            if (int parsed = 0;
                std::from_chars(c.dst_stat.data(), c.dst_stat.data() + c.dst_stat.size(), parsed).ec == std::errc{})
                dest = parsed;
            ++auto_instat[c.dst_module];
            wa.dest_index = dest;
            wa.triggers = triggers_of(c);
            if (from.on_medium) {
                // A bus receiver's carrier or collision state: the medium's, once it is tapped.
                inst.bus_wires.push_back(PendingBusWire{c.src_module, from.stat, c.dst_module, dest, c.name, wa.triggers});
                continue;
            }
            if (!net.add_statwire(s->second, d->second, wa))
                return fail(DeviceErrc::Network, nm.name,
                            "device '" + nm.name + "': add_statwire refused connection '" + c.name + "'");
        }
    }
    inst.modules.assign(by_name.begin(), by_name.end());
    // Each bus transmitter's port: the receiver whose output reaches the module that feeds the
    // transmitter. A coax MAC sends on its stream 0 to its transmitter and takes stream 0 from its
    // receiver (ethcoax/eth_mac_v2.pr.c:758 asks for the transmitter that way), so this is the
    // document's own pairing and not a naming convention.
    for (const Module& m : nm.modules) {
        if (medium_of(m) != Medium::Bus || m.kind != ModuleKind::Transmitter) continue;
        std::string rx;
        for (const Connection& feed : nm.connections) {
            if (feed.kind != ConnKind::Stream || feed.dst_module != m.name) continue;
            for (const Connection& back : nm.connections) {
                if (back.kind != ConnKind::Stream || back.dst_module != feed.src_module) continue;
                const Module* r = src_mod(back.src_module);
                if (r != nullptr && r->kind == ModuleKind::Receiver && medium_of(*r) == Medium::Bus) rx = r->name;
            }
        }
        inst.bus_ports.emplace_back(m.name, std::move(rx));
    }
    return inst;
}


// ---- bus segments ------------------------------------------------------------------------------

std::expected<BusSegment, DeviceError> add_bus_segment(process::Network& net, std::string name, double data_rate,
                                                       kernel::PartitionId partition) {
    if (name.empty() || !(data_rate > 0.0))
        return fail(DeviceErrc::Document, name, "bus '" + name + "': a segment needs a name and a positive data rate");
    if (net.models().find("eth_bus_medium") == nullptr) {
        DeviceError e{DeviceErrc::MissingProcessModels, name, {}, {MissingModel{"medium", "eth_bus_medium"}}};
        e.message = "bus '" + name + "': module 'medium': no process factory for 'eth_bus_medium'";
        return std::unexpected<DeviceError>(std::move(e));
    }
    BusSegment seg;
    seg.name = name;
    seg.data_rate = data_rate;
    auto node = net.add_node(name, partition);
    if (!node) return fail(DeviceErrc::Network, name, "bus '" + name + "': add_node refused");
    seg.node = *node;
    process::ModuleAttrs a;
    a.process_model = "eth_bus_medium";
    auto medium = net.add_module(seg.node, "medium", process::ModuleKind::Processor, a);
    if (!medium) return fail(DeviceErrc::Network, name, "bus '" + name + "': add_module refused the medium");
    seg.medium = *medium;
    net.set_attr(seg.medium, "data rate", process::AttrValue{data_rate});
    process::BusAttrs ba;
    ba.data_rate = data_rate;
    ba.packet_formats = "ethernet";
    ba.medium = seg.medium;
    auto bus = net.add_bus(name, ba);
    if (!bus) return fail(DeviceErrc::Network, name, "bus '" + name + "': add_bus refused");
    seg.bus = *bus;
    return seg;
}

std::expected<int, DeviceError> attach_to_bus(process::Network& net, BusSegment& seg, DeviceInstance& dev,
                                              std::string_view tx_module, std::string_view rx_module,
                                              SimTime offset) {
    const std::string who = net.valid(dev.node) ? net.object(dev.node).name : std::string("?");
    const auto refuse = [&](std::string why) {
        return fail(DeviceErrc::Structure, who, "bus '" + seg.name + "': node '" + who + "': " + std::move(why));
    };
    std::string rx_name(rx_module);
    if (!tx_module.empty() && rx_name.empty())
        for (const auto& [t, r] : dev.bus_ports)
            if (t == tx_module) rx_name = r;
    const process::ObjId tx = tx_module.empty() ? process::kInvalidObjId : dev.module(tx_module);
    const process::ObjId rx = rx_name.empty() ? process::kInvalidObjId : dev.module(rx_name);
    if (!tx_module.empty() && (tx == process::kInvalidObjId || net.object(tx).type != process::ObjType::BusTx))
        return refuse("'" + std::string(tx_module) + "' is not a bus transmitter of this device");
    if (!rx_name.empty() && (rx == process::kInvalidObjId || net.object(rx).type != process::ObjType::BusRx))
        return refuse("'" + rx_name + "' is not a bus receiver of this device");
    if (tx == process::kInvalidObjId && rx == process::kInvalidObjId) return refuse("names no transceiver to tap");
    const int index = seg.taps;
    // The tap first: it is what refuses a transceiver already tapped and a node in another
    // partition (KpError::CrossPartition), before anything else is made.
    auto tap = net.add_tap(std::format("{}_tap_{}", seg.name, index), seg.bus, process::TapEnds{tx, rx});
    if (!tap)
        return refuse(std::string("add_tap refused: ") + std::string(process::to_string(tap.error())));
    ++seg.taps;
    net.set_attr(seg.medium, std::format("tap {} offset", index), process::AttrValue{offset.seconds()});
    const auto stated = [&dev](process::ObjId id) {
        for (const std::string& n : dev.bus_rate_stated)
            if (dev.module(n) == id) return true;
        return false;
    };
    for (process::ObjId t : {tx, rx})
        if (t != process::kInvalidObjId && !stated(t)) net.set_attr(t, "data rate", process::AttrValue{seg.data_rate});
    // The carrier: the transmitter hands every frame to the medium on input `index` at its first
    // bit, and the medium hands what this tap heard without a collision to the receiver. Zero
    // delay, which is why a segment is one partition.
    const process::StreamAttrs up{0, index, SimTime{}, process::IntrptMethod::Scheduled};
    const process::StreamAttrs down{index, 0, SimTime{}, process::IntrptMethod::Scheduled};
    if (tx != process::kInvalidObjId && !net.add_stream(tx, seg.medium, up))
        return refuse("add_stream refused the transmitter's carrier");
    if (rx != process::kInvalidObjId && !net.add_stream(seg.medium, rx, down))
        return refuse("add_stream refused the receiver's carrier");
    // The receiver's statistic wires, from the medium's statistics for this tap.
    std::vector<PendingBusWire> keep;
    for (PendingBusWire& w : dev.bus_wires) {
        if (rx == process::kInvalidObjId || w.rx_module != rx_name) {
            keep.push_back(std::move(w));
            continue;
        }
        process::StatwireAttrs wa;
        wa.src_stat = std::format("{} {}", w.stat, index);
        wa.dest_index = w.dest_index;
        wa.triggers = w.triggers;
        if (!net.add_statwire(seg.medium, dev.module(w.dst_module), wa))
            return refuse("add_statwire refused connection '" + w.name + "'");
    }
    dev.bus_wires = std::move(keep);
    return index;
}

// ---- a network document ------------------------------------------------------------------------

const DeviceInstance* NetworkInstance::device(std::string_view name) const {
    for (const auto& [n, d] : devices)
        if (n == name) return &d;
    return nullptr;
}

const BusSegment* NetworkInstance::bus(std::string_view name) const {
    for (const BusSegment& b : buses)
        if (b.name == name) return &b;
    return nullptr;
}

namespace {

const NamedValue* named(const std::vector<NamedValue>& attrs, std::string_view name) {
    for (const NamedValue& nv : attrs)
        if (nv.name == name) return &nv;
    return nullptr;
}

// Union-find over node indices, smallest index as the root so a group is named by its first node.
struct Groups {
    std::vector<std::size_t> up;
    explicit Groups(std::size_t n) : up(n) {
        for (std::size_t i = 0; i < n; ++i) up[i] = i;
    }
    std::size_t find(std::size_t i) {
        while (up[i] != i) i = up[i] = up[up[i]];
        return i;
    }
    void join(std::size_t a, std::size_t b) {
        a = find(a);
        b = find(b);
        if (a != b) up[std::max(a, b)] = std::min(a, b);
    }
};

// The process models a node of `nm` will run, as instantiate_device maps them: a transceiver's
// from transceiver_model, a processor's or queue's through document_process_model. What the
// partitioner reads the registry's confinement constraints against (sim/docs/process.md 8.3c).
std::vector<std::string> device_process_models(const process::ProcessModelRegistry& reg, const NodeModel& nm) {
    std::vector<std::string> out;
    for (const Module& m : nm.modules) {
        std::string model;
        if (m.kind == ModuleKind::Transmitter || m.kind == ModuleKind::Receiver)
            model = transceiver_model(nm, m).process_model;
        else if (m.kind == ModuleKind::Processor || m.kind == ModuleKind::Queue)
            model = document_process_model(reg, m.process_model);
        if (!model.empty()) out.push_back(std::move(model));
    }
    return out;
}

}  // namespace

std::expected<NetworkInstance, DeviceError> instantiate_network(process::Network& net, const Model& doc,
                                                                std::span<const NodeModel* const> library) {
    const auto doc_fail = [&doc](std::string msg) { return fail(DeviceErrc::Document, doc.name, std::move(msg)); };
    if (!doc.streams.empty())
        return doc_fail("network '" + doc.name +
                        "': inter-node streams are the process graph's (registry::instantiate), not built here");
    const auto node_model = [&](std::string_view name) -> const NodeModel* {
        for (const NodeModel& nm : doc.node_models)
            if (nm.name == name) return &nm;
        for (const NodeModel* nm : library)
            if (nm != nullptr && nm->name == name) return nm;
        return nullptr;
    };
    std::map<std::string, std::size_t, std::less<>> node_ix;
    for (std::size_t i = 0; i < doc.nodes.size(); ++i) node_ix.emplace(doc.nodes[i].name, i);

    // The links, read once: every one a bus, every end a node of the document.
    struct Seg {
        std::string name;
        double rate = 0.0;
        std::vector<std::pair<std::size_t, std::string>> ends;  // node index, transmitter (may be "")
    };
    std::vector<Seg> segs;
    for (const Link& l : doc.links) {
        const LinkModel* lm = nullptr;
        for (const LinkModel& x : doc.link_models)
            if (x.name == l.link_model) lm = &x;
        if (lm == nullptr)
            return doc_fail("link '" + l.name + "': unknown link model '" + l.link_model + "'");
        if (lm->kind != LinkKind::Bus)
            return doc_fail("link '" + l.name + "': link model '" + l.link_model +
                            "' is not a bus; a point-to-point link between library devices is "
                            "process::Network::add_link, and a radio link has no object");
        std::string bus = l.name;
        if (const NamedValue* v = named(l.attrs, "bus"); v != nullptr && v->value.kind == ValueKind::String &&
                                                          !v->value.s.empty())
            bus = v->value.s;
        double rate = lm->rate_bps;
        if (const NamedValue* v = named(l.attrs, "data rate"); v != nullptr && v->value.kind == ValueKind::Double)
            rate = v->value.d;
        auto it = std::find_if(segs.begin(), segs.end(), [&bus](const Seg& s) { return s.name == bus; });
        if (it == segs.end()) {
            segs.push_back(Seg{bus, rate, {}});
            it = segs.end() - 1;
        } else if (it->rate != rate) {
            return doc_fail("link '" + l.name + "': bus '" + bus + "' is given two data rates");
        }
        for (const auto& [node, module] : {std::pair{l.a, l.a_module}, std::pair{l.b, l.b_module}}) {
            const auto n = node_ix.find(node);
            if (n == node_ix.end()) return doc_fail("link '" + l.name + "': unknown node '" + node + "'");
            // Each node is tapped onto a bus once (netmodel's rule, build_link's `tapped` set).
            if (std::any_of(it->ends.begin(), it->ends.end(), [&](const auto& e) { return e.first == n->second; }))
                continue;
            it->ends.emplace_back(n->second, module);
        }
    }

    // Partitions: a segment's nodes are one group, and so are the nodes a confinement constraint
    // of the registry joins (sim/docs/process.md 8.3c): every node holding a module of a model it
    // names. Then the groups are dealt round-robin in the order their first node appears.
    Groups groups(doc.nodes.size());
    for (const Seg& sg : segs)
        for (const auto& e : sg.ends) groups.join(sg.ends.front().first, e.first);
    std::vector<std::size_t> base_group(doc.nodes.size());
    for (std::size_t i = 0; i < doc.nodes.size(); ++i) base_group[i] = groups.find(i);
    std::vector<std::vector<std::string>> models_of_node(doc.nodes.size());
    std::vector<std::string> node_names(doc.nodes.size());
    for (std::size_t i = 0; i < doc.nodes.size(); ++i) {
        node_names[i] = doc.nodes[i].name;
        if (const NodeModel* nm = node_model(doc.nodes[i].node_model))
            models_of_node[i] = device_process_models(net.models(), *nm);
    }
    const process::ConfinementGroups confined = process::confinement_groups(net.models(), models_of_node);
    for (std::size_t i = 0; i < doc.nodes.size(); ++i) groups.join(confined.group[i], i);
    const std::uint32_t parts = std::max<std::uint32_t>(net.config().partitions, 1);
    const auto deal = [&](auto&& group_of) {
        std::map<std::size_t, kernel::PartitionId> group_part;
        std::vector<kernel::PartitionId> part(doc.nodes.size(), 0);
        for (std::size_t i = 0, next = 0; i < doc.nodes.size(); ++i) {
            auto [it, fresh] = group_part.emplace(group_of(i), static_cast<kernel::PartitionId>(next % parts));
            if (fresh) ++next;
            part[i] = it->second;
        }
        return part;
    };
    const std::vector<kernel::PartitionId> part_of = deal([&](std::size_t i) { return groups.find(i); });
    const auto distinct = [](const std::vector<kernel::PartitionId>& p) {
        return static_cast<std::uint32_t>(std::set<kernel::PartitionId>(p.begin(), p.end()).size());
    };

    NetworkInstance out;
    out.confinement_note = process::confinement_note(parts, distinct(deal([&](std::size_t i) { return base_group[i]; })),
                                                     distinct(part_of), confined, base_group, node_names);
    for (std::size_t i = 0; i < doc.nodes.size(); ++i) {
        const Node& node = doc.nodes[i];
        const NodeModel* nm = node_model(node.node_model);
        if (nm == nullptr)
            return doc_fail("node '" + node.name + "': unknown node model '" + node.node_model + "'");
        // Every `<module>.<attribute>` the node instance gives, onto the module before it is
        // built would be simpler, and impossible: the modules do not exist yet. So they are
        // checked here and written after.
        std::vector<std::pair<std::string, std::pair<std::string, process::AttrValue>>> writes;
        for (const NamedValue& nv : node.attrs) {
            const auto dot = nv.name.find('.');
            const std::string mod = dot == std::string::npos ? std::string{} : nv.name.substr(0, dot);
            if (std::none_of(nm->modules.begin(), nm->modules.end(), [&mod](const Module& m) { return m.name == mod; }))
                return doc_fail("node '" + node.name + "': attribute '" + nv.name + "' names no module of '" +
                                nm->name + "'");
            auto v = scalar(nv.value);
            if (!v) return doc_fail("node '" + node.name + "': attribute '" + nv.name + "' is not a scalar");
            writes.push_back({mod, {nv.name.substr(dot + 1), std::move(*v)}});
        }
        auto dev = instantiate_device(net, *nm, node.name, part_of[i]);
        if (!dev) return std::unexpected(dev.error());
        for (auto& [mod, kv] : writes) net.set_attr(dev->module(mod), kv.first, std::move(kv.second));
        out.devices.emplace_back(node.name, std::move(*dev));
    }
    for (const Seg& sg : segs) {
        if (!(sg.rate > 0.0)) return doc_fail("bus '" + sg.name + "': no data rate, on its links or its link model");
        auto seg = add_bus_segment(net, sg.name, sg.rate, part_of[sg.ends.front().first]);
        if (!seg) return std::unexpected(seg.error());
        for (const auto& [ix, tx_name] : sg.ends) {
            DeviceInstance& dev = out.devices[ix].second;
            std::string tx = tx_name;
            if (tx.empty()) {
                // The node's only untapped bus transmitter; more than one is ambiguous.
                std::vector<std::string> free;
                for (const auto& [t, r] : dev.bus_ports)
                    if (!net.tap_of(dev.module(t))) free.push_back(t);
                if (free.size() != 1)
                    return doc_fail("bus '" + sg.name + "': node '" + doc.nodes[ix].name + "' has " +
                                    std::to_string(free.size()) +
                                    " untapped bus transmitters; the link must name one (a_module / b_module)");
                tx = free.front();
            }
            if (auto r = attach_to_bus(net, *seg, dev, tx); !r) return std::unexpected(r.error());
        }
        out.buses.push_back(std::move(*seg));
    }
    return out;
}

}  // namespace netlab::model
