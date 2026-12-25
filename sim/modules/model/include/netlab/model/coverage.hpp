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

// ---- the transceiver mapping --------------------------------------------------------------
//
// CORRECTION, 2026-12-21. This header used to say that which process model a library transmitter
// becomes was "a mapping the library does not state". **That was wrong, and it was wrong by not
// looking.** Every one of the 9987 transmitter and receiver modules in the library carries a
// `transceiver` attribute whose value is `ptp`, `bus` or `radio` - the reference's own object kind
// (`OBJ_ND_PT_TX`, `OBJ_ND_BU_TX`, `OBJ_ND_RA_TX`), with **no** module missing it. The medium is in
// the document. The reference says the same from the other side, in its own words: of the 105
// pipeline stages in `~/opnet_std/pipeline_stages/`, `dpt_txdel.ps.c` opens "Default transmission
// delay model for pt-to-pt link Transceiver Pipeline", `dbu_txdel.ps.c` says "bus link" and
// `dra_txdel.ps.c` says "radio link" - three media, three values of the attribute, the same three,
// and every other prefix is a variant of one of them rather than a fourth. So the mapping below is
// read off the document, not inferred from which of our builders happens to exist, and not guessed
// from the family name.
//
// Our three transceiver model families are PIPELINES, not protocols, which is what makes the
// mapping sound, and the correspondence is line-for-line rather than thematic. `dpt_txdel` is five
// statements: take the transmitter channel's objid from the packet, read THAT CHANNEL's `data rate`
// attribute, divide the packet's total size by it, store the result as the transmission delay, and
// end the simulation by name if the attribute is missing. `PtpTransmitter::start_next` does the
// same arithmetic on the same attribute; `eth_pt_rx` carries `dpt_error`'s bit-error draw and
// `dpt_ecc`'s threshold comparison. So `eth_pt_tx`/`eth_pt_rx` are `dpt_txdel` + `dpt_propdel` +
// `dpt_error` + `dpt_ecc` under another name, with nothing ethernet-specific in them at all, and
// the `eth_` in the name is an accident of which module needed them first. A `ptp` transceiver on
// an ATM device wants the same pipeline: it is the LINK that differs, and a link is not a device.

enum class Medium : std::uint8_t {
    None,        // not a transceiver module
    Ptp,         // `transceiver` = "ptp"  - OBJ_ND_PT_TX/RX, the dpt_* pipeline
    Bus,         // `transceiver` = "bus"  - OBJ_ND_BU_TX/RX, the dbu_* pipeline
    Radio,       // `transceiver` = "radio"- OBJ_ND_RA_TX/RX, the dra_* pipeline
    Unrecorded,  // a transceiver module whose document does not say (none in the library today)
};
Medium medium_of(const Module& m);
// The module's `channel count`, or 0 when the document does not carry one.
std::int64_t channel_count(const Module& m);

// What a library transceiver becomes in a `process::Network`. `process_model` empty means the
// device is refused, and `refusal` then says why, by name. Refusing is the right answer wherever
// the document says something we cannot build: a device that becomes buildable on a guess reads as
// capability, which is worse than one that stays refused.
struct TransceiverModel {
    std::string process_model;
    std::string refusal;  // non-empty exactly when process_model is empty
};
TransceiverModel transceiver_model(const Module& m);
// The same, for a module of `nm`: a RADIO transceiver's pipeline is named by the MAC it serves,
// which only the device says. One channel serving wlan_dispatch or wlan_mac (wlan_radio_macs)
// becomes `wlan_radio_tx` / `wlan_radio_rx`, the wireless module's radios over its WLAN pipeline;
// any other radio is refused by its MAC's name. Every other module answers as above.
TransceiverModel transceiver_model(const NodeModel& nm, const Module& m);
std::vector<std::string> wlan_radio_macs();
// What wlan_radio_tx / wlan_radio_rx register, in name order.
std::vector<std::string> radio_transmitter_statistics();
std::vector<std::string> radio_receiver_statistics();

// The statistics our point-to-point transceiver models actually register, in name order. A
// statistic wire whose source is a transceiver names one of these after its channel prefix is
// stripped, or the wire would be built dead - `add_out_statwire` accepts a source statistic that
// matches nothing and the wire then carries no value, which is a silent no-op by any other name.
std::vector<std::string> ptp_transceiver_statistics();

// The statistic a transceiver-sourced statwire resolves to. The library spells it
// `[0].point-to-point receiver.busy`: the bracketed number is the CHANNEL, and every one of the
// 2929 transceiver-sourced wires in the library names channel 0. The prefix is stripped and the
// remainder must be a statistic the model registers; channel k must be one the transceiver
// declares (a point-to-point one may declare several, a bus or radio one here has one).
//
// A BUS transceiver's wires name `[0].bus transmitter.busy` (the transmitter's own, registered by
// `eth_bus_tx`) or `[0].bus receiver.busy` / `[0].bus receiver.collision status`, which are the
// tap's carrier and collision state and are computed by the segment's medium: `on_medium` says
// so, and the wire is made from the medium, with the tap's index appended to the name, when the
// receiver is tapped (`attach_to_bus` in device_instance.hpp).
struct StatwireSource {
    std::string stat;     // the name to give process::StatwireAttrs::src_stat
    std::string refusal;  // non-empty exactly when `stat` is empty
    bool on_medium = false;
    // process::StatwireAttrs::src_index: k for `[k].` on a point-to-point transceiver of several
    // channels with k > 0, whose channel k registers its statistics under the index k; -1 (none)
    // for channel 0.
    int index = -1;
};
// The statistics our bus transceivers' wires may name, in name order.
std::vector<std::string> bus_transmitter_statistics();
std::vector<std::string> bus_receiver_statistics();
StatwireSource transceiver_statwire_source(const Module& src, std::string_view src_stat);

// Every reason `nm`'s structure cannot be realised in a `process::Network`, in name order and
// without duplicates: one per transceiver, statistic wire or module kind. Empty means the whole
// structure maps. It says nothing about process models - that is `missing_process_models`.
std::vector<std::string> unbuildable_reasons(const NodeModel& nm);

// What a device's structure needs from a Network, beyond its process models.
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
    // Why the device cannot be built even where every model it NAMES is available: one entry per
    // transceiver, statistic wire or module kind the document describes and we cannot realise,
    // each naming the module or wire and the reason. Empty when the structure maps whole.
    std::vector<std::string> unbuildable;
    // The transceiver models the mapping adds to what the device's own modules name
    // (`eth_pt_tx`, `eth_pt_rx`), in name order. Empty when the device has no transceivers or
    // `unbuildable` is non-empty. Deliberately NOT part of `required`, so that D1 stays exactly
    // what sim/docs/node-models.md 2a published: "every model the device's MODULES name".
    std::vector<std::string> transceiver_models;

    // THE FOUR DEFINITIONS, each a predicate and each named in sim/docs/node-models.md 2a.
    // D0: the device names no process model at all, so it is covered by every registry including
    //     the empty one. The four configuration nodes are this and nothing else.
    bool module_less() const { return required.empty(); }
    // D1: every model it names is available. Vacuously true of a D0 device - which is exactly how
    //     the figure 4 arises from a registry that supplies none of the 165.
    bool model_complete() const { return missing.empty(); }
    // D2: D1 and the whole structure can be built in a process::Network as it stands today -
    //     every transceiver mapped to a registered model, every transceiver-sourced statistic
    //     wire resolving to a statistic that model registers, and no module of a kind the
    //     Network cannot host. `unbuildable` names each failure; it is never silently empty.
    bool buildable() const { return model_complete() && unbuildable.empty(); }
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
