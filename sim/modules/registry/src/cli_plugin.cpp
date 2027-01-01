// The CLI plugin: what `netlab info` knows about this build's process models.
//
// Before this, `netlab info` listed six process models -- three builtins, one test-fixture plugin
// and framerelay's two -- while process::ProcessModelRegistry held ninety. The two numbers were
// about two different registries and nothing in the product connected them, so the whole model
// library was invisible from the product's own interface.
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "netlab/process/json.hpp"
#include "netlab/registry/all_models.hpp"
#include "netlab/registry/instantiate.hpp"

namespace netlab::registry {
namespace {

using netlab::cli::ProcessModelInfo;
using netlab::cli::StatInfo;
using netlab::model::AttrDef;
using netlab::model::Value;
using netlab::model::ValueKind;

// process::AttrValue is variant<int64, double, string, ObjId>; ObjId values point at a compound
// attribute object, which exists only in a live network, so there is nothing to publish as a
// default for one and the kind is reported as Compound with no value of its own.
AttrDef attr_of(const process::AttrDef& a) {
    AttrDef d = AttrDef::make(a.name, ValueKind::Compound, Value::integer(0));
    if (const auto* i = std::get_if<std::int64_t>(&a.default_value)) {
        d = AttrDef::make(a.name, ValueKind::Int, Value::integer(*i));
    } else if (const auto* x = std::get_if<double>(&a.default_value)) {
        d = AttrDef::make(a.name, ValueKind::Double, Value::real(*x));
    } else if (const auto* s = std::get_if<std::string>(&a.default_value)) {
        d = AttrDef::make(a.name, ValueKind::String, Value::string(*s));
    }
    d.units = a.units;
    d.description = a.doc;
    d.promoted = true;
    return d;
}

}  // namespace

PublishResult publish_process_models(cli::Registry& r) {
    PublishResult out;
    // One scratch network: several entry points register packet formats and shared state as well
    // as models, and the FsmDef of a model is read off a probe instance the same way
    // process::Network::add_module reads its interrupt settings off one.
    auto net = std::make_unique<process::Network>(process::NetworkConfig{});
    (void)register_all_process_models(*net, nullptr);
    for (const std::string& name : net->models().names()) {
        if (r.find_process_model(name) != nullptr) {
            out.skipped.push_back(name);  // another plugin owns it; see the CMakeLists
            continue;
        }
        const process::ProcessFactory* f = net->models().find(name);
        if (f == nullptr) continue;  // cannot happen: the name came from this registry
        std::unique_ptr<process::Process> probe = (*f)();
        if (!probe) continue;
        const process::FsmDef& def = probe->fsm();
        ProcessModelInfo p;
        p.name = name;
        p.provider = "netlab_registry";
        p.description = def.doc.empty() ? "FSM process model on netlab::process (no factory: see netlab verify)"
                                        : def.doc;
        for (const process::AttrDef& a : def.attributes) p.attributes.push_back(attr_of(a));
        for (const process::StatDef& s : def.statistics)
            p.statistics.push_back(StatInfo{s.full_name(), "", s.doc});
        // Captured by value: the probe above is gone by the time --fsm asks, and a second probe is
        // what add_module would make anyway.
        p.fsm_json = [table = def] { return process::fsm_to_json(table); };
        // NO factory. The header says why, and `netlab verify` is where the consequence shows.
        if (r.add_process_model(std::move(p))) ++out.published;
    }
    return out;
}

}  // namespace netlab::registry

void netlab_register_registry(netlab::cli::Registry& r);

void netlab_register_registry(netlab::cli::Registry& r) {
    (void)netlab::registry::publish_process_models(r);
    // AND THE BUILDER FOR THE OTHER GRAPH. The models above are published without a
    // `netmodel::ProcessFactory`, which is right: an FSM process model is not a
    // `netmodel::ProcessBehaviour` and wrapping one in the other was refused by name in #231. What
    // was wrong was the conclusion that they were therefore unrunnable. On `process::Network`
    // there is no factory to supply - `add_module` resolves a module's process model through
    // `net.models()`, the registry `register_all_process_models` fills - so a model file made of
    // process models needed no adapter, only a run that goes to the graph they are written for.
    (void)r.set_process_instantiator(
        [](const netlab::model::Model& m,
           const netlab::cli::ProcessInstanceOptions& o) -> std::expected<netlab::cli::ProcessInstance, std::string> {
            netlab::registry::InstantiateOptions io;
            io.seed = o.seed;
            io.partitions = o.partitions;
            io.threads = o.threads;
            io.allow_missing_processes = o.allow_missing_processes;
            auto inst = netlab::registry::instantiate(m, o.scenario, io);
            if (!inst) return std::unexpected(inst.error());
            netlab::cli::ProcessInstance out;
            out.network = std::shared_ptr<netlab::process::Network>(std::move(inst->network));
            out.nodes = inst->nodes.size();
            out.partitions = inst->partitions;
            out.modules = inst->modules;
            out.streams = inst->streams;
            out.statwires = inst->statwires;
            for (const auto& i : inst->inert)
                out.inert.push_back(i.node + "." + i.module + " (" + i.process_model + ")");
            out.confinement_note = std::move(inst->confinement_note);
            return out;
        });
}
