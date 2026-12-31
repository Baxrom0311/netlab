// Provenance: our own code. See include/netlab/registry/instantiate.hpp for why it exists.
#include "netlab/registry/instantiate.hpp"

#include <algorithm>
#include <map>
#include <numeric>
#include <set>
#include <variant>
#include <string_view>
#include <utility>

#include "netlab/netmodel/instantiate.hpp"
#include "netlab/process/confinement.hpp"
#include "netlab/registry/all_models.hpp"

namespace netlab::registry {
namespace {

using model::Value;
using model::ValueKind;

const model::NodeModel* find_node_model(const model::Model& m, std::string_view name) {
    for (const auto& nm : m.node_models)
        if (nm.name == name) return &nm;
    return nullptr;
}

const model::Scenario* pick_scenario(const model::Model& m, const std::string& name) {
    if (m.scenarios.empty()) return nullptr;
    if (name.empty()) return &m.scenarios.front();
    for (const auto& s : m.scenarios)
        if (s.name == name) return &s;
    return nullptr;
}

// WHERE A NODE IS, on the node object, under the names the reference's models read: `x position`
// and `y position` (the document's x and y, metres, sim/docs/netmodel.md 2.3), `altitude` (the
// node's attribute, else 0) and, for a node that moves, the compound `trajectory`, one row per
// waypoint with `time`, `x`, `y` and `altitude`. refport's op_ima_obj_pos_get reads these
// (refport/src/opnet_c_shim.cpp); netmodel builds its own Position and Trajectory from the same
// two document fields, so one document puts a node in one place on either graph.
std::expected<void, std::string> place_node(process::Network& net, process::ObjId n, const model::Model& m,
                                            const model::Node& node, const model::Scenario* sc) {
    net.set_attr(n, "x position", process::AttrValue{node.x});
    net.set_attr(n, "y position", process::AttrValue{node.y});
    double altitude = 0.0;
    if (auto v = netmodel::effective_node_attr(m, node, sc, "altitude")) {
        if (v->kind == ValueKind::Double) altitude = v->d;
        else if (v->kind == ValueKind::Int) altitude = static_cast<double>(v->i);
    }
    net.set_attr(n, "altitude", process::AttrValue{altitude});
    auto traj = netmodel::effective_node_attr(m, node, sc, "trajectory");
    if (!traj || traj->kind != ValueKind::List || traj->items.empty()) return {};
    auto c = net.add_compound(n, "trajectory");
    if (!c) return std::unexpected("node '" + node.name + "': cannot carry its trajectory");
    for (const Value& wp : traj->items) {
        if (wp.kind != ValueKind::Compound)
            return std::unexpected("node '" + node.name + "': trajectory entries must be compounds (time, x, y, altitude)");
        auto row = net.add_row(*c);
        if (!row) return std::unexpected("node '" + node.name + "': cannot carry its trajectory");
        for (const model::NamedValue& f : wp.fields) {
            double d = 0.0;
            if (f.value.kind == ValueKind::Double) d = f.value.d;
            else if (f.value.kind == ValueKind::Int) d = static_cast<double>(f.value.i);
            else return std::unexpected("node '" + node.name + "': trajectory fields must be numeric");
            net.set_attr(*row, f.name, process::AttrValue{d});
        }
    }
    return {};
}

// Does a value agree with the kind the process model declares for that attribute?
//
// WHY THIS IS CHECKED AT ALL. Several models declare an attribute whose value is a DISTRIBUTION
// STRING -- `simple_source`'s "Packet Interarrival Time" defaults to "constant (1.0)" -- and a
// model file that sets it to the number 0.01 instead sets a string attribute from a double. The
// model then reads no distribution, gets an interarrival of zero, and generates packets forever at
// one simulation time: an UNBOUNDED RUN rather than an error. Measured here on 2026-12-21 while
// testing this instantiator, which is how it was found.
//
// `process::AttrValue` is a variant, so the mismatch cannot be detected downstream: by the time
// the model reads it, a double where a string belongs is simply a double. The declared default is
// the only statement of intent available, so it is what the check compares against.
std::string_view kind_name(const process::AttrValue& v) {
    if (std::holds_alternative<std::int64_t>(v)) return "an integer";
    if (std::holds_alternative<double>(v)) return "a number";
    if (std::holds_alternative<std::string>(v)) return "a string";
    return "a compound";
}

bool kinds_agree(const process::AttrValue& declared, const process::AttrValue& given) {
    // A number for a number: int and double are interchangeable, which every attribute in this
    // product already relies on (`process::attr_as_double` reads either).
    const bool d_num = std::holds_alternative<std::int64_t>(declared) || std::holds_alternative<double>(declared);
    const bool g_num = std::holds_alternative<std::int64_t>(given) || std::holds_alternative<double>(given);
    if (d_num && g_num) return true;
    return declared.index() == given.index();
}

// A model::Value as the process layer's AttrValue. The process layer has four kinds -- int64,
// double, string and ObjId -- and a compound attribute is an object that exists only in a live
// network, so a Compound or List has no AttrValue: `write_compound` below makes the object.
std::optional<process::AttrValue> to_attr(const Value& v) {
    switch (v.kind) {
        case ValueKind::Int: return process::AttrValue{v.i};
        case ValueKind::Double: return process::AttrValue{v.d};
        case ValueKind::Bool: return process::AttrValue{static_cast<std::int64_t>(v.b ? 1 : 0)};
        case ValueKind::String: return process::AttrValue{v.s};
        default: return std::nullopt;
    }
}

// A Compound or List value, written as the objects the process layer keeps a compound attribute
// in -- the shape `ip::apply_config` and `op_ima_obj_attr_get` on a compound both use (spec 16 of
// sim/docs/spec-ip-icmp.md): a Compound is one compound object `name` under `owner` whose fields are
// its attributes; a List is one compound object `name` whose ROWS are its elements, each element a
// Compound whose fields are the row's attributes. Either may nest. A list of plain values (the
// device library's `ecc threshold`, a vector) has no such object and is skipped, as every
// Compound and List was until format minor 4 - and with them every configuration the IP layer
// reads. Anything deeper than the model format allows is refused.
bool rows_of_compounds(const Value& v) {
    return std::all_of(v.items.begin(), v.items.end(), [](const Value& e) { return e.kind == ValueKind::Compound; });
}

std::optional<std::string> write_compound(process::Network& net, process::ObjId owner, const std::string& name,
                                          const Value& v, const std::string& where, int depth = 0) {
    if (depth > model::kMaxValueDepth) return where + ": attribute '" + name + "' nests too deeply";
    auto fields = [&](process::ObjId obj, const std::vector<model::NamedValue>& fs) -> std::optional<std::string> {
        for (const model::NamedValue& f : fs) {
            if (f.value.kind == ValueKind::List && !rows_of_compounds(f.value)) {
                continue;
            } else if (f.value.kind == ValueKind::Compound || f.value.kind == ValueKind::List) {
                if (auto why = write_compound(net, obj, f.name, f.value, where, depth + 1)) return why;
            } else if (auto a = to_attr(f.value)) {
                net.set_attr(obj, f.name, *a);
            } else {
                return where + ": attribute '" + name + "' field '" + f.name + "' has a kind the process layer has no value for";
            }
        }
        return std::nullopt;
    };
    auto comp = net.add_compound(owner, name);
    if (!comp) return where + ": the engine refused compound attribute '" + name + "'";
    if (v.kind == ValueKind::Compound) return fields(*comp, v.fields);
    for (std::size_t i = 0; i < v.items.size(); ++i) {
        const Value& e = v.items[i];
        auto row = net.add_row(*comp);
        if (!row) return where + ": the engine refused row " + std::to_string(i) + " of attribute '" + name + "'";
        if (auto why = fields(*row, e.fields)) return why;
    }
    return std::nullopt;
}

// A stream's own attributes (format minor 4), e.g. IP's `ip addr index`: plain values only.
std::optional<std::string> write_stream_attrs(process::Network& net, process::ObjId strm,
                                              const std::vector<model::NamedValue>& attrs, const std::string& where) {
    for (const model::NamedValue& nv : attrs) {
        auto a = to_attr(nv.value);
        if (!a) return where + ": stream attribute '" + nv.name + "' is not a plain value (bool, int, double or string)";
        net.set_attr(strm, nv.name, *a);
    }
    return std::nullopt;
}

// ---- partitioning -----------------------------------------------------------------------------
// Nodes joined by a stream the kernel cannot carry across a partition boundary -- zero delay, or
// forced delivery -- must share one. They are grouped first and the groups are what gets assigned,
// so a legal model is never made unrunnable by asking for more partitions than it can take.
class Groups {
  public:
    explicit Groups(std::size_t n) : up_(n) { std::iota(up_.begin(), up_.end(), std::size_t{0}); }
    std::size_t find(std::size_t a) {
        while (up_[a] != a) a = up_[a] = up_[up_[a]];
        return a;
    }
    void join(std::size_t a, std::size_t b) {
        a = find(a);
        b = find(b);
        if (a != b) up_[b] = a;
    }

  private:
    std::vector<std::size_t> up_;
};

}  // namespace

Graph graph_of(const model::Model& m) {
    const bool links = !m.links.empty();
    const bool streams = !m.streams.empty();
    if (links && streams) return Graph::Both;
    if (streams) return Graph::Process;
    return Graph::Netmodel;
}

std::string_view to_string(Graph g) {
    switch (g) {
        case Graph::Netmodel: return "netmodel";
        case Graph::Process: return "process";
        case Graph::Both: return "both";
    }
    return "?";
}

std::expected<Instance, std::string> instantiate(const model::Model& m, const std::string& scenario,
                                                const InstantiateOptions& opt, apps::EnvPtr env) {
    if (graph_of(m) == Graph::Both)
        return std::unexpected(
            std::string("this model has both links and inter-node streams. A link is terminated by a "
                        "transmitter and a receiver on the netmodel graph; an inter-node stream joins "
                        "processors and queues on the process graph. Running both at once would need "
                        "the two graphs to be one, which they are not"));
    const model::Scenario* sc = pick_scenario(m, scenario);
    if (sc == nullptr && !scenario.empty())
        return std::unexpected("no scenario named '" + scenario + "'");

    // The network and its registry first: the layout below reads the registry's confinement
    // constraints, and nothing about the configuration depends on the layout.
    const std::uint32_t want = opt.partitions == 0 ? 1 : opt.partitions;
    process::NetworkConfig cfg;
    cfg.seed = opt.seed;
    cfg.partitions = want;
    cfg.threads = opt.threads == 0 ? 1 : opt.threads;
    Instance out;
    out.network = std::make_unique<process::Network>(cfg);
    process::Network& net = *out.network;
    // The registry IS the factory table on this graph; nothing is adapted. Refusals are carried
    // rather than dropped, because a refusal means a model is missing (#212).
    const RegisterResult reg = register_all_process_models(net, std::move(env));
    out.registry_refusals = reg.refusals;

    // Which partition each node goes in. Grouped first (see Groups above), then the groups are
    // handed out round-robin in the order their lowest-numbered node appears in the FILE, so the
    // assignment is a property of the model and never of the machine. Two rules group: a stream
    // the kernel cannot carry across a boundary, and a confinement constraint of the registry
    // (sim/docs/process.md 8.3c) - every node holding a module of a model it names, in one group.
    std::map<std::string, std::size_t, std::less<>> node_ix;
    for (std::size_t i = 0; i < m.nodes.size(); ++i) node_ix.emplace(m.nodes[i].name, i);
    Groups groups(m.nodes.size());
    for (const auto& st : m.streams) {
        auto a = node_ix.find(st.src_node);
        auto b = node_ix.find(st.dst_node);
        if (a == node_ix.end() || b == node_ix.end())
            return std::unexpected("stream '" + st.name + "' names a node this model does not have");
        if (st.delay.ps() == 0 || st.forced) groups.join(a->second, b->second);
    }
    std::vector<std::size_t> base_group(m.nodes.size());
    for (std::size_t i = 0; i < m.nodes.size(); ++i) base_group[i] = groups.find(i);
    std::vector<std::vector<std::string>> models_of_node(m.nodes.size());
    std::vector<std::string> node_names(m.nodes.size());
    for (std::size_t i = 0; i < m.nodes.size(); ++i) {
        node_names[i] = m.nodes[i].name;
        if (const model::NodeModel* nm = find_node_model(m, m.nodes[i].node_model))
            for (const model::Module& mo : nm->modules)
                if (net.models().find(mo.process_model) != nullptr) models_of_node[i].push_back(mo.process_model);
    }
    const process::ConfinementGroups confined = process::confinement_groups(net.models(), models_of_node);
    for (std::size_t i = 0; i < m.nodes.size(); ++i) groups.join(confined.group[i], i);
    auto deal = [&](auto&& group_of) {
        std::map<std::size_t, kernel::PartitionId> group_part;
        std::vector<kernel::PartitionId> part(m.nodes.size(), 0);
        std::uint32_t next = 0;
        for (std::size_t i = 0; i < m.nodes.size(); ++i) {
            auto [it, fresh] = group_part.emplace(group_of(i), static_cast<kernel::PartitionId>(next % want));
            if (fresh) ++next;
            part[i] = it->second;
        }
        return part;
    };
    const std::vector<kernel::PartitionId> part_of = deal([&](std::size_t i) { return groups.find(i); });
    auto distinct = [](const std::vector<kernel::PartitionId>& p) {
        return static_cast<std::uint32_t>(std::set<kernel::PartitionId>(p.begin(), p.end()).size());
    };
    // What the grouping really needed, which can be fewer than `want`.
    out.partitions = distinct(part_of);
    out.confinement_note =
        process::confinement_note(want, distinct(deal([&](std::size_t i) { return base_group[i]; })), out.partitions,
                                  confined, base_group, node_names);

    // Nodes and their modules.
    std::map<std::string, std::map<std::string, process::ObjId, std::less<>>, std::less<>> mods;
    out.nodes.reserve(m.nodes.size());
    for (std::size_t i = 0; i < m.nodes.size(); ++i) {
        const model::Node& node = m.nodes[i];
        const model::NodeModel* nm = find_node_model(m, node.node_model);
        if (nm == nullptr)
            return std::unexpected("node '" + node.name + "': unknown node model '" + node.node_model + "'");
        auto n = net.add_node(node.name, part_of[i]);
        if (!n) return std::unexpected("node '" + node.name + "' was refused by the engine");
        out.nodes.push_back(*n);
        if (auto placed = place_node(net, *n, m, node, sc); !placed) return std::unexpected(placed.error());
        for (const model::Module& mo : nm->modules) {
            if (mo.kind != model::ModuleKind::Processor && mo.kind != model::ModuleKind::Queue) {
                // A transceiver belongs to a link, and this graph has none. Named, not skipped.
                return std::unexpected("node '" + node.name + "' module '" + mo.name +
                                       "': the process graph has no transmitters or receivers, so a "
                                       "node model that carries one cannot run on it");
            }
            process::ModuleAttrs attrs;
            attrs.process_model = mo.process_model;
            if (net.models().find(mo.process_model) == nullptr) {
                if (!opt.allow_missing_processes)
                    return std::unexpected("node '" + node.name + "' module '" + mo.name +
                                           "': this build has no process model '" + mo.process_model + "'");
                out.inert.push_back(InertModule{node.name, mo.name, mo.process_model});
                continue;
            }
            const auto kind =
                mo.kind == model::ModuleKind::Queue ? process::ModuleKind::Queue : process::ModuleKind::Processor;
            auto id = net.add_module(*n, mo.name, kind, attrs);
            if (!id)
                return std::unexpected("node '" + node.name + "' module '" + mo.name + "' was refused by the engine");
            mods[node.name][mo.name] = *id;
            ++out.modules;
            // Attributes, in the precedence netmodel already defines: a scenario override, then
            // the node instance's own `<module>.<attr>`, then the node model's default for that
            // promoted name, then the module's own value in the node model. Shared with netmodel
            // rather than reimplemented, so one file means one thing on either graph.
            std::set<std::string> done;
            // The model's own declared attributes, read off a probe instance, so a value can be
            // checked against the kind the model expects before it is written.
            std::map<std::string, process::AttrValue, std::less<>> declared;
            if (const process::ProcessFactory* f = net.models().find(mo.process_model))
                if (std::unique_ptr<process::Process> probe = (*f)())
                    for (const process::AttrDef& d : probe->fsm().attributes)
                        declared.emplace(d.name, d.default_value);
            auto put = [&](const std::string& name, const process::AttrValue& a) -> std::optional<std::string> {
                auto d = declared.find(name);
                if (d != declared.end() && !kinds_agree(d->second, a))
                    return "node '" + node.name + "' module '" + mo.name + "': attribute '" + name +
                           "' is declared as " + std::string(kind_name(d->second)) +
                           " by process model '" + mo.process_model + "' and the model file gives " +
                           std::string(kind_name(a));
                net.set_attr(*id, name, a);
                return std::nullopt;
            };
            // A Compound or List value becomes the compound object the model reads (format minor
            // 3). A model that declares the attribute as a plain value does not get one, nor does a
            // list of plain values: both are skipped, as before (sim/docs/ns3dev.md, "A network
            // document").
            auto put_compound = [&](const std::string& name, const Value& v) -> std::optional<std::string> {
                auto d = declared.find(name);
                if (d != declared.end() && !std::holds_alternative<process::ObjId>(d->second)) return std::nullopt;
                if (v.kind == ValueKind::List && !rows_of_compounds(v)) return std::nullopt;
                return write_compound(net, *id, name, v, "node '" + node.name + "' module '" + mo.name + "'");
            };
            auto apply = [&](const std::string& name, const Value& v) -> std::optional<std::string> {
                if (v.kind == ValueKind::Compound || v.kind == ValueKind::List) return put_compound(name, v);
                if (auto a = to_attr(v)) return put(name, *a);
                return std::nullopt;
            };
            for (const model::NamedValue& nv : mo.attrs) {
                auto v = netmodel::effective_module_attr(m, node, mo, sc, nv.name);
                if (auto why = apply(nv.name, v ? *v : nv.value)) return std::unexpected(*why);
                done.insert(nv.name);
            }
            // Then anything the scenario or the node instance promotes that the module did not
            // list itself: an override naming an attribute the model declares but the file leaves
            // at its default has to reach the module too. The declared set comes off a probe
            // instance, which is how `cli_plugin.cpp` and `process::Network::add_module` both read
            // a model's own interface.
            if (const process::ProcessFactory* f = net.models().find(mo.process_model))
                if (std::unique_ptr<process::Process> probe = (*f)())
                    for (const process::AttrDef& d : probe->fsm().attributes) {
                        if (done.count(d.name) != 0) continue;
                        if (auto v = netmodel::effective_module_attr(m, node, mo, sc, d.name))
                            if (auto why = apply(d.name, *v)) return std::unexpected(*why);
                    }
        }
    }

    // Intra-node connections, from the node model.
    for (std::size_t i = 0; i < m.nodes.size(); ++i) {
        const model::Node& node = m.nodes[i];
        const model::NodeModel* nm = find_node_model(m, node.node_model);
        for (const model::Connection& c : nm->connections) {
            auto& byname = mods[node.name];
            auto a = byname.find(c.src_module);
            auto b = byname.find(c.dst_module);
            if (a == byname.end() || b == byname.end()) continue;  // an inert module's wires go too
            if (c.kind == model::ConnKind::Stream) {
                process::StreamAttrs sa{c.src_index, c.dst_index, SimTime{}, process::IntrptMethod::Scheduled};
                auto strm = net.add_stream(a->second, b->second, sa);
                if (!strm)
                    return std::unexpected("node '" + node.name + "' connection '" + c.name +
                                           "' was refused by the engine");
                if (auto why = write_stream_attrs(net, *strm, c.attrs, "node '" + node.name + "' connection '" + c.name + "'"))
                    return std::unexpected(*why);
                ++out.streams;
            } else {
                process::StatwireAttrs wa{c.src_stat, c.dst_index, SimTime{}, process::IntrptMethod::Scheduled, {}};
                if (!net.add_statwire(a->second, b->second, wa))
                    return std::unexpected("node '" + node.name + "' statistic wire '" + c.name +
                                           "' was refused by the engine");
                ++out.statwires;
            }
        }
    }

    // Inter-node streams: the thing minor 2 added.
    for (const model::Stream& st : m.streams) {
        auto sn = mods.find(st.src_node);
        auto dn = mods.find(st.dst_node);
        if (sn == mods.end() || dn == mods.end()) continue;
        auto a = sn->second.find(st.src_module);
        auto b = dn->second.find(st.dst_module);
        if (a == sn->second.end() || b == dn->second.end()) continue;  // inert endpoint
        process::StreamAttrs sa{st.src_index, st.dst_index, st.delay,
                                st.forced ? process::IntrptMethod::Forced : process::IntrptMethod::Scheduled};
        auto strm = net.add_stream(a->second, b->second, sa);
        if (!strm)
            return std::unexpected("stream '" + st.name + "' was refused by the engine: " + st.src_node + "." +
                                   st.src_module + " -> " + st.dst_node + "." + st.dst_module);
        if (auto why = write_stream_attrs(net, *strm, st.attrs, "stream '" + st.name + "'")) return std::unexpected(*why);
        ++out.streams;
    }

    if (sc != nullptr && sc->statistics_exhaustive) net.set_statistics_exhaustive(true);
    for (const model::StatSelection& s : sc != nullptr ? sc->statistics : std::vector<model::StatSelection>{}) {
        if (s.enabled) {
            net.request_statistic(s.scope, s.name);
        } else {
            net.suppress_statistic(s.scope, s.name);
        }
    }
    return out;
}

}  // namespace netlab::registry
