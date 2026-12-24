#pragma once
// One process on one module whose executives are a test's own closures, so that a reference
// procedure which needs a process context -- a statistic, a log handle, a scheduled call, the
// simulation time -- can be called from a test the way a model would call it.
//
// PROVENANCE: ours.
//
// The closures run on the kernel's thread: they RECORD and never assert. One partition, one
// thread, one script at a time (the script is a file-scope pointer for the length of the run).

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "netlab/process/models.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"

namespace netlab::refport::testing {

struct Script {
    std::function<void()> begin;   // the begsim invocation
    std::function<void()> intrpt;  // every later invocation, the endsim interrupt included
    // Every invocation of a child process the script creates with
    // op_pro_create ("test_script_child", ...), the first one included.
    std::function<void()> child;
    // Before the run: declare formats, statistics, attributes, more modules. `module` is the
    // script's own.
    std::function<void(process::Network&, process::ObjId node, process::ObjId module)> setup;
    // After the run, while the network still exists.
    std::function<void(process::Network&)> after;
    bool endsim = false;
    double seconds = 1.0;
    std::uint64_t seed = 1;
    std::uint32_t threads = 1;  // the network's thread count; its partitions stay at one
};

struct ScriptRun {
    std::vector<std::string> errors;
    std::vector<std::string> logs;
    process::ObjId node = process::kInvalidObjId;
    process::ObjId module = process::kInvalidObjId;
};

namespace detail {
inline const Script*& current_script() {
    static const Script* s = nullptr;
    return s;
}

class ScriptProcess final : public process::Process {
public:
    enum class Kind { Main, MainEndsim, Child };
    static const process::FsmDef& table(Kind kind) {
        static const auto make = [](Kind k) {
            const bool with_endsim = k == Kind::MainEndsim;
            process::FsmDef d;
            d.model = k == Kind::Child ? "test_script_child" : with_endsim ? "test_script_endsim" : "test_script";
            d.initial = "init";
            d.states = {{"init", false, "begin", "", "the script's begsim closure"},
                        {"wait", false, "intrpt", "", "the script's closure for every later interrupt"}};
            d.transitions = {{"init", "wait", "", "", "tr_0"}, {"wait", "wait", "", "", "tr_1"}};
            d.intrpts.begsim = true;
            d.intrpts.endsim = with_endsim;
            return d;
        };
        static const process::FsmDef plain = make(Kind::Main);
        static const process::FsmDef ending = make(Kind::MainEndsim);
        static const process::FsmDef child = make(Kind::Child);
        return kind == Kind::Child ? child : kind == Kind::MainEndsim ? ending : plain;
    }
    explicit ScriptProcess(Kind kind) : kind_(kind) {}
    const process::FsmDef& fsm() const override { return table(kind_); }
    void bind(process::Binder& b) override {
        b.exec("begin", &ScriptProcess::begin);
        b.exec("intrpt", &ScriptProcess::intrpt);
    }

private:
    void begin() {
        if (kind_ == Kind::Child) return child();
        if (current_script() && current_script()->begin) current_script()->begin();
    }
    void intrpt() {
        if (kind_ == Kind::Child) return child();
        if (current_script() && current_script()->intrpt) current_script()->intrpt();
    }
    void child() {
        if (current_script() && current_script()->child) current_script()->child();
    }
    Kind kind_;
};
}  // namespace detail

// Runs the script to completion. Returns the run's errors and its simulation log. A false return
// from Network::run_until is reported as an error line rather than thrown, so that a test states
// what it expected instead of dying in the harness.
inline ScriptRun run_script(const Script& script) {
    detail::current_script() = &script;
    ScriptRun out;
    {
        process::Network net({.seed = script.seed, .threads = script.threads});
        bool ok = static_cast<bool>(register_ref_models(net.models()));
        const std::string model = script.endsim ? "test_script_endsim" : "test_script";
        using Kind = detail::ScriptProcess::Kind;
        const Kind kind = script.endsim ? Kind::MainEndsim : Kind::Main;
        ok = ok && static_cast<bool>(net.models().add(model, [kind] {
            return std::unique_ptr<process::Process>(std::make_unique<detail::ScriptProcess>(kind));
        }));
        ok = ok && static_cast<bool>(net.models().add("test_script_child", [] {
            return std::unique_ptr<process::Process>(std::make_unique<detail::ScriptProcess>(Kind::Child));
        }));
        if (auto node = net.add_node("n"); ok && node) {
            out.node = *node;
            process::ModuleAttrs a;
            a.process_model = model;
            if (auto m = net.add_module(*node, "script", process::ModuleKind::Processor, a)) out.module = *m;
        }
        if (!ok || out.module == process::kInvalidObjId) {
            out.errors.emplace_back("script harness: could not build the network");
        } else {
            if (script.setup) script.setup(net, out.node, out.module);
            if (!net.run_until(SimTime::from_seconds(script.seconds)))
                out.errors.emplace_back("script harness: Network::run_until failed");
            for (const auto& e : net.errors()) out.errors.push_back(e.message);
            out.logs = net.logs();
            if (script.after) script.after(net);
        }
    }
    detail::current_script() = nullptr;
    return out;
}

}  // namespace netlab::refport::testing
