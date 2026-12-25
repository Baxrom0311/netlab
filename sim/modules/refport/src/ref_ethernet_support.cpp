// ref_ethernet_support.cpp -- the reference's ethernet_v2 `fields` structure over this product's
// own ethernet_v2 format.
//
// PROVENANCE: ours. Nothing here is copied from the reference. The structure, EthT_Frame_Fields,
// is the reference's own, from ../ref/include/ethernet_support.h (verbatim), and what each member
// means is read from ../ref/src/ethernet_support.ex.c and ../ref/src/llm_mac.pr.c.
//
// The reference's ethernet_v2 (ethernet/ethernet_v2.pk.m) has three fields: preamble, data, and
// `fields`, a structure of six members. This product's ethernet_v2 (ethernet/src/formats.cpp)
// carries those six as named fields of their own, plus `fields_set`, which is what our MAC tests
// where the reference would test whether the structure is set (ethernet/src/mac.cpp,
// accept_from_phys). So the structure is MATERIALISED (src/struct_fields.hpp): built from the
// named fields when the reference reads it, taken apart into them when it sets it, and nothing
// opaque is stored in the packet. A frame our MAC builds can be read by reference code and the
// other way round, which a stored StructRef would not give.
//
// Who uses it: ref/src/llm_mac.pr.c sets it (:3810-3827), reads it in place (:3553, access) and
// takes it (:4588, get, then frees it at :4606).

#include <cstdint>
#include <cstring>
#include <string_view>

#include "netlab/ethernet/formats.hpp"
#include "netlab/packet/packet.hpp"
#include "struct_fields.hpp"

extern "C" {
#include "opnet.h"
#include "ethernet_support.h"
}

namespace netlab::refport {
namespace {

namespace eth_fd = netlab::ethernet::eth_fd;

// The access form's storage is the materialiser's (struct_fields.hpp): one per thread, valid until
// the next access on the same thread. The get form copies out of it into a block the caller owns.
void* eth_fields_materialise(const packet::Packet& p, std::string_view) {
    static thread_local ::EthT_Frame_Fields held;
    // Not set: the reference's access and get of an unset structure fail, and its callers test that
    // (llm_mac.pr.c:4588 ends the run on it). Nothing plausible is made up.
    if (p.get_uint(eth_fd::kFieldsSet).value_or(0) == 0) return nullptr;
    std::memset(&held, 0, sizeof(held));
    held.dst_addr = p.get_int(eth_fd::kDstAddr).value_or(-1);
    held.src_addr = p.get_int(eth_fd::kSrcAddr).value_or(-1);
    held.type = static_cast<int>(p.get_int(eth_fd::kType).value_or(-1));
    held.fcs = static_cast<int>(p.get_uint(eth_fd::kFcs).value_or(0));
    held.last_sent_mac_id = static_cast<int>(p.get_int(eth_fd::kLastSentMacId).value_or(-1));
    held.submit_time = p.get_double(eth_fd::kSubmitTime).value_or(0.0);
    return &held;
}

// The set form. The frame's header size is then what our MAC gives a frame whose header it has
// written (refresh_frame_size: preamble 64 + fields 144, tag 32 more), and llm_mac.pr.c:3831-3837
// pads it from there as the reference pads its own.
bool eth_fields_store(packet::Packet& p, std::string_view, const void* fdstruct) {
    const auto* f = static_cast<const ::EthT_Frame_Fields*>(fdstruct);
    const bool ok = p.set_int(eth_fd::kDstAddr, f->dst_addr).has_value() &&
                    p.set_int(eth_fd::kSrcAddr, f->src_addr).has_value() &&
                    p.set_int(eth_fd::kType, f->type).has_value() &&
                    p.set_uint(eth_fd::kFcs, static_cast<std::uint32_t>(f->fcs)).has_value() &&
                    p.set_int(eth_fd::kLastSentMacId, f->last_sent_mac_id).has_value() &&
                    p.set_double(eth_fd::kSubmitTime, f->submit_time).has_value() &&
                    p.set_uint(eth_fd::kFieldsSet, 1).has_value();
    if (ok) netlab::ethernet::refresh_frame_size(p);
    return ok;
}

// The get form takes the structure out of the packet. The six values stay where they are, unread
// without the flag. The frame's size is NOT reduced by the structure's 144 bits: whether the
// reference's get reduces it is not measured, and the one caller destroys the frame before anything
// reads its size (llm_mac.pr.c:4678).
bool eth_fields_strip(packet::Packet& p, std::string_view) {
    return p.set_uint(eth_fd::kFieldsSet, 0).has_value();
}

const bool eth_fields_registered = [] {
    register_pk_struct(std::string(netlab::ethernet::fmt_name::kEthernetV2), "fields",
                       PkStructCrossing{&eth_fields_materialise, &eth_fields_store, &eth_fields_strip,
                                        sizeof(::EthT_Frame_Fields)});
    return true;
}();

}  // namespace

// Named by register_ref_models (src/refport_models.cpp), so that this file is linked wherever the
// ported models are: a static archive drops an object nothing refers to, and its registration
// with it.
bool ethernet_structs_registered() { return eth_fields_registered; }

}  // namespace netlab::refport
