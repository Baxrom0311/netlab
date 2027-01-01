#pragma once
// A model file, run on the graph its process models are written for.
//
// WHY THIS EXISTS. There are two network graphs in this product and they are not two
// implementations of one idea:
//
//   * `netmodel::Network` is the exterior -- nodes, transmitters, receivers, point-to-point and
//     bus links, pipeline stages, radio. `netlab run` drives it.
//   * `process::Network` is the interior -- nodes, processor and queue modules, packet streams,
//     statistic wires, ICIs, attributes, statistics, the ODB. The 292-name `op_*` KP layer is
//     written against its object model, and so are 92 of this build's 96 process models.
//
// `netlab run` went only through the first, and an FSM process model is not a
// `netmodel::ProcessBehaviour`, so 92 models were listed by `netlab info` and refused by
// `netlab run` for want of a factory. The conclusion drawn from that in #231 -- that an adapter
// between the two behaviours was the missing piece -- is the wrong end of it. On this graph there
// is NO factory problem: `process::Network::add_module` resolves a module's process model through
// `net.models()`, the registry `register_all_process_models` fills
// (`process/src/network.cpp:62`). Nothing needs adapting; the run only needed pointing at the
// other graph.
//
// WHAT THIS DOES NOT DO. It does not merge the two graphs, and it is not a second `netlab run`.
// A model with links is a netmodel model and goes where it always went; a model with inter-node
// streams is a process model and comes here. The choice is derived from the model, never from a
// flag, so one file always runs one way. A model with both is refused by name rather than
// half-run: the two kinds of connectivity would need one graph, and that is the wave this round
// deliberately is not.
//
// Provenance: our own code.
#include <cstdint>
#include <expected>
#include <memory>
#include <string>
#include <vector>

#include "netlab/apps/config.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"

namespace netlab::registry {

// Which graph a model belongs on, decided by what the model contains.
enum class Graph : std::uint8_t {
    // No inter-node streams: links, transceivers and pipelines. `netmodel::instantiate`.
    Netmodel,
    // Inter-node streams and no links: processors, queues and packet streams. Here.
    Process,
    // Both. Refused: see the header comment.
    Both,
};

Graph graph_of(const model::Model& m);
std::string_view to_string(Graph g);

struct InstantiateOptions {
    std::uint64_t seed = 0;
    std::uint32_t partitions = 1;
    std::uint32_t threads = 1;
    // A module whose process model this build does not have becomes an error, unless this is set,
    // in which case it is recorded in `inert` and left out. Same contract as
    // `netmodel::InstantiateOptions::allow_missing_processes`, so `--allow-missing-processes`
    // means one thing whichever graph runs.
    bool allow_missing_processes = false;
};

struct InertModule {
    std::string node, module, process_model;
};

struct Instance {
    std::unique_ptr<process::Network> network;
    // objid of each node, in `model::Model::nodes` order.
    std::vector<process::ObjId> nodes;
    // Partitions the assignment really used; see the note on PARTITIONING below.
    std::uint32_t partitions = 1;
    std::size_t modules = 0;
    std::size_t streams = 0;
    std::size_t statwires = 0;
    // Every module left out because this build has no such process model. Never silent.
    std::vector<InertModule> inert;
    // Every refusal `register_all_process_models` reported while filling the registry.
    std::vector<std::string> registry_refusals;
    // One line when confinement made fewer partitions than the grouping by streams alone would
    // have, naming each constraint that did (process::confinement_note); empty otherwise.
    std::string confinement_note;
};

// Builds the network for `scenario` (empty = the first). The returned network is NOT run.
//
// PARTITIONING. Nodes are assigned round-robin over `opt.partitions` in `model::Model::nodes`
// order, which is a property of the file and not of the machine. A stream whose two nodes land in
// different partitions must have a positive delay -- that delay is the kernel's lookahead -- so
// one with a zero delay pins its two nodes together rather than being refused, and the effective
// partition count is reported in `distinct_partitions()`. That keeps a model's results identical
// for every requested partition count, which is the contract, instead of making a legal model
// unrunnable at --partitions 2. Likewise for confinement (sim/docs/process.md 8.3c): every node
// holding a module of a model one of the registry's constraints names shares one partition with
// the others it names, so a model that keeps network-wide state runs partitioned instead of being
// refused at its first invocation; `confinement_note` says when that cost partitions.
std::expected<Instance, std::string> instantiate(const model::Model& m, const std::string& scenario,
                                                const InstantiateOptions& opt, apps::EnvPtr env = nullptr);

}  // namespace netlab::registry
