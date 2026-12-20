#pragma once
// The four facts sim/modules/refport/src/ref_ip_support.cpp needs from this module to satisfy the
// reference's own ip_higher_layer_proto_reg_sup.h and oms_tan.h against the ported
// ref/src/ip_encap_v4.pr.c. They are here, not in refport, so there is one protocol table in the
// product rather than two that can disagree.
#include <cstdint>
#include <string_view>

#include "netlab/process/types.hpp"

namespace netlab::ip::encap_support {

inline constexpr std::string_view kDgramFormat = "ip_dgram_v4";

// `IpT_Protocol_Type` by label and back. Both delegate to IpEncap's own spec-7.1 table.
std::int32_t protocol_number(std::string_view label);
const char* protocol_name(std::int32_t protocol);

// Whether a higher-layer protocol takes the InetT_Address form of the encapsulation ICIs
// (`inet_encap_req`/`inet_encap_ind`) rather than the IPv4 form (`ip_encap_req_v4`/
// `ip_encap_ind_v4`). In the reference this is which registration macro the protocol's own model
// uses; see ref_ip_support.cpp for the call sites that settle it.
bool inet_address_supported(std::string_view label);

// The stream pair carrying traffic between two modules of one node, as
// `oms_tan_neighbor_streams_find` reports it. Either index is left -1 when there is no stream that
// way. Returns whether at least one was found.
bool neighbour_streams(process::ObjId module, process::ObjId neighbour, std::int32_t& in_strm,
                       std::int32_t& out_strm);

}  // namespace netlab::ip::encap_support
