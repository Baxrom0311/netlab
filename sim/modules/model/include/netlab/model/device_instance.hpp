#pragma once
// Instantiating a reference device onto a process::Network.
//
// THE GAP THIS MAKES LOUD. `sim/modules/model/library/devices/` holds 401 of the reference's 404
// node models; between them their modules name 165 distinct process models. Nothing in this tree
// turned one of those documents into a running node, so a device could be *described* and not
// *instantiated*, and the distance between the two was latent: you found out one module at a time,
// or not at all. `instantiate_device` closes that: it reports EVERY module whose process model the
// registry does not hold, by device, by module and by model name, before it creates anything, and
// it creates nothing at all when any is missing. There is no partial node and no inert stand-in.
//
// WHAT IT DOES NOT DO, and why that is not hidden either. A device with transmitters or receivers
// is refused with `MissingTransceiverSupport`, because `process::Network` has no transmitter and
// no receiver object: our own ethernet builder runs a transceiver as a *processor* carrying a
// process model of its own (`eth_pt_tx`, `eth_bus_rx`, `wlan_radio_tx`), and which of those a
// library transmitter should become is a per-medium decision the library does not record. Guessing
// it from the family name would be an invention, so this refuses by name instead
// (sim/docs/node-models.md section 2a, definition D2).
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"

namespace netlab::model {

enum class DeviceErrc : std::uint8_t {
    MissingProcessModels,        // one or more modules name a model the registry does not hold
    MissingTransceiverSupport,   // the device has transmitters or receivers
    UnsupportedModuleKind,       // Generator / Sink / Other (an antenna is Other)
    Structure,                   // a connection names a module the device does not have
    Network,                     // process::Network refused a call
};

// One module whose process model is not in the registry.
struct MissingModel {
    std::string module;         // the module's name within the device
    std::string process_model;  // what it asks for
};

struct DeviceError {
    DeviceErrc code = DeviceErrc::MissingProcessModels;
    std::string device;
    std::string message;            // always names the device, and every missing model by name
    std::vector<MissingModel> missing;  // in module order, for MissingProcessModels
};

// Where each of the device's modules landed, so a test can drive it.
struct DeviceInstance {
    process::ObjId node = process::kInvalidObjId;
    // module name -> module ObjId, in name order.
    std::vector<std::pair<std::string, process::ObjId>> modules;
    process::ObjId module(std::string_view name) const;
};

// The device documents carry structure and no attribute values, and one value a node model gives
// its modules decides whether a ring of library devices works at all: every token-ring port of a
// bridge or switch promotes `MAC Parameters` as "Default (Switch)" (promiscuous), where the
// process model's own default is "Default (Host)". `library/devices/module_attr_presets.tsv`
// holds that choice per (device, module, attribute), read from the reference's .nd.m files by
// sim/tools/opnet/census/nd_mac_parameter_presets.py. This applies the table's text to loaded
// documents: each row becomes a string attribute `<attribute> preset` on the module, which
// instantiate_device copies onto the running module for the model's attribute declarer to read.
// Answers how many rows were applied, or the first row that names a device or module the
// documents do not hold.
std::expected<std::size_t, std::string> apply_module_attr_presets(std::vector<Model>& library,
                                                                  std::string_view tsv_text);

// Builds `nm` as one node of `net`, named `node_name` (its own name when empty). Every module,
// every packet stream and every statistic wire the document holds, or nothing.
std::expected<DeviceInstance, DeviceError> instantiate_device(process::Network& net, const NodeModel& nm,
                                                              std::string node_name = {});

}  // namespace netlab::model
