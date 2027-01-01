#pragma once
// The two run stages of sim/tools/opnet/bulk_import.py's harness, as functions: the model ALONE in
// one processor module of a node of its own, and the model IN ITS NODE, a node built from a device
// document of the library that names it. harness_main.cpp calls them with the generated
// registration of the model under test; tests/test_bulk_node_stage.cpp (sim/modules/model) calls
// them with a model of its own, so the stage the census reports is the stage the test runs.
//
// PROVENANCE: ours. Nothing here is taken from the reference. It is a TOOL, not part of the
// product: header-only so that the harness stays one translation unit the tool compiles and links
// once per model.
//
// WHY THE SECOND STAGE. Run alone, a model that looks for a neighbour in its node at begsim finds
// none and ends the simulation: frms_fr_ipif_v3 wants exactly one IP process beside it, the Fibre
// Channel and UMTS Node-B models their own siblings. "Fails alone" is then a fact about the
// harness, not the model. In its node it meets the neighbours its device gives it.
//
// THE NODE. The devices that name the model come in the order bulk_import.py sorts them (fewest
// modules first, then by name), and the first that can be built is used. Every other module of it
// runs what the library and the registry give it: the product's own model, a landed reference
// model, or -- when nothing registers the name -- a STAND-IN that refuses by name: it stays
// blocked, and an interrupt reaching it is reported as an error naming the module and the model,
// because something then needed a module this product does not have. A device the mapping refuses
// (a transceiver we cannot realise; netlab/model/coverage.hpp) is skipped and named.
//
// THE STOP, ATTRIBUTED. An error or an op_sim_end is charged to the module that raised it: one
// running the model under test (its children included, they run in its module) is the model's own
// cause; a stand-in is a neighbour's refusal; any other module is a neighbour's own cause.
#include <algorithm>
#include <cstdint>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "netlab/apps/config.hpp"
#include "netlab/ethernet/shared.hpp"
#include "netlab/model/coverage.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/registry/all_models.hpp"
#include "netlab/wireless/device_radio.hpp"
#include "netlab/wireless/medium.hpp"

namespace netlab::bulk {

// `key value` lines of the harness's report: the harness prints them as "BULK key value".
using Say = std::function<void(const std::string& key, const std::string& value)>;
// Registers the model under test (and the models it creates) in `net` BEFORE the product's
// registry, so the names are its; false if any was refused (it has said why).
using Registrar = std::function<bool(process::Network&)>;

inline constexpr SimTime kRunFor = SimTime::from_ms(10);

inline std::string one_line(std::string s) {
    for (char& c : s)
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    return s;
}

// A module whose process model nothing registers, in a node built for the in-node stage.
class RefusedStandIn final : public process::Process {
public:
    explicit RefusedStandIn(std::string model) {
        def_.model = std::move(model);
        def_.initial = "refused";
        def_.states = {{"refused", false, "first", "wake", "a module the registry has no model for"}};
        def_.transitions = {{"refused", "refused", "", "", "tr_0"}};
    }
    const process::FsmDef& fsm() const override { return def_; }
    void bind(process::Binder& b) override {
        b.exec("first", &RefusedStandIn::first);
        b.exec("wake", &RefusedStandIn::wake);
    }

private:
    // A process with no begin-simulation interrupt is first invoked by whatever interrupt reaches
    // it, and that invocation runs the initial state's enter executives and blocks: the interrupt
    // is spent on starting the process, and an exit executive alone would never see it.
    void first() {
        if (started_) return;
        started_ = true;
        if (intrpt().type != process::IntrptType::BeginSim) wake();
    }
    void wake() {
        const process::Interrupt& in = intrpt();
        module().network().report(process::RunError{
            process::RunError::Kind::SimError, module().objid(),
            std::format("refused by name: no model '{}' is registered, and its module was sent an interrupt "
                        "(type {}, code {})",
                        def_.model, static_cast<int>(in.type), in.code),
            in.time});
    }
    process::FsmDef def_;
    bool started_ = false;
};

inline bool has_radio(const model::NodeModel& nm) {
    return std::any_of(nm.modules.begin(), nm.modules.end(),
                       [](const auto& m) { return model::medium_of(m) == model::Medium::Radio; });
}

// The product's registries, with the model under test first; radio formats before them for a
// device with radios, as the census case does (tests/test_device_coverage.cpp).
inline bool register_all(process::Network& net, const Registrar& reg, const std::shared_ptr<apps::AppsEnv>& env,
                         bool radio, std::size_t* product_models = nullptr) {
    if (radio && !refport::register_wlan_formats(net.formats()).has_value()) return false;
    if (!reg(net)) return false;
    const auto r = registry::register_all_process_models(net, env);
    if (product_models) *product_models = r.registered;
    return true;
}

// The module names of `nm` whose model nothing registers in `net`, by the model the document names.
inline std::vector<std::pair<std::string, std::string>> unregistered(const process::Network& net,
                                                                     const model::NodeModel& nm) {
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& m : nm.modules) {
        if (m.process_model.empty()) continue;
        const std::string runs = model::document_process_model(net.models(), m.process_model);
        if (net.models().find(runs) == nullptr) out.emplace_back(m.name, runs);
    }
    return out;
}

inline void add_standins(process::Network& net, const std::vector<std::pair<std::string, std::string>>& missing) {
    std::set<std::string> done;
    for (const auto& [mod, pm] : missing) {
        if (!done.insert(pm).second) continue;
        const std::string name = pm;
        (void)net.models().add(name, [name] { return std::unique_ptr<process::Process>(std::make_unique<RefusedStandIn>(name)); });
    }
}

// The first device of `devices` that can be built with stand-ins for what nothing registers, and
// what was skipped on the way, each with its first reason. nullptr if none.
struct NodeChoice {
    const model::NodeModel* device = nullptr;
    std::vector<std::pair<std::string, std::string>> standins;  // module, model
    std::vector<std::pair<std::string, std::string>> skipped;   // device, reason
    // A module of it runs a model the registry confines to one partition (finding K50).
    bool confined = false;
};
inline NodeChoice choose_device(const std::vector<const model::NodeModel*>& devices, const Registrar& reg) {
    NodeChoice out;
    for (const model::NodeModel* nm : devices) {
        process::Network probe({.seed = 1});
        auto env = std::make_shared<apps::AppsEnv>();
        if (!register_all(probe, reg, env, has_radio(*nm))) {
            out.skipped.emplace_back(nm->name, "the registry refused a name");
            continue;
        }
        const auto missing = unregistered(probe, *nm);
        model::AvailableModels have;
        for (std::string& n : probe.models().names()) have.insert(std::move(n));
        for (const auto& [mod, pm] : missing) have.insert(pm);
        const auto cov = model::device_coverage(*nm, have);
        if (!cov.unbuildable.empty()) {
            out.skipped.emplace_back(nm->name, cov.unbuildable.front());
            continue;
        }
        out.device = nm;
        out.standins = missing;
        for (const auto& m : nm->modules)
            if (!m.process_model.empty() &&
                probe.models().confined_to_one_partition(model::document_process_model(probe.models(), m.process_model)))
                out.confined = true;
        return out;
    }
    return out;
}

// One built node: the network's shared state and the device instance.
struct BuiltNode {
    std::unique_ptr<process::Network> net;
    std::unique_ptr<ethernet::EthShared> eth;
    std::unique_ptr<wireless::WirelessShared> air;
    std::vector<model::DeviceInstance> inst;
    std::string error;
};

// `copies` instances of `nm` in one network, copy i in partition `partition_of(i)`; radios on one
// medium in partition 0 (every radio shares its medium's partition).
inline BuiltNode build_node(const model::NodeModel& nm, const Registrar& reg, process::NetworkConfig cfg, int copies,
                            const std::function<kernel::PartitionId(int)>& partition_of,
                            std::size_t* product_models = nullptr) {
    BuiltNode b;
    b.net = std::make_unique<process::Network>(cfg);
    process::Network& net = *b.net;
    auto env = std::make_shared<apps::AppsEnv>();
    const bool radio = has_radio(nm);
    if (!register_all(net, reg, env, radio, product_models)) {
        b.error = "the registry refused a name";
        return b;
    }
    add_standins(net, unregistered(net, nm));
    b.eth = std::make_unique<ethernet::EthShared>();
    ethernet::EthShared::install(net, *b.eth);  // the hub and bridge models read it at init
    b.air = std::make_unique<wireless::WirelessShared>();
    std::optional<wireless::RadioMediumNode> medium;
    if (radio) {
        if (auto s = refport::install_wlan_stages(*b.air); !s) {
            b.error = "install_wlan_stages: " + s.error();
            return b;
        }
        net.set_sim_attr("WLAN Beacon Transmission Count", process::AttrValue{std::int64_t{-1}});
        auto m = wireless::add_radio_medium(net, *b.air);
        if (!m) {
            b.error = "add_radio_medium: " + m.error();
            return b;
        }
        medium = *m;
    }
    for (int i = 0; i < copies; ++i) {
        const std::string name = copies == 1 ? nm.name : std::format("{}_{}", nm.name, i);
        auto inst = model::instantiate_device(net, nm, name, radio ? 0 : partition_of(i));
        if (!inst) {
            b.error = "instantiate_device: " + inst.error().message;
            return b;
        }
        if (radio) {
            for (const auto& tx : nm.modules) {
                if (model::medium_of(tx) != model::Medium::Radio || tx.kind != model::ModuleKind::Transmitter) continue;
                std::string mac, rx;
                for (const auto& cn : nm.connections)
                    if (cn.kind == model::ConnKind::Stream && cn.dst_module == tx.name) mac = cn.src_module;
                for (const auto& cn : nm.connections)
                    for (const auto& m : nm.modules)
                        if (cn.kind == model::ConnKind::Stream && cn.dst_module == mac && cn.src_module == m.name &&
                            model::medium_of(m) == model::Medium::Radio)
                            rx = m.name;
                auto port = wireless::attach_to_radio_medium(net, *b.air, *medium, nm, *inst, tx.name, rx, {});
                if (!port) {
                    b.error = "attach_to_radio_medium: " + port.error();
                    return b;
                }
            }
        }
        b.inst.push_back(std::move(*inst));
    }
    return b;
}

// The modules of one device instance that run `model` (their document names it).
inline std::vector<process::ObjId> modules_running(const model::NodeModel& nm, const model::DeviceInstance& inst,
                                                   std::string_view model) {
    std::vector<process::ObjId> out;
    for (const auto& m : nm.modules)
        if (m.process_model == model) out.push_back(inst.module(m.name));
    return out;
}

inline void say_root(const Say& say, process::ProcessorModule* m, const std::string& prefix) {
    process::Process* p = m ? m->process(m->root()) : nullptr;
    say(prefix + "root-process", p ? "1" : "0");
    if (p == nullptr) return;
    const std::string state(p->engine().state_name());
    say(prefix + "state", state);
    bool forced = false;
    for (const auto& s : p->fsm().states)
        if (s.name == state) forced = s.forced;
    say(prefix + "state-forced", forced ? "1" : "0");
    say(prefix + "invocations", std::to_string(p->engine().invocations()));
    if (auto* rp = dynamic_cast<refport::RefProcess*>(p)) {
        say(prefix + "generated-calls", std::to_string(rp->generated_calls()));
        say(prefix + "generated-ends", std::to_string(rp->generated_ends()));
        for (const std::string& e : rp->driver_errors()) say(prefix + "driver-error", e);
    }
}

// ---- the model alone ---------------------------------------------------------------------------

inline int run_alone(const std::string& model, const Registrar& reg, const Say& say) {
    process::Network net({.seed = 1});
    say("model", model);
    if (!reg(net)) return 3;
    auto env = std::make_shared<apps::AppsEnv>();
    const auto r0 = registry::register_all_process_models(net, env);
    say("product-models", std::to_string(r0.registered));
    const process::ObjId node = *net.add_node("node0", 0);
    process::ModuleAttrs a;
    a.process_model = model;
    auto mod = net.add_module(node, "proc", process::ModuleKind::Processor, a);
    if (!mod) {
        say("add-module-failed", std::string(process::to_string(mod.error())));
        return 3;
    }
    say("phase", "run");
    const auto r = net.run_until(kRunFor, false);
    say("run-ok", r ? "1" : "0");
    if (!r) say("run-error", std::string(process::to_string(r.error())));
    for (const auto& e : net.errors()) say("error", std::format("{} {}", e.time.ps(), e.message));
    say("sim-ended", net.sim_ended() ? "1" : "0");
    if (net.sim_ended()) say("end-message", std::format("{} {}", net.end_time().ps(), net.end_message()));
    process::ProcessorModule* m = net.module(*mod);
    if (m == nullptr) {
        say("no-module", "");
        return 0;
    }
    auto* p = dynamic_cast<refport::RefProcess*>(m->process(m->root()));
    say("root-process", p ? "1" : "0");
    if (p != nullptr) {
        const std::string state(p->engine().state_name());
        say("state", state);
        bool forced = false;
        for (const auto& s : p->fsm().states)
            if (s.name == state) forced = s.forced;
        say("state-forced", forced ? "1" : "0");
        say("invocations", std::to_string(p->engine().invocations()));
        say("generated-calls", std::to_string(p->generated_calls()));
        say("generated-ends", std::to_string(p->generated_ends()));
        for (const std::string& e : p->driver_errors()) say("driver-error", e);
    }
    std::size_t written = 0;
    for (const auto& st : m->stats()) written += st.samples.size();
    say("stat-samples", std::to_string(written));
    say("live-processes", std::to_string(m->live_processes()));
    say("logs", std::to_string(net.logs().size()));
    say("done", "1");
    return 0;
}

// ---- the model in its node ---------------------------------------------------------------------

// Who raised an error or ended the run: "own", "neighbour-refusal" or "neighbour", the module's
// name within the device and the model it runs.
inline std::string charge(const process::Network& net, const model::NodeModel& nm, const model::DeviceInstance& inst,
                          const std::set<process::ObjId>& own,
                          const std::set<std::string>& standin_modules, process::ObjId module) {
    if (own.count(module)) {
        for (const auto& m : nm.modules)
            if (inst.module(m.name) == module) return std::format("own {} {}", m.name, m.process_model);
        return "own ? ?";
    }
    for (const auto& m : nm.modules)
        if (inst.module(m.name) == module)
            return std::format("{} {} {}", standin_modules.count(m.name) ? "neighbour-refusal" : "neighbour", m.name,
                               m.process_model.empty() ? "-" : m.process_model);
    (void)net;
    return "neighbour ? -";  // a module outside the device: the radio medium
}

inline int run_in_node(const std::string& model, const std::vector<const model::NodeModel*>& devices,
                       const Registrar& reg, const Say& say) {
    say("model", model);
    say("node-devices-offered", std::to_string(devices.size()));
    const NodeChoice choice = choose_device(devices, reg);
    for (const auto& [d, why] : choice.skipped) say("node-skipped", std::format("{}: {}", d, why));
    if (choice.device == nullptr) {
        say("node-no-device", devices.empty() ? "no device names it" : "every device that names it is refused");
        say("done", "1");
        return 0;
    }
    const model::NodeModel& nm = *choice.device;
    say("node-device", std::format("{} {}", nm.name, nm.modules.size()));
    std::set<std::string> standin_modules;
    for (const auto& [mod, pm] : choice.standins) {
        say("node-standin", std::format("{} {}", mod, pm));
        standin_modules.insert(mod);
    }
    std::size_t product = 0;
    BuiltNode b = build_node(nm, reg, {.seed = 1}, 1, [](int) { return kernel::PartitionId{0}; }, &product);
    say("product-models", std::to_string(product));
    if (!b.error.empty()) {
        say("node-build-failed", b.error);
        say("done", "1");
        return 0;
    }
    process::Network& net = *b.net;
    const auto mods = modules_running(nm, b.inst[0], model);
    const std::set<process::ObjId> own(mods.begin(), mods.end());
    say("node-modules", std::to_string(mods.size()));
    say("phase", "run");
    const auto r = net.run_until(kRunFor, false);
    say("run-ok", r ? "1" : "0");
    if (!r) say("run-error", std::string(process::to_string(r.error())));
    for (const auto& e : net.errors())
        say("node-error", std::format("{} {} {}", e.time.ps(), charge(net, nm, b.inst[0], own, standin_modules, e.module),
                                      e.message));
    say("sim-ended", net.sim_ended() ? "1" : "0");
    if (net.sim_ended())
        say("node-end", std::format("{} {} {}", net.end_time().ps(),
                                    charge(net, nm, b.inst[0], own, standin_modules, net.end_module()),
                                    net.end_message()));
    // Every module running the model: the first is reported as the alone stage reports its one,
    // and the rest only when they differ in how they stand.
    int i = 0;
    for (const process::ObjId id : mods) say_root(say, net.module(id), i++ == 0 ? "" : std::format("m{}-", i - 1));
    say("logs", std::to_string(net.logs().size()));
    say("done", "1");
    return 0;
}

// Everything a run produced, as text (the alone stage's det digest, harness_main.cpp).
inline std::string digest(process::Network& net) {
    std::string out;
    for (const auto& m : net.modules()) {
        out += std::format("module {}\n", m->hname());
        if (process::Process* p = m->process(m->root()))
            out += std::format("  state {} invocations {}\n", p->engine().state_name(), p->engine().invocations());
        for (const auto& st : m->stats()) {
            out += std::format("  stat {} [{}]\n", st.name, st.dim_index);
            for (const auto& sm : st.samples) out += std::format("    {} {}\n", sm.time.ps(), sm.value);
        }
        for (const auto& sc : m->scalars()) out += std::format("  scalar {} {}\n", sc.name, sc.value);
    }
    for (const std::string& name : net.global_stat_names()) {
        out += std::format("global {}\n", name);
        for (const auto& sm : net.global_stat(name)) out += std::format("  {} {}\n", sm.time.ps(), sm.value);
    }
    for (const std::string& line : net.logs()) out += std::format("log {}\n", line);
    for (const auto& e : net.errors()) out += std::format("error {} {}\n", e.time.ps(), e.message);
    if (net.sim_ended()) out += std::format("ended {} {}\n", net.end_time().ps(), net.end_message());
    return out;
}

inline std::uint64_t fnv1a(const std::string& s) {
    std::uint64_t h = 1469598103934665603ull;
    for (const char c : s) {
        h ^= static_cast<unsigned char>(c);
        h *= 1099511628211ull;
    }
    return h;
}

// The chosen device twice, on two partitions (one when the model reaches network-wide state or the
// device has radios), at `threads` threads: the run's digest.
inline std::string node_det_run(const model::NodeModel& nm, const Registrar& reg, bool one_partition,
                                std::uint32_t threads) {
    BuiltNode b = build_node(nm, reg, {.seed = 1, .partitions = 2, .threads = threads}, 2,
                             [one_partition](int i) { return kernel::PartitionId(one_partition ? 0 : i); });
    if (!b.error.empty()) return "build " + b.error;
    const auto r = b.net->run_until(kRunFor, false);
    return std::format("run {}\n", r ? "ok" : one_line(std::string(process::to_string(r.error())))) + digest(*b.net);
}

inline int node_det(const std::string& model, const std::vector<const model::NodeModel*>& devices,
                    const Registrar& reg, bool reaches_static_state, const Say& say) {
    say("model", model);
    const NodeChoice choice = choose_device(devices, reg);
    if (choice.device == nullptr) {
        say("node-no-device", "no device");
        say("done", "1");
        return 0;
    }
    const bool one = reaches_static_state || choice.confined || has_radio(*choice.device);
    say("det-partitions", !one ? "2"
                            : reaches_static_state ? "1 (static state)"
                            : choice.confined      ? "1 (a neighbour confined to one partition)"
                                                   : "1 (radio)");
    const std::string a = node_det_run(*choice.device, reg, one, 1);
    say("det-digest-1", std::format("{:016x} {} bytes", fnv1a(a), a.size()));
    const std::string c = node_det_run(*choice.device, reg, one, 2);
    say("det-digest-2", std::format("{:016x} {} bytes", fnv1a(c), c.size()));
    say("det-identical", a == c ? "1" : "0");
    if (a != c) {
        std::size_t i = 0;
        while (i < a.size() && i < c.size() && a[i] == c[i]) ++i;
        const std::size_t start = a.rfind('\n', i == 0 ? 0 : i - 1);
        const std::size_t s = start == std::string::npos ? 0 : start + 1;
        say("det-first-diff-1", a.substr(s, a.find('\n', s) - s));
        say("det-first-diff-2", c.substr(s, c.find('\n', s) - s));
    }
    say("done", "1");
    return 0;
}

}  // namespace netlab::bulk
