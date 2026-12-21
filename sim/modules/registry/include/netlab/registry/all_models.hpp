#pragma once
// THE ONE PLACE THE WHOLE BUILD'S PROCESS MODELS ARE REGISTERED.
//
// WHY IT EXISTS. Until this module there was no product-wide assembly of the process-model
// registry at all. Every protocol module published its own models from its own builder
// (EthBuilder, AtmBuilder, framerelay::Builder, wireless::builder each call their own
// register_models in a constructor), the validate cases called the two or three they needed, and
// the ONLY place where every entry point was called together was a test --
// model/tests/test_device_coverage.cpp::register_everything. So the figure that test publishes
// ("the registry holds 90 process models") was a property of that test's own list, and the product
// had no way to reach it. That is the finding this module closes: the list moves here, the test
// calls this, and the two cannot drift because there is only one of them.
//
// WHAT IT DOES NOT DO, and this is measured rather than asserted: registering a model into a
// `process::ProcessModelRegistry` does NOT make it reachable from `netlab run`. That path goes
// through `netmodel::ProcessRegistry`, which holds `netmodel::ProcessBehaviour` factories, and a
// `process::Process` is not one. See `netmodel_gap()` below, and sim/docs/cli.md.
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "netlab/apps/config.hpp"
#include "netlab/cli/registry.hpp"
#include "netlab/process/module.hpp"

namespace netlab::registry {

struct RegisterResult {
    // Names in `net.models()` after every entry point has been called.
    std::size_t registered = 0;
    // Every refusal, by entry point and message -- not just the first. A duplicate name is
    // REFUSED rather than replacing what is there, so a refusal means a model is missing, and
    // #212 is the record of what happens when one of them is allowed to hide the rest.
    std::vector<std::string> refusals;
};

// Registers every process model this build has into `net.models()` (and the packet formats and
// shared state several of them register at the same time, which is why it takes a Network and not
// a registry). `env` may be null: a fresh AppsEnv is made.
//
// ORDER MATTERS and getting it wrong silently loses models. ProcessModelRegistry::add REFUSES a
// duplicate rather than replacing it, so:
//   * refport goes FIRST, because `process::models::register_std_models` publishes `sink` and
//     ref/src/sink.pr.c is also published under that name; with refport anywhere after it,
//     `register_ref_models` reports the clash and the ported `ip_encap_v4` goes unregistered.
//   * udp goes before apps, because BOTH publish `tpal_v3`: udp REPORTS the clash and stops where
//     apps discards its own addition quietly and carries on, so udp first costs nothing and apps
//     first would cost udp's `tpal_intf_udp`.
// Both orderings were established by model/tests/test_device_coverage.cpp and are now here, with
// that test asserting the result rather than owning the list.
RegisterResult register_all_process_models(process::Network& net, apps::EnvPtr env = nullptr);

// The names, measured by building the registry rather than by listing them.
std::vector<std::string> process_model_names();

struct PublishResult {
    std::size_t published = 0;
    // Names another CLI plugin had already published, which this one leaves alone. A model's own
    // module knows more about it than this module's generic reading of its FsmDef does, and
    // cli::Registry refuses a duplicate and RECORDS it as a problem, so skipping is both more
    // faithful and quieter. tests/test_cli_plugin.cpp asserts what is in here.
    std::vector<std::string> skipped;
};

// Publishes every registered process model to a cli::Registry, so that `netlab info` lists it:
// the name, the attribute interface and the statistics its FsmDef declares, and the FSM table as
// JSON for `netlab info --fsm`.
//
// WITHOUT A FACTORY, on purpose. `cli::ProcessModelInfo::factory` is a
// `netmodel::ProcessFactory`, which returns a `netmodel::ProcessBehaviour`; these are
// `process::Process` FSM models and there is no adapter between the two. Supplying a factory that
// returned an inert ProcessBehaviour would make `netlab info` say `runnable: yes` for a model that
// does nothing, which is the plausible-zero this tree refuses everywhere else. So every model this
// publishes says `runnable: no`, `netlab verify` reports the missing factory per module, and
// `netlab run` refuses it -- which is the truthful state of affairs, and is now VISIBLE in the
// product's own output instead of only in a design document.
PublishResult publish_process_models(cli::Registry& r);

}  // namespace netlab::registry
