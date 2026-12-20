#pragma once
// Device coverage: which of a node model's modules name a process model the product can supply,
// and which do not.
//
// WHY THIS EXISTS AND WHY IT IS REGISTRY-AGNOSTIC. The figure "N devices have a process model for
// every module" has been published twice from this tree with two different values (28 and 4) and
// neither statement said which registry it was counted against, so the two could not be compared.
// They were both right: see sim/docs/node-models.md section 2a, which states the four definitions
// and the registry each is measured against. This header is the arithmetic those definitions share
// and nothing else: it takes the set of model names that are available as an argument, so the
// caller says which registry it means and the answer carries that meaning with it.
//
// It is deliberately in `netlab_model`, next to the device library, and deliberately knows nothing
// about `process::ProcessModelRegistry` or `netmodel::ProcessRegistry` - there are two registries
// in this tree and a device's structure is the same whichever one is asked.
#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "netlab/model/model.hpp"

namespace netlab::model {

// The set of process-model names a registry holds. Ordered, never hashed: every list this header
// produces is walked in name order so that a census is a property of the data (CONTRACT.md).
using AvailableModels = std::set<std::string, std::less<>>;

// Every distinct non-empty `Module::process_model` of a node model, in name order. Transmitters,
// receivers and antennas carry no process model in the reference and contribute nothing here.
std::vector<std::string> required_process_models(const NodeModel& nm);

// Those of `required_process_models` that `have` does not hold, in name order. Empty means the
// device is MODEL-COMPLETE against `have` - which is not the same as instantiable; see
// `device_shape` below and sim/docs/node-models.md section 2a.
std::vector<std::string> missing_process_models(const NodeModel& nm, const AvailableModels& have);

// What a device's structure needs from a Network, beyond its process models. A device whose
// `transceivers` is non-zero cannot be built in a `process::Network` today, because that Network
// has no transmitter or receiver object: our own ethernet builder runs a transceiver as a
// processor with its own process model (`eth_pt_tx`), which is a mapping the library does not
// state and this module does not invent.
struct DeviceShape {
    std::size_t processors = 0;    // Processor + Queue: modules that name (or may name) a model
    std::size_t transceivers = 0;  // Transmitter + Receiver
    std::size_t others = 0;        // Generator, Sink, Other (antennas arrive as Other)
    std::size_t streams = 0;
    std::size_t statwires = 0;
};
DeviceShape device_shape(const NodeModel& nm);

// One device's standing against one registry.
struct DeviceCoverage {
    std::string name;
    std::vector<std::string> required;  // name order
    std::vector<std::string> missing;   // name order, a subset of `required`
    DeviceShape shape;

    // THE FOUR DEFINITIONS, each a predicate and each named in sim/docs/node-models.md 2a.
    // D0: the device names no process model at all, so it is covered by every registry including
    //     the empty one. The four configuration nodes are this and nothing else.
    bool module_less() const { return required.empty(); }
    // D1: every model it names is available. Vacuously true of a D0 device - which is exactly how
    //     the figure 4 arises from a registry that supplies none of the 165.
    bool model_complete() const { return missing.empty(); }
    // D2: D1 and the shape can be built in a process::Network as it stands today.
    bool buildable() const { return model_complete() && shape.transceivers == 0; }
};
DeviceCoverage device_coverage(const NodeModel& nm, const AvailableModels& have);

// The census of a whole library against one registry.
struct Census {
    std::size_t devices = 0;
    std::size_t module_less = 0;     // D0
    std::size_t model_complete = 0;  // D1, includes every D0
    std::size_t buildable = 0;       // D2, a subset of D1
    std::size_t partial = 0;         // some model available, some not
    std::size_t uncovered = 0;       // names at least one model, none of them available
    AvailableModels required_all;    // every distinct model the library names
    // How many devices each MISSING model blocks: the ranking that says what to port next. Counts
    // every device that names the model and does not have it, whether or not the device is one
    // model away from complete.
    std::map<std::string, std::size_t, std::less<>> missing_by_devices;
    std::vector<DeviceCoverage> per_device;  // in the order given

    // The ranking of `missing_by_devices`, most devices first and name order within a tie.
    std::vector<std::pair<std::string, std::size_t>> ranked_missing() const;
};
Census census(const std::vector<const NodeModel*>& devices, const AvailableModels& have);

}  // namespace netlab::model
