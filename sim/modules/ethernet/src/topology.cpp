#include "netlab/ethernet/topology.hpp"

namespace netlab::ethernet {

using namespace process::kp;

std::vector<StreamRef> out_streams_of(ObjId module) {
    std::vector<StreamRef> out;
    auto m = op_kp_module_of(module);
    if (!m) return out;
    const auto& streams = (*m)->out_streams();
    for (std::size_t i = 0; i < streams.size(); ++i) {
        if (streams[i].dest_module == process::kInvalidObjId) continue;
        out.push_back(StreamRef{static_cast<int>(i), streams[i].dest_module, streams[i].dest_index});
    }
    return out;
}

std::vector<StreamRef> in_streams_of(ObjId module) {
    std::vector<StreamRef> out;
    auto m = op_kp_module_of(module);
    if (!m) return out;
    const auto& streams = (*m)->in_streams();
    for (std::size_t i = 0; i < streams.size(); ++i) {
        if (streams[i].src_module == process::kInvalidObjId) continue;
        out.push_back(StreamRef{static_cast<int>(i), streams[i].src_module, streams[i].src_index});
    }
    return out;
}

std::string transceiver_kind(ObjId module) {
    std::string v;
    if (auto r = op_ima_obj_attr_get(module, "transceiver", v); !r) return {};
    return v;
}

bool is_transceiver(ObjId module) { return !transceiver_kind(module).empty(); }

std::optional<StreamRef> out_stream_to_transceiver(ObjId module) {
    for (const StreamRef& s : out_streams_of(module))
        if (is_transceiver(s.module)) return s;
    return std::nullopt;
}

std::optional<StreamRef> in_stream_from_transceiver(ObjId module) {
    for (const StreamRef& s : in_streams_of(module))
        if (is_transceiver(s.module)) return s;
    return std::nullopt;
}

std::optional<StreamRef> out_stream_to_transceiver_channel0(ObjId module) {
    for (const StreamRef& s : out_streams_of(module))
        if (s.remote == 0 && is_transceiver(s.module)) return s;
    return out_stream_to_transceiver(module);
}

std::optional<StreamRef> in_stream_from_transceiver_channel0(ObjId module) {
    for (const StreamRef& s : in_streams_of(module))
        if (s.remote == 0 && is_transceiver(s.module)) return s;
    return in_stream_from_transceiver(module);
}

std::optional<StreamRef> out_stream_to_peer(ObjId module) {
    for (const StreamRef& s : out_streams_of(module))
        if (!is_transceiver(s.module)) return s;
    return std::nullopt;
}

std::optional<StreamRef> in_stream_from_peer(ObjId module) {
    for (const StreamRef& s : in_streams_of(module))
        if (!is_transceiver(s.module)) return s;
    return std::nullopt;
}

ObjId node_of(ObjId module) {
    auto p = op_id_parent(module);
    return p ? *p : process::kInvalidObjId;
}

bool node_has_protocol(ObjId node, std::string_view protocol) {
    auto* net = op_kp_network();
    if (!net || node == process::kInvalidObjId) return false;
    auto found = net->registry().discover(node, "", {{"protocol", process::AttrValue{std::string(protocol)}}});
    return !found.empty();
}

ObjId peer_receiver_of(ObjId transmitter) {
    std::int64_t v = -1;
    if (auto r = op_ima_obj_attr_get(transmitter, "peer rx", v); r && v >= 0) return static_cast<ObjId>(v);
    // No `peer rx`: that attribute is how THIS module's own builder joins two ports. A network
    // built with link objects (Network::add_link, finding K43) -- which is what the reference's
    // token-ring MAC walks -- says the same thing through the link: the receiver on it that is
    // not on the transmitter's node. More than one such receiver is a bus or a hub fan-out and is
    // not a point-to-point peer.
    auto m = op_kp_module();
    if (m == nullptr) return process::kInvalidObjId;
    const process::Network& net = m->network();
    const auto link = net.link_of(transmitter);
    if (!link) return process::kInvalidObjId;
    ObjId peer = process::kInvalidObjId;
    for (ObjId rx : net.associations(*link, process::TopoAssoc::Out, process::ObjType::PtRx)) {
        if (node_of(rx) == node_of(transmitter)) continue;
        if (peer != process::kInvalidObjId) return process::kInvalidObjId;
        peer = rx;
    }
    return peer;
}

SimTime link_delay_of(ObjId transceiver) {
    double own = 0.0;
    (void)op_ima_obj_attr_get(transceiver, "delay", own);
    auto m = op_kp_module();
    if (m == nullptr) return SimTime::from_seconds(own);
    const process::Network& net = m->network();
    const auto link = net.link_of(transceiver);
    if (!link) return SimTime::from_seconds(own);
    if (auto v = net.attr(*link, "delay"))
        if (const auto* d = std::get_if<double>(&*v)) return SimTime::from_seconds(*d);
    return SimTime::from_seconds(own);
}

ObjId module_behind_receiver(ObjId receiver) {
    if (receiver == process::kInvalidObjId) return process::kInvalidObjId;
    auto s = out_stream_to_peer(receiver);
    return s ? s->module : process::kInvalidObjId;
}

}  // namespace netlab::ethernet
