#pragma once
// The label stack as it travels in the packet (spec-mpls.md section 4.4).
//
// The stack is a field of the IP datagram, not a packet type of its own: a labelled packet is an
// IP datagram whose "MPLS Shim Header" field is set. The field's size is 32 bits per entry, and
// it is *recomputed* (not incrementally adjusted) on every push, pop and swap, which is what
// `shim_set` does.
//
// The four bytes of one entry are the RFC 3032 layout (label 20 bits, EXP 3, S 1, TTL 8), which
// is exactly the 32 bits the reference model declares per entry. The S bit is the `selector`
// member the model never writes, so it is written as zero and read back into `selector` for
// completeness; "bottom of stack" is the end of the stack, as in the model.
#include <cstdint>
#include <optional>

#include "netlab/core/time.hpp"
#include "netlab/packet/packet.hpp"
#include "netlab/mpls/lib.hpp"

namespace netlab::mpls {

namespace field {
inline constexpr std::string_view shim_header = "MPLS Shim Header";
inline constexpr std::string_view mpls_info = "MPLS Info";
}  // namespace field

inline constexpr std::int32_t kMaxLabelValue = (1 << 20) - 1;

// Four bytes per entry, so the field's declared size is MplsC_Shim_Header_Size per label.
packet::Bytes shim_encode(const LabelStack& stack);
LabelStack shim_decode(const packet::Bytes& bytes);

// True when the packet carries a set shim-header field, i.e. it arrived labelled.
bool shim_present(const packet::Packet& pk);
// The stack the packet carries (empty when it carries none).
LabelStack shim_get(const packet::Packet& pk);
// Writes the stack back and resizes the packet: the own size becomes
// (own size without the stack) + 32 * depth.
bool shim_set(packet::Packet& pk, const LabelStack& stack);
// Removes the field and the 32 bits per entry it accounted for.
bool shim_remove(packet::Packet& pk);
// What a POP that empties the stack does instead, which is NOT a removal (finding M16). The
// reference frees the stack list in place and never calls the field's only writer
// (`mpls_mgr.pr.c:1701-1737`; writer at `:4336-4358`), so the field is left set at the size the
// last write gave it -- 32 bits, because the write before the emptying pop saw a depth of one.
// The packet that leaves the penultimate hop is therefore four bytes larger than the datagram
// that entered the domain, and that size rides with it for the rest of its life.
//
// Ours clears the stack so the next hop reads an unlabelled packet, and keeps the 32 bits. The
// reference's `op_pk_nfd_is_set` would ALSO read true at the next hop, which sends it into the
// labelled branch to dereference a freed list; that half is deliberately not reproduced, see the
// commit for M16.
bool shim_pop_to_empty(packet::Packet& pk);
// Number of entries the field currently holds.
std::size_t shim_depth(const packet::Packet& pk);

// "MPLS Info": the transmit timestamp the ingress writes and the egress reads to compute the LSP
// delay statistic.
bool mpls_info_set(packet::Packet& pk, SimTime tx_time);
std::optional<SimTime> mpls_info_get(const packet::Packet& pk);

}  // namespace netlab::mpls
