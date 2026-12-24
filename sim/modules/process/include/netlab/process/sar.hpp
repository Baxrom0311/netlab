#pragma once
// Segmentation and reassembly buffers: the state behind the op_sar_* kernel procedures.
//
// What the reference does with them, from its own callers: `atm/ams_aal5_conn_v3.pr.c:247-290`
// inserts one CPCS PDU into a segmentation buffer and drains it into 384-bit cell payloads until
// op_sar_buf_size reports zero, marking the first and last cell as SOP and EOP;
// `:973-986` feeds the arriving cells into a reassembly buffer and takes the CPCS PDU back out
// with every field it had, nested payload included. `tcp/tcp_conn_v3.pr.c:1618` uses the source
// side as a byte stream instead: several SDUs in the buffer, segments of one MSS taken off the
// front, and acknowledged bits flushed from the head with op_sar_srcbuf_bits_flush.
//
// A segment is an ordinary packet of the format SarBuffer::kSegmentFormat, so it travels through
// the network like any other and op_sar_pk_is_segment recognises it by its format. It carries the
// PIECES it covers -- (sdu id, offset, bits, total) quadruples in a byte field charged nothing --
// and, for each piece that starts an SDU, the SDU packet itself in a numbered field. A reassembly
// buffer therefore holds the SDU from the first of its segments and counts bits until the SDU is
// whole; lose any segment and it never completes, which is what the reference's AAL5 reassembly
// does as well. The reference's own segment layout is in its kernel and is not readable, so this
// representation is ours.
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/packet/format.hpp"
#include "netlab/packet/packet.hpp"
#include "netlab/process/types.hpp"

namespace netlab::process {

enum class SarBufType : std::uint8_t { Segment, Reassembly, Resegment };

// Buffer options, a bitmask. PK_BNDRY and SEG_PAD are passed to op_sar_buf_create, FLUSH_TIMED and
// FLUSH_AUTO to op_sar_buf_options_set, which is how the library uses them: SEG_PAD by the two AAL
// layers (`ams_aal5_conn_v3.pr.c:625`, `ams_aal34_conn_v3.pr.c:1339`), PK_BNDRY by the application
// managers, whose segments must not span two application messages (`gna_ftp_cli.pr.c` and its
// siblings), and DEFAULT by TCP's three buffers (`tcp_conn_v3.pr.c:9214-9216`).
inline constexpr unsigned OPC_SAR_BUF_OPT_DEFAULT = 0u;
inline constexpr unsigned OPC_SAR_BUF_OPT_PK_BNDRY = 1u << 0;    // a segment never spans two SDUs
inline constexpr unsigned OPC_SAR_BUF_OPT_SEG_PAD = 1u << 1;     // a short segment is padded out
// The kernel's bits (p_sr_const.h:34-35): AUTO is 4 and TIMED is 8. They were the other way round
// here until finding K57, with a translation at the C boundary.
inline constexpr unsigned OPC_SAR_BUF_OPT_FLUSH_AUTO = 1u << 2;   // the expiry is checked on insert
inline constexpr unsigned OPC_SAR_BUF_OPT_FLUSH_TIMED = 1u << 3;  // partials expire after a timeout

// One range of bits of one inserted packet, as a segment carries it: what the reference's kernel
// calls a Sar_Bitrange. Its four properties are the kernel's own names (kernel_include/p_sr_type.h:45-54,
// OPC_SAR_BITRANGE_PROPERTY_LABEL / _STARTBIT / _COUNT / _PKSIZE) and the four arguments of its
// constructor (sar_prim_prototypes.h:39-41, `prim_sar_bitrange_create (start, count, total_size,
// label)`). What each VALUE is in the reference's kernel is not readable -- the kernel is a binary
// -- so the reading here is ours: `label` is the label op_sar_segbuf_pk_insert was given for the
// packet (0 when the caller gave 0), `start_bit` is counted from 0 at the packet's first bit,
// `count` is the bits of that packet this segment carries and `pk_size` is the packet's whole size.
struct SarBitrange {
    std::int64_t label = 0;
    std::int64_t start_bit = 0;
    std::int64_t count = 0;
    std::int64_t pk_size = 0;
    bool operator==(const SarBitrange&) const = default;
};

class SarBuffer {
public:
    // Field 0 of this format is the segment's own bit count, which nothing reads back: AAL5 writes
    // the cell's payload type over it (`ams_aal5_conn_v3.pr.c:292`,
    // `op_pk_fd_set (seg_pkptr, 0, OPC_FIELD_TYPE_INTEGER, payload_type, 0)`), so field 0 of a
    // segment belongs to the model and reassembly reads only `sar pieces`.
    static constexpr std::string_view kSegmentFormat = "netlab_sar_segment";
    // Numbered field carrying the SDU of the i-th piece of a segment. Outside any format, so it is
    // charged nothing and rides a copy (finding K7).
    static constexpr std::size_t kSduFieldBase = 2000;

    // The segment format, registered in `reg` on first use.
    static KpResult<std::shared_ptr<const packet::Format>> segment_format(packet::FormatRegistry& reg);
    static bool is_segment(const packet::Packet& pk);
    // The ranges a segment carries, in the order the segment was filled: one per packet it took
    // bits from. InvalidArgument for a packet that is not a segment.
    static KpResult<std::vector<SarBitrange>> bitranges(const packet::Packet& seg);

    SarBuffer(SarBufType type, unsigned options) : type_(type), options_(options) {}

    SarBufType type() const { return type_; }
    unsigned options() const { return options_; }
    void set_options(unsigned options, SimTime timeout) {
        options_ |= options;
        timeout_ = timeout;
    }
    bool destroyed() const { return destroyed_; }
    void destroy();

    // Bits still held: unsent bits on the source side, bits of incomplete SDUs plus whole SDUs
    // waiting on the reassembly side.
    std::uint64_t size_bits() const;

    // ---- source side ---------------------------------------------------------------------
    KpStatus pk_insert(packet::Packet pk, packet::PacketId id);
    // `peek` leaves the buffer untouched (op_sar_srcbuf_seg_access).
    KpResult<packet::Packet> seg_take(std::uint64_t bits, bool peek, const std::shared_ptr<const packet::Format>& fmt,
                                      packet::PacketIdGenerator& ids, SimTime now);
    // Discards `num_bits` from the head, starting at `first_bit`. A non-zero first_bit is
    // refused; see sar.cpp.
    KpStatus bits_flush(std::uint64_t first_bit, std::uint64_t num_bits);

    // ---- reassembly side -----------------------------------------------------------------
    KpStatus seg_insert(const packet::Packet& seg, SimTime now);
    std::size_t pk_count() const { return done_.size(); }
    KpResult<packet::Packet> pk_remove();
    // Drops every incomplete SDU whose first segment arrived more than `age` ago; an age of zero
    // drops all of them, which is what `atm/ams_aal34_conn_v3.pr.c:673` asks for.
    std::size_t pk_flush(SimTime age, SimTime now);

private:
    struct Sdu {
        packet::Packet pk;
        packet::PacketId id = 0;
        std::uint64_t label = 0;  // as the caller gave it, 0 included
        std::uint64_t total = 0;
        std::uint64_t consumed = 0;  // bits already handed out in segments
    };
    struct Partial {
        packet::PacketId id = 0;
        std::uint64_t total = 0;
        std::uint64_t have = 0;
        std::optional<packet::Packet> pk;
        SimTime first{};
    };
    void expire(SimTime now);

    SarBufType type_;
    unsigned options_ = 0;
    SimTime timeout_{};
    bool destroyed_ = false;
    std::deque<Sdu> src_;
    // Insertion order, never hashed: op_sar_rsmbuf_pk_remove hands packets back in completion
    // order and a flush walks the partials, so the order must be a property of the data.
    std::vector<Partial> rsm_;
    std::deque<packet::Packet> done_;
};

using Sbhandle = std::shared_ptr<SarBuffer>;

}  // namespace netlab::process
