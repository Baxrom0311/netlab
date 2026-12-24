#include "netlab/process/sar.hpp"

#include <algorithm>
#include <cstring>

namespace netlab::process {

namespace {
// One piece of an SDU as a segment carries it. Five big-endian 64-bit numbers, so a segment's
// piece list is a byte string whose length is a multiple of this and whose contents do not depend
// on the host's byte order.
constexpr std::size_t kPieceBytes = 40;

struct Piece {
    packet::PacketId id = 0;
    std::uint64_t offset = 0;
    std::uint64_t bits = 0;
    std::uint64_t total = 0;
    // The label the SDU was inserted with. `id` is what reassembly matches on, and is the packet's
    // own id when the caller's label was 0; the label is kept beside it for op_sar_seg_bitrange_list_get.
    std::uint64_t label = 0;
};

void put_u64(std::byte* p, std::uint64_t v) {
    for (int i = 0; i < 8; ++i) p[i] = static_cast<std::byte>((v >> (56 - 8 * i)) & 0xFFu);
}
std::uint64_t get_u64(const std::byte* p) {
    std::uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v = (v << 8) | static_cast<std::uint64_t>(p[i]);
    return v;
}

packet::Bytes encode(const std::vector<Piece>& pieces) {
    packet::Bytes out(pieces.size() * kPieceBytes);
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        std::byte* p = out.data() + i * kPieceBytes;
        put_u64(p, pieces[i].id);
        put_u64(p + 8, pieces[i].offset);
        put_u64(p + 16, pieces[i].bits);
        put_u64(p + 24, pieces[i].total);
        put_u64(p + 32, pieces[i].label);
    }
    return out;
}

std::vector<Piece> decode(const packet::Bytes& in) {
    std::vector<Piece> out;
    out.reserve(in.size() / kPieceBytes);
    for (std::size_t i = 0; i + kPieceBytes <= in.size(); i += kPieceBytes) {
        const std::byte* p = in.data() + i;
        out.push_back(Piece{get_u64(p), get_u64(p + 8), get_u64(p + 16), get_u64(p + 24), get_u64(p + 32)});
    }
    return out;
}
}  // namespace

KpResult<std::shared_ptr<const packet::Format>> SarBuffer::segment_format(packet::FormatRegistry& reg) {
    auto f = reg.add_shared(packet::FormatDef{
        std::string(kSegmentFormat),
        {packet::FieldDef::uint_("sar bits", 0), packet::FieldDef::bytes_pseudo("sar pieces")}});
    if (!f) return kp_fail(KpError::InvalidFormat);
    return *f;
}

bool SarBuffer::is_segment(const packet::Packet& pk) {
    return pk.valid() && pk.format() && pk.format()->name() == kSegmentFormat;
}

KpResult<std::vector<SarBitrange>> SarBuffer::bitranges(const packet::Packet& seg) {
    if (!is_segment(seg)) return kp_fail(KpError::InvalidArgument);
    auto raw = seg.get_bytes("sar pieces");
    if (!raw) return kp_fail(KpError::InvalidFormat);
    std::vector<SarBitrange> out;
    for (const Piece& p : decode(*raw))
        out.push_back(SarBitrange{static_cast<std::int64_t>(p.label), static_cast<std::int64_t>(p.offset),
                                  static_cast<std::int64_t>(p.bits), static_cast<std::int64_t>(p.total)});
    return out;
}

void SarBuffer::destroy() {
    destroyed_ = true;
    src_.clear();
    rsm_.clear();
    done_.clear();
}

std::uint64_t SarBuffer::size_bits() const {
    std::uint64_t n = 0;
    for (const Sdu& s : src_) n += s.total - s.consumed;
    for (const Partial& p : rsm_) n += p.have;
    for (const packet::Packet& p : done_) n += p.size_bits();
    return n;
}

KpStatus SarBuffer::pk_insert(packet::Packet pk, packet::PacketId id) {
    if (destroyed_) return kp_fail(KpError::InvalidHandle);
    if (!pk.valid()) return kp_fail(KpError::InvalidArgument);
    const std::uint64_t total = pk.size_bits();
    if (total == 0) return kp_fail(KpError::InvalidArgument);
    // The library passes 0 at every call site but one, where it passes op_pk_id of the packet it
    // is inserting; 0 therefore means "the packet's own id".
    const packet::PacketId sdu_id = id != 0 ? id : pk.id();
    src_.push_back(Sdu{std::move(pk), sdu_id, id, total, 0});
    return {};
}

KpResult<packet::Packet> SarBuffer::seg_take(std::uint64_t bits, bool peek,
                                             const std::shared_ptr<const packet::Format>& fmt,
                                             packet::PacketIdGenerator& ids, SimTime now) {
    if (destroyed_) return kp_fail(KpError::InvalidHandle);
    if (bits == 0) return kp_fail(KpError::InvalidArgument);
    if (src_.empty()) return kp_fail(KpError::NotFound);

    std::vector<Piece> pieces;
    std::vector<std::pair<std::size_t, std::uint64_t>> advanced;  // (index, bits taken)
    std::uint64_t remaining = bits;
    for (std::size_t i = 0; i < src_.size() && remaining > 0; ++i) {
        const Sdu& s = src_[i];
        const std::uint64_t avail = s.total - s.consumed;
        if (avail == 0) continue;
        const std::uint64_t take = std::min(avail, remaining);
        pieces.push_back(Piece{s.id, s.consumed, take, s.total, s.label});
        advanced.emplace_back(i, take);
        remaining -= take;
        // A segment stops at the SDU boundary when the buffer was created with PK_BNDRY, and when
        // this SDU is not exhausted there is nothing further to take anyway.
        if ((options_ & OPC_SAR_BUF_OPT_PK_BNDRY) != 0 || take < avail) break;
    }
    const std::uint64_t carried = bits - remaining;
    if (carried == 0) return kp_fail(KpError::NotFound);

    packet::Packet seg = packet::Packet::create(ids, now, fmt);
    if (auto s = seg.set_uint("sar bits", carried); !s) return kp_fail(KpError::InvalidFormat);
    if (auto s = seg.set_bytes("sar pieces", encode(pieces)); !s) return kp_fail(KpError::InvalidFormat);
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        if (pieces[i].offset != 0) continue;  // the SDU rides the segment that starts it
        auto nested = std::make_shared<const packet::Packet>(src_[advanced[i].first].pk);
        auto s = seg.rec_mut().set_sparse(SarBuffer::kSduFieldBase + i,
                                          packet::Value{std::in_place_index<5>, std::move(nested)}, 0);
        if (!s) return kp_fail(KpError::InvalidArgument);
    }
    // The segment occupies exactly the bits it carries, padded out to the size asked for when the
    // buffer was created with SEG_PAD (which is what AAL5 and AAL3/4 do: a cell payload is a fixed
    // width whether or not the PDU filled it).
    seg.set_bulk_size((options_ & OPC_SAR_BUF_OPT_SEG_PAD) != 0 ? bits : carried);

    if (!peek) {
        for (const auto& [idx, take] : advanced) src_[idx].consumed += take;
        while (!src_.empty() && src_.front().consumed >= src_.front().total) src_.pop_front();
    }
    return seg;
}

KpStatus SarBuffer::bits_flush(std::uint64_t first_bit, std::uint64_t num_bits) {
    if (destroyed_) return kp_fail(KpError::InvalidHandle);
    // `prim_sar_srcbuf_bits_flush (sb_hndl, SimT_Sar_Size first_bit, SimT_Sar_Size num_bits)` --
    // the kernel's `sar_prim_prototypes.h:117-118` and `op_kp_cover.h:1864-1866` name the second
    // argument a COUNT, and every one of the library's 20 call sites passes first_bit 0 with a
    // count (`8 * acked_bytes` at tcp_conn_v3.pr.c:1619, `bytes_to_flush * 8` at :4654,
    // `op_sar_buf_size (...) - 1` at wimax_mobility_support.ex.c:4674). This signature said
    // `[start, end)` until the kernel headers settled it; the two agree for first_bit 0, which is
    // all the library passes, so no call changes.
    //
    // A non-zero first_bit is refused rather than approximated: a source buffer is a contiguous
    // byte stream with a head, and a hole punched in its middle has no representation here.
    if (first_bit != 0) return kp_fail(KpError::InvalidArgument);
    std::uint64_t n = num_bits;
    if (n == 0) return {};
    std::uint64_t held = 0;
    for (const Sdu& s : src_) held += s.total - s.consumed;
    if (n > held) return kp_fail(KpError::InvalidArgument);  // the reference answers FAILURE
    while (n > 0 && !src_.empty()) {
        Sdu& s = src_.front();
        const std::uint64_t take = std::min(s.total - s.consumed, n);
        s.consumed += take;
        n -= take;
        if (s.consumed >= s.total) src_.pop_front();
    }
    return {};
}

void SarBuffer::expire(SimTime now) {
    const unsigned auto_flush = OPC_SAR_BUF_OPT_FLUSH_TIMED | OPC_SAR_BUF_OPT_FLUSH_AUTO;
    if ((options_ & auto_flush) != auto_flush || timeout_ <= SimTime{}) return;
    std::erase_if(rsm_, [&](const Partial& p) { return now - p.first > timeout_; });
}

KpStatus SarBuffer::seg_insert(const packet::Packet& seg, SimTime now) {
    if (destroyed_) return kp_fail(KpError::InvalidHandle);
    if (!is_segment(seg)) return kp_fail(KpError::InvalidArgument);
    expire(now);
    auto raw = seg.get_bytes("sar pieces");
    if (!raw) return kp_fail(KpError::InvalidFormat);
    const std::vector<Piece> pieces = decode(*raw);
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        const Piece& piece = pieces[i];
        if (piece.total == 0) continue;
        auto it = std::find_if(rsm_.begin(), rsm_.end(), [&](const Partial& p) { return p.id == piece.id; });
        if (it == rsm_.end()) {
            rsm_.push_back(Partial{piece.id, piece.total, 0, std::nullopt, now});
            it = rsm_.end() - 1;
        }
        if (piece.offset == 0) {
            if (const auto* s = seg.rec().find_sparse(SarBuffer::kSduFieldBase + i);
                s != nullptr && s->value.index() == 5) {
                const auto& nested = std::get<5>(s->value);
                if (nested && nested->valid()) it->pk = *nested;
            }
        }
        it->have += piece.bits;
        if (it->have >= it->total && it->pk) {
            done_.push_back(std::move(*it->pk));
            rsm_.erase(it);
        }
    }
    return {};
}

KpResult<packet::Packet> SarBuffer::pk_remove() {
    if (destroyed_) return kp_fail(KpError::InvalidHandle);
    if (done_.empty()) return kp_fail(KpError::NotFound);
    packet::Packet pk = std::move(done_.front());
    done_.pop_front();
    return pk;
}

std::size_t SarBuffer::pk_flush(SimTime age, SimTime now) {
    const std::size_t before = rsm_.size();
    std::erase_if(rsm_, [&](const Partial& p) { return now - p.first >= age; });
    return before - rsm_.size();
}

}  // namespace netlab::process
