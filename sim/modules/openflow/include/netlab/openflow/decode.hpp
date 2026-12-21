// Decoding an OpenFlow 1.3 message from bytes.
//
// The gate on this code is sim/tools/openflow/vectors/: 260 vectors from Open vSwitch's own
// regression corpus and 105 from Ryu, both Apache-2.0, with the upstream commit and file digest
// recorded beside them. Nothing here is asserted that is not measured against those.
#ifndef NETLAB_OPENFLOW_DECODE_HPP
#define NETLAB_OPENFLOW_DECODE_HPP

#include <expected>
#include <span>

#include "netlab/openflow/messages.hpp"

namespace netlab::openflow {

// The framing rules, checked before any body. Separated out because the corpus's first five
// negative vectors are all framing and nothing else, and because a switch that cannot frame a
// message cannot even send a well-formed error about it.
//
//   empty input                     -> OFPBRC_BAD_LEN   ("OpenFlow message is empty")
//   fewer than 8 bytes              -> OFPBRC_BAD_LEN   (the header itself does not fit)
//   header.length < 8               -> OFPBRC_BAD_LEN   (a length that cannot include its header)
//   header.length > bytes.size()    -> OFPBRC_BAD_LEN   (truncated: the vector with length 52445
//                                                        in an 8-byte buffer)
//   header.length < bytes.size()    -> accepted, and `trailing` says how many bytes were ignored;
//                                      the specification makes a message self-delimiting, so the
//                                      rest of the buffer is the next message, not an error
//   version != 4                    -> OFPBRC_BAD_VERSION, reported WITH the header, so a caller
//                                      can still answer on the right xid
std::expected<Header, DecodeError> decode_header(std::span<const std::byte> bytes);

// `length` of the framed message and how much of the buffer it left unused.
struct Framing {
    Header header;
    std::span<const std::byte> message;   // exactly header.length bytes
    std::size_t trailing = 0;             // bytes after it in the buffer
};
std::expected<Framing, DecodeError> frame(std::span<const std::byte> bytes);

// Decode one message. `bytes` may hold more than one; only the first is decoded, and
// `consumed` - when given - is set to header.length so a caller can advance.
std::expected<Message, DecodeError> decode(std::span<const std::byte> bytes, std::size_t* consumed = nullptr);

// The pieces, exposed because the corpus exercises them directly and because a flow table needs
// to parse a match out of a FLOW_MOD it was handed as bytes.
std::expected<Match, DecodeError> decode_match(Reader& r);
std::expected<std::vector<Action>, DecodeError> decode_actions(Reader& r);
std::expected<std::vector<Instruction>, DecodeError> decode_instructions(Reader& r);
std::expected<OxmTlv, DecodeError> decode_oxm_tlv(Reader& r);

}  // namespace netlab::openflow

#endif
