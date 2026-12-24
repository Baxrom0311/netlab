#pragma once
// A device document's radios on this product's radio medium.
//
// PROVENANCE: ours. The radio analogue of model::attach_to_bus (model/device_instance.hpp): a
// library device's radio transmitter and receiver are built by model::instantiate_device as the
// reference's RATX / RARX objects running `wlan_radio_tx` / `wlan_radio_rx` (the mapping is
// model::transceiver_model, coverage.hpp), and are useless until they are registered with a
// medium. In the reference the medium is no object at all: the radio pipeline's stages, named on
// each transceiver in the node model, find every receiver of the run. Here it is one
// `wlan_radio_medium` process and the shared state `WirelessShared`, which WlanBuilder sets up for
// the stations it builds and these two calls set up for a document's devices.
//
// It is its own target, netlab_wireless_devices, so that netlab_model and netlab_devices stay free
// of the wireless module and netlab_wireless free of the device library.
#include <cstddef>
#include <expected>
#include <string>
#include <string_view>

#include "netlab/kernel/event.hpp"
#include "netlab/model/device_instance.hpp"
#include "netlab/model/model.hpp"
#include "netlab/process/module.hpp"
#include "netlab/wireless/builder.hpp"
#include "netlab/wireless/medium.hpp"

namespace netlab::wireless {

// The medium of a run: `shared` installed in `net` and the `wlan_radio_medium` module in a node
// of its own, named `name`, in `partition`. The wireless process models must already be in the
// registry (wireless::register_models, or the product's registry). Once per network.
struct RadioMediumNode {
    process::ObjId node = process::kInvalidObjId;
    process::ObjId medium = process::kInvalidObjId;
    kernel::PartitionId partition = 0;
};
std::expected<RadioMediumNode, std::string> add_radio_medium(process::Network& net, WirelessShared& shared,
                                                         std::string name = "radio_medium",
                                                         kernel::PartitionId partition = 0);

// One radio port of `dev` (built from `nm`) on `medium`: the radio transmitter `tx_module` and the
// radio receiver `rx_module`, registered with `shared` with the radio fields of `opt` (position,
// trajectory, PHY, data rate, channel, power, reception threshold, modulation, noise figure, ecc
// threshold, antenna; register_station_radios). The MAC registered with them is the module the
// document feeds the transmitter from. Refused, registering nothing, for a module that is not a
// radio transmitter / receiver of `dev`, one already registered, or a device in another partition
// than the medium (every radio shares the medium's partition: a radio's receiver group is global).
struct RadioPort {
    process::ObjId tx = process::kInvalidObjId;
    process::ObjId rx = process::kInvalidObjId;
    process::ObjId mac = process::kInvalidObjId;
    std::size_t tx_radio = 0;
    std::size_t rx_radio = 0;
};
std::expected<RadioPort, std::string> attach_to_radio_medium(process::Network& net, WirelessShared& shared,
                                                             const RadioMediumNode& medium, const model::NodeModel& nm,
                                                             const model::DeviceInstance& dev,
                                                             std::string_view tx_module, std::string_view rx_module,
                                                             const StationOptions& opt);

}  // namespace netlab::wireless
