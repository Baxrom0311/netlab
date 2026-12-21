// Encoding an OpenFlow 1.3 message back to bytes.
//
// The gate is a ROUND TRIP: encode(decode(bytes)) == bytes, byte for byte, over all 146 OpenFlow
// 1.3 vectors in sim/tools/openflow/vectors/. The interesting part of that gate is every place it
// cannot hold, and those are enumerated in sim/docs/openflow.md rather than normalised away.
//
// Two rules decide what this encoder emits, and both come from the specification rather than from
// convenience (OpenFlow Switch Specification 1.3.0, ONF TS-006):
//
//   PADDING IS EMITTED AS ZERO. The specification requires exactly that of the two padded regions
//   it describes in prose - ofp_match is "Exactly ((length + 7)/8*8 - length) (between 0 and 7)
//   bytes of all-zero bytes" (A.2.3.1) and ofp_action_set_field the same (A.2.5). For the plain
//   `uint8_t pad[N]` members it says only that "All structures are packed with padding and 8-byte
//   aligned" (A.1) and comments each one "/* Align to 64 bits. */", placing no requirement on the
//   value at all. There is NO clause anywhere in the document telling a receiver to ignore
//   padding, so a receiver that cares is not forbidden - which is why re-emitting zero over a
//   non-zero pad byte is reported as a divergence and not hidden.
//
//   LENGTH FIELDS ARE RECOMPUTED, never copied from the decode. A length is derived data. An
//   input whose length field disagrees with its own content therefore does not round-trip, and
//   that is this encoder being right rather than a defect - the round-trip test classifies those
//   separately.
//
// Order is preserved, because the specification does NOT leave it free. See encode_match below.
#ifndef NETLAB_OPENFLOW_ENCODE_HPP
#define NETLAB_OPENFLOW_ENCODE_HPP

#include <cstddef>
#include <span>
#include <vector>

#include "netlab/openflow/messages.hpp"

namespace netlab::openflow {

// How to order the OXM TLVs of a match on the wire.
//
// This is not a free choice. A.2.3.6: "An OXM TLV that has prerequisite restrictions must appear
// after the OXM TLVs for its prerequisites. Ordering of OXM TLVs within an OpenFlow match is not
// otherwise constrained." So the order is PARTIALLY constrained - "not otherwise" concedes the
// prerequisite rule - and an encoder that reordered freely could emit a match the specification
// forbids, for instance ipv4_src before the eth_type that licenses it.
enum class OxmOrder : std::uint8_t {
    // The order the bytes carried, as Match::wire_order recorded it. Required for a byte-exact
    // round trip, and safe by construction: the input satisfied the prerequisite rule or it would
    // not have been accepted by the peer that sent it.
    AsDecoded,
    // Ascending (class, field, has_mask) - the order Match::fields is held in. Used when a match
    // is built by hand rather than decoded. This is a valid prerequisite order for every basic
    // field, which is asserted from the specification's own prerequisite table in
    // tests/test_encode.cpp rather than taken on trust.
    //
    // IT IS NOT SAFE FOR A MATCH CONTAINING A NON-BASIC FIELD, and this was found by running the
    // round trip rather than by reading. 12 of the 16 corpus vectors whose wire order is not
    // ascending carry a Nicira class-0x0001 field after the basic fields; because the key puts
    // oxm_class in the high bits, 0x0001 sorts BEFORE 0x8000, so canonical order would hoist the
    // extension field above the basic fields it may depend on. A.2.3.6 says member fields set
    // their own prerequisites - "New match fields defined by members (in member classes or as
    // experimenter fields) may provide alternate prerequisites to already specified match fields"
    // - so an encoder that does not know them must not reorder across them. Canonical therefore
    // FALLS BACK to the decoded order whenever a non-basic field is present; see
    // canonical_order_is_safe.
    Canonical,
};

// Whether OxmOrder::Canonical may reorder this match: true only when every TLV is in the basic
// class, whose prerequisite relation the specification fixes and which ascending oxm_field is a
// topological order of.
bool canonical_order_is_safe(const Match& m);

// Encode a whole message. The header's length field is computed from the body that was produced,
// so it is correct by construction and `Message::header.length` is ignored.
std::vector<std::byte> encode(const Message& m, OxmOrder order = OxmOrder::AsDecoded);

// The pieces, exposed because the round-trip test drives them directly.
std::vector<std::byte> encode_match(const Match& m, OxmOrder order = OxmOrder::AsDecoded);
std::vector<std::byte> encode_oxm_tlv(const OxmTlv& t);
std::vector<std::byte> encode_action(const Action& a);
std::vector<std::byte> encode_instruction(const Instruction& i, OxmOrder order = OxmOrder::AsDecoded);

// The canonical length of a structure, which is what the encoder emits. Exposed so the round-trip
// test can say "the input's length field said X, the canonical length is Y" rather than only that
// the bytes differ.
std::uint16_t canonical_action_len(const Action& a);
std::uint16_t canonical_instruction_len(const Instruction& i);
std::uint16_t canonical_match_len(const Match& m);

}  // namespace netlab::openflow

#endif
