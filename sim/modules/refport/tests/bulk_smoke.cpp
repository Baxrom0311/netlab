// PROVENANCE: ours. See bulk_smoke.hpp.
#include "bulk_smoke.hpp"

#include <format>
#include <memory>

#include "netlab/apps/config.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/bulk_models.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/registry/all_models.hpp"

namespace netlab::refport::bulk_smoke {

namespace {

constexpr auto kRunFor = SimTime::from_ms(10);

void register_product(process::Network& net) {
    auto env = std::make_shared<apps::AppsEnv>();
    (void)registry::register_all_process_models(net, env);
}

}  // namespace

Alone run_alone(const std::string& model) {
    Alone out;
    process::Network net({.seed = 1});
    register_product(net);
    const process::ObjId node = *net.add_node("node0", 0);
    process::ModuleAttrs a;
    a.process_model = model;
    auto mod = net.add_module(node, "proc", process::ModuleKind::Processor, a);
    if (!mod) {
        out.errors.push_back("add_module: " + std::string(process::to_string(mod.error())));
        return out;
    }
    out.run_ok = net.run_until(kRunFor, false).has_value();
    for (const auto& e : net.errors()) out.errors.push_back(e.message);
    out.ended = net.sim_ended();
    process::ProcessorModule* m = net.module(*mod);
    if (m == nullptr) return out;
    if (auto* p = dynamic_cast<RefProcess*>(m->process(m->root()))) {
        out.state = std::string(p->engine().state_name());
        out.invocations = p->engine().invocations();
        out.driver_errors = p->driver_errors();
    }
    return out;
}

std::string digest(const std::string& model, std::uint32_t threads) {
    process::Network net({.seed = 1, .partitions = 2, .threads = threads});
    register_product(net);
    const kernel::PartitionId second = bulk_model_network_wide(model) ? 0 : 1;
    for (int i = 0; i < 2; ++i) {
        const process::ObjId node = *net.add_node(std::format("node{}", i), i == 0 ? 0 : second);
        process::ModuleAttrs a;
        a.process_model = model;
        if (!net.add_module(node, "proc", process::ModuleKind::Processor, a)) return "add_module refused";
    }
    std::string out = std::format("run {}\n", net.run_until(kRunFor, false) ? "ok" : "failed");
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

}  // namespace netlab::refport::bulk_smoke
