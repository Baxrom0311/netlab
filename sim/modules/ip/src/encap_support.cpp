#include "netlab/ip/encap_support.hpp"

#include "netlab/ip/processes.hpp"

namespace netlab::ip::encap_support {

using namespace netlab::process;
using namespace netlab::process::kp;

std::int32_t protocol_number(std::string_view label) { return IpEncap::protocol_number(label); }
const char* protocol_name(std::int32_t protocol) { return IpEncap::protocol_label(protocol); }

bool inet_address_supported(std::string_view label) {
    return label == "tcp" || label == "udp" || label == "ospf" || label == "isis";
}

bool neighbour_streams(ObjId module, ObjId neighbour, std::int32_t& in_strm, std::int32_t& out_strm) {
    in_strm = kPortNumInvalid;
    out_strm = kPortNumInvalid;
    const auto walk = [&](TopoAssoc dir, const char* index_attr, std::int32_t& out) {
        const int n = op_topo_assoc_count(module, dir, OPC_OBJTYPE_STRM).value_or(0);
        for (int k = 0; k < n; ++k) {
            auto strm = op_topo_assoc(module, dir, OPC_OBJTYPE_STRM, k);
            if (!strm) continue;
            if (op_topo_connect(*strm, module).value_or(kInvalidObjId) != neighbour) continue;
            if (auto index = op_ima_obj_attr_get_int32(*strm, index_attr)) {
                out = *index;
                return;
            }
        }
    };
    walk(OPC_TOPO_ASSOC_IN, "dest stream", in_strm);
    walk(OPC_TOPO_ASSOC_OUT, "src stream", out_strm);
    return in_strm != kPortNumInvalid || out_strm != kPortNumInvalid;
}

}  // namespace netlab::ip::encap_support
