// The packet format and the ICI format the reference's igrp creates, declared for the product,
// and its one structure field.
// PROVENANCE: the code is ours; every field name, type, size, default and set flag is the
// reference's, read from igrp/igrp_message.pk.m and igrp/igrp_timer.ic.m of OPNET Modeler 14.5
// (the layout src/fddi_formats.cpp describes):
//   igrp_message  command              integer      4  no default  unset
//                 header               information  92            set
//                 routing information  structure    0  no default  unset
//   igrp_timer    dest_index  integer  -1
//                 route_index integer  -1
// igrp creates the packet at ref/src/igrp.pr.c:1193 and the ICI at :2060, :2108, :2126 and four
// sites more.
//
// What is ours, stated rather than hidden:
//   * `routing information` holds an IgrpT_Rte_Update_Set (ref/include/igrp.h:150-168): a count
//     and an array the model allocates, with its own copy and destroy procedures. A packet of this
//     product holds nothing opaque (struct_fields.hpp), so the field is a bytes field of declared
//     size 0 -- charged nothing, as the reference's 0 says; igrp sizes the packet itself with
//     op_pk_bulk_size_set (:1383, :1432) -- and the set takes the struct apart into it: per update
//     the destination, the five doubles and the hop count, in that order, each a fixed-width
//     big-endian word, so a copied packet carries the same bytes and two packets compare by
//     content. The get builds a new struct with op_prg_mem_alloc (src/igrp_struct.c, where the
//     reference's header is the layout's authority), which the model frees with its own destroy
//     procedure (igrp_rte_update_set_destroy, :2297-2322), and empties the field.
//   * `header` is `information` of 92 bits with no value: an integer here, 0 and set from creation,
//     that nothing reads -- a width that is not a whole number of bytes cannot be a bytes field --
//     as tr_formats.cpp does for ethernet's `preamble`.
#include <bit>
#include <cstdint>
#include <cstring>
#include <string_view>

#include "netlab/packet/format.hpp"
#include "netlab/packet/packet.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/refport/ref_process.hpp"
#include "struct_fields.hpp"

#include "igrp_struct.h"

namespace netlab::refport {
namespace {

namespace kp = netlab::process::kp;

constexpr std::size_t kUpdateBytes = 4 + 5 * 8 + 4;

void put_u32(packet::Bytes& b, std::uint32_t v) {
    for (int k = 3; k >= 0; --k) b.push_back(static_cast<std::byte>((v >> (8 * k)) & 0xFFu));
}
void put_u64(packet::Bytes& b, std::uint64_t v) {
    for (int k = 7; k >= 0; --k) b.push_back(static_cast<std::byte>((v >> (8 * k)) & 0xFFu));
}
std::uint32_t get_u32(const packet::Bytes& b, std::size_t at) {
    std::uint32_t v = 0;
    for (std::size_t k = 0; k < 4; ++k) v = (v << 8) | std::to_integer<std::uint32_t>(b[at + k]);
    return v;
}
std::uint64_t get_u64(const packet::Bytes& b, std::size_t at) {
    std::uint64_t v = 0;
    for (std::size_t k = 0; k < 8; ++k) v = (v << 8) | std::to_integer<std::uint64_t>(b[at + k]);
    return v;
}

bool store_updates(packet::Packet& pk, std::string_view field, const void* fdstruct) {
    const int n = netlab_igrp_updates_count(fdstruct);
    if (n < 0) return false;
    packet::Bytes b;
    b.reserve(static_cast<std::size_t>(n) * kUpdateBytes);
    for (int i = 0; i < n; ++i) {
        unsigned int dest = 0;
        double v[5] = {};
        int hops = 0;
        netlab_igrp_update_read(fdstruct, i, &dest, v, &hops);
        put_u32(b, dest);
        for (double d : v) put_u64(b, std::bit_cast<std::uint64_t>(d));
        put_u32(b, static_cast<std::uint32_t>(hops));
    }
    return pk.set_bytes(field, std::move(b)).has_value();
}

void* take_updates(packet::Packet& pk, std::string_view field) {
    auto set_now = kp::op_pk_nfd_is_set(pk, field);
    if (!set_now || !*set_now) return nullptr;
    auto b = pk.get_bytes(field);
    if (!b || b->size() % kUpdateBytes != 0) return nullptr;
    const int n = static_cast<int>(b->size() / kUpdateBytes);
    void* set = netlab_igrp_updates_create(n);
    for (int i = 0; i < n; ++i) {
        const std::size_t at = static_cast<std::size_t>(i) * kUpdateBytes;
        double v[5] = {};
        for (std::size_t k = 0; k < 5; ++k) v[k] = std::bit_cast<double>(get_u64(*b, at + 4 + 8 * k));
        netlab_igrp_update_write(set, i, get_u32(*b, at), v, static_cast<int>(get_u32(*b, at + 44)));
    }
    (void)kp::op_pk_nfd_strip(pk, field);
    return set;
}

}  // namespace

packet::Status register_igrp_formats(packet::FormatRegistry& reg) {
    using packet::FieldDef;
    using packet::FormatDef;
    packet::Status first;
    if (!reg.find("igrp_message")) {
        FormatDef msg;
        msg.name = "igrp_message";
        FieldDef header = FieldDef::int_("header", 92, 0);
        FieldDef info = FieldDef::bytes("routing information", 0);
        info.sizing = packet::FieldSizing::Declared;
        msg.fields = {FieldDef::int_("command", 4), header, info};
        if (auto r = reg.add_shared(std::move(msg)); !r) first = std::unexpected(r.error());
    }
    if (!reg.find("igrp_timer")) {
        FormatDef timer;
        timer.name = "igrp_timer";
        timer.fields = {FieldDef::int_("dest_index", 0, -1), FieldDef::int_("route_index", 0, -1)};
        if (auto r = reg.add_shared(std::move(timer)); !r && first) first = std::unexpected(r.error());
    }
    register_pk_struct_owned("igrp_message", "routing information", &store_updates, &take_updates);
    return first;
}

}  // namespace netlab::refport
