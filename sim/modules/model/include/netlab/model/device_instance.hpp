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
// TRANSCEIVERS. A library transmitter or receiver records its medium (`transceiver` = ptp, bus or
// radio; netlab/model/coverage.hpp), and becomes the transceiver model that medium names: a point
// one `eth_pt_tx` / `eth_pt_rx`, a bus one `eth_bus_tx` / `eth_bus_rx` (since 2026-12-23). A
// radio is refused by name. A device's transceivers are not joined to anything by
// instantiate_device: a point one by `process::Network::add_link`, a bus one by `attach_to_bus`
// below, and a network document does both through `instantiate_network`.
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <span>

#include "netlab/core/time.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"

namespace netlab::model {

enum class DeviceErrc : std::uint8_t {
    MissingProcessModels,        // one or more modules name a model the registry does not hold
    MissingTransceiverSupport,   // a transmitter or receiver we cannot realise (coverage.hpp)
    UnsupportedModuleKind,       // Generator / Sink / Other (an antenna is Other)
    Structure,                   // a connection names a module the device does not have
    Network,                     // process::Network refused a call
    Document,                    // a network document asks for something not built here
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

// A statistic wire of the device whose source is a BUS RECEIVER. Its carrier sense and collision
// state are the tap's, and the segment's medium computes them for every tap (ethernet/bus.hpp), so
// the wire cannot exist before the receiver is tapped: `attach_to_bus` makes it then, from the
// medium, and until then it is held here rather than built dead.
struct PendingBusWire {
    std::string rx_module;   // the bus receiver the document names as the wire's source
    std::string stat;        // `bus receiver.busy` or `bus receiver.collision status`
    std::string dst_module;
    int dest_index = 0;
    std::string name;        // the document's name for the connection
    process::StatwireTriggers triggers{};  // the document's, for the wire the tap will make
};

// Where each of the device's modules landed, so a test can drive it.
struct DeviceInstance {
    process::ObjId node = process::kInvalidObjId;
    // module name -> module ObjId, in name order.
    std::vector<std::pair<std::string, process::ObjId>> modules;
    // The bus receivers' wires, in document order; each is made once, by attach_to_bus.
    std::vector<PendingBusWire> bus_wires;
    // Each bus transmitter's port: the receiver the document pairs it with -- the one whose output
    // stream reaches the module feeding the transmitter -- by module name, in document order.
    // A transmitter with no such receiver pairs with "".
    std::vector<std::pair<std::string, std::string>> bus_ports;
    // The bus transceivers whose document states a `data rate`; the others take their bus's.
    std::vector<std::string> bus_rate_stated;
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

// The process model a document's module naming `name` runs: `ref:<name>` when `reg` holds it, the
// reference's own model registered beside one of ours under the bare name, and `name` otherwise.
// A device document is the reference's node model, so it runs the reference's model -- the rule
// the C shim's op_pro_create applies when reference code creates a model by name
// (sim/docs/process.md section 5). Which names it moves today is pinned by
// tests/test_wlan_devices.cpp.
std::string document_process_model(const process::ProcessModelRegistry& reg, std::string_view name);

// Builds `nm` as one node of `net`, named `node_name` (its own name when empty). Every module,
// every packet stream and every statistic wire the document holds, or nothing -- except a bus
// receiver's wires, which are held in `bus_wires` until it is tapped.
std::expected<DeviceInstance, DeviceError> instantiate_device(process::Network& net, const NodeModel& nm,
                                                              std::string node_name = {},
                                                              kernel::PartitionId partition = 0);

// ---- bus segments ------------------------------------------------------------------------------
//
// A bus link of the reference is an object (`LKBUS`) with taps (`LKTAP`) joining one transmitter
// and one receiver of a node to it, and its pipeline stages compute every tap's carrier and
// collision state. Here the computing is one `eth_bus_medium` process per segment, in a node of
// its own named after the bus, and the objects are `process::Network::add_bus` / `add_tap`
// (finding K88). A segment and everything tapped onto it share ONE partition.
struct BusSegment {
    std::string name;
    process::ObjId bus = process::kInvalidObjId;     // the LKBUS object
    process::ObjId node = process::kInvalidObjId;    // the medium's node
    process::ObjId medium = process::kInvalidObjId;  // eth_bus_medium
    double data_rate = 0.0;
    int taps = 0;                                    // the next tap's index
};

// The segment: its node, its medium and its bus object. `data_rate` in bits/sec, > 0.
std::expected<BusSegment, DeviceError> add_bus_segment(process::Network& net, std::string name, double data_rate,
                                                       kernel::PartitionId partition = 0);

// Taps one port of `dev` onto `seg`: the bus transmitter `tx_module` and the receiver the
// document pairs it with (DeviceInstance::bus_ports), each of which may be named and the other
// left out. Makes the two carrier streams (transmitter -> medium on input `tap`, medium -> receiver
// from output `tap`), the receiver's pending statistic wires from the medium, the tap object, and
// gives each transceiver whose document stated no `data rate` the bus's -- an unstated channel
// follows its link, as on a point link (Network::add_link). `offset` is the tap's distance from the
// bus origin, in seconds. Answers the tap's index. Refused, creating nothing, for a transceiver that
// is not a bus one of `dev`, one already tapped, or a node in another partition than the segment.
std::expected<int, DeviceError> attach_to_bus(process::Network& net, BusSegment& seg, DeviceInstance& dev,
                                              std::string_view tx_module, std::string_view rx_module = {},
                                              SimTime offset = {});

// ---- a network document ------------------------------------------------------------------------
//
// `doc.nodes`, each instantiated from its node model (the document's own `node_models` first,
// then `library`), with every node attribute named `<module>.<attribute>` written onto that
// module; and `doc.links` whose link model is a BUS, built the way netmodel reads the same
// document (netmodel/src/instantiate.cpp, build_link): the links that share a `bus` attribute --
// or, without one, a name -- are one segment, each of a link's two nodes is tapped onto it once,
// through the transmitter its `a_module` / `b_module` names or else the node's only untapped bus
// transmitter, and the segment's rate is the link's `data rate`, else its link model's.
//
// REFUSED BY NAME, building nothing further: a link that is not a bus (a point link between
// library devices is `Network::add_link`, and a radio link has no object), inter-node streams, a
// node attribute whose module is not in its node model or whose value is not a scalar.
//
// PARTITIONING. Nodes joined by a segment are one group, groups are dealt round-robin over the
// network's partitions in the order their first node appears in the document, and a segment's
// medium goes with its group. So a bridge between two segments puts both in one partition. The
// nodes a confinement constraint of the network's registry joins are one group too
// (sim/docs/process.md 8.3c): two segments of the reference's eth_mac_v2, which keeps network-wide
// state, share one partition instead of being refused at the first invocation.
struct NetworkInstance {
    std::vector<std::pair<std::string, DeviceInstance>> devices;  // `doc.nodes` order
    std::vector<BusSegment> buses;                                 // order of first appearance
    // One line when confinement gave fewer partitions than the segments alone would have
    // (process::confinement_note), for the caller to show before the run; empty otherwise.
    std::string confinement_note;
    const DeviceInstance* device(std::string_view name) const;
    const BusSegment* bus(std::string_view name) const;
};
std::expected<NetworkInstance, DeviceError> instantiate_network(process::Network& net, const Model& doc,
                                                                std::span<const NodeModel* const> library = {});

}  // namespace netlab::model
