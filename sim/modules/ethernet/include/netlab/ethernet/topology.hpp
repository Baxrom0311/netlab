#pragma once
// Small topology helpers the Ethernet processes share: which module sits behind a stream, is a
// module a transceiver, what did a process publish in the registry. They are the equivalent of
// the `op_topo_*` walks the studied models do at initialisation.
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"

namespace netlab::ethernet {

using process::ObjId;

struct StreamRef {
    int index = -1;
    ObjId module = process::kInvalidObjId;
    int remote = -1;  // the stream's index at the other end (its dest / src index)
};

// Streams of `module` (by stream index); empty when the module is unknown.
std::vector<StreamRef> out_streams_of(ObjId module);
std::vector<StreamRef> in_streams_of(ObjId module);

// Value of the module attribute "transceiver" ("tx", "rx", "bus tx", "bus rx") or "".
std::string transceiver_kind(ObjId module);
bool is_transceiver(ObjId module);

// First out/in stream whose peer module is (not) a transceiver.
std::optional<StreamRef> out_stream_to_transceiver(ObjId module);
std::optional<StreamRef> in_stream_from_transceiver(ObjId module);
// The MAC's lower-layer streams as the reference's ethernet_mac_v2 chooses them
// (ethernet/ethernet_mac_v2.pr.c:824-834 and :849-858): the stream to a transceiver whose index
// there is 0 -- channel 0, the one channel the far end is sure to have -- and the stream from one
// whose index there is 0. With no such stream, the first to (from) a transceiver, as above.
std::optional<StreamRef> out_stream_to_transceiver_channel0(ObjId module);
std::optional<StreamRef> in_stream_from_transceiver_channel0(ObjId module);
std::optional<StreamRef> out_stream_to_peer(ObjId module);   // first non-transceiver peer
std::optional<StreamRef> in_stream_from_peer(ObjId module);

// Node of a module.
ObjId node_of(ObjId module);
// Does `node` host a process that published `protocol = <protocol>`?
bool node_has_protocol(ObjId node, std::string_view protocol);
// The far-end receiver of a transmitter ("peer rx"), or kInvalidObjId.
ObjId peer_receiver_of(ObjId transmitter);
// The propagation delay of the link a point-to-point transceiver is on: the link object's `delay`
// when the network joined it with one (Network::add_link - every network built from the device
// library), and otherwise the transceiver's own `delay`, which is what this module's builder
// writes. The reference's hub and MAC read it off the link (finding W54).
SimTime link_delay_of(ObjId transceiver);
// The module a receiver delivers to (its output stream 0 peer).
ObjId module_behind_receiver(ObjId receiver);

}  // namespace netlab::ethernet
