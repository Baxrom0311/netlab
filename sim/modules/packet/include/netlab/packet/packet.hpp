#pragma once
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/packet/ici.hpp"
#include "netlab/packet/pool.hpp"
#include "netlab/packet/record.hpp"

namespace netlab::packet {

class BitWriter;

using PacketId = std::uint64_t;  // 0 is never issued

// Deterministic id source: id = (stream << 48) | sequence, sequence starting at 1.
// Give each partition its own stream number; ids are then unique and independent of thread count.
// Not thread-safe by design (one generator per owner).
class PacketIdGenerator {
public:
    explicit PacketIdGenerator(std::uint16_t stream = 0) : stream_(stream) {}
    PacketId next() { return (static_cast<std::uint64_t>(stream_) << 48) | ++seq_; }
    std::uint16_t stream() const { return stream_; }

private:
    std::uint16_t stream_;
    std::uint64_t seq_ = 0;
};

struct TraceEntry {
    SimTime time;
    std::string what;
};

inline constexpr std::uint64_t kNoOwner = ~std::uint64_t{0};  // Attrs::stamp_owner / creator unset

// Attributes the simulator keeps with a packet rather than in its fields: the scheduling
// priority, the last stamp (time + the module that stamped it) and the creating module.
// A copy shares them (same logical packet); clone() keeps them with the new identity.
struct Attrs {
    double priority = 0;
    SimTime stamp_time{};  // set to the creation time by Packet::create (finding W65)
    SimTime queue_time = SimTime::max();  // when a queue last took it in (max = never queued)
    std::uint64_t stamp_owner = kNoOwner;
    std::uint64_t creator = kNoOwner;
    // The reference's encapsulation flags (`op_pk_encap_flag_set` / `op_pk_encap_flag_is_set`):
    // a bit per flag index, set by whatever asks for a service and read by the layer that
    // provides it. The read looks THROUGH encapsulation -- `include/oms_rr.h:132-135` says
    // "Packets that have the OMSC_RR_ENCAP_FLAG_INDEX set on them (or packets that encapsulate
    // such packets) qualify" -- so the bits are per layer and the query walks the chain, which
    // is why they live here rather than in a field. The library's indices run 1 to 31
    // (`oms_bgutil.h:37` is the highest), so one word holds them all.
    std::uint32_t encap_flags = 0;
    // The reference's transmission data attributes (`op_td_get_dbl` / `op_td_set_dbl`), indexed by
    // its OPC_TDA_* numbers (kernel_include/p_td_const.h; a radio's run 0 to 70). Empty for a
    // packet no transmission has delivered; once filled, an attribute nobody set is NaN. A
    // radio receiver fills it when it hands a reception up (wireless/src/medium.cpp), which is
    // where the reference's kernel leaves it on the packet the pipeline delivered.
    std::vector<double> tda;
    bool operator==(const Attrs&) const = default;
};

// Packet = cheap copy-on-write handle. Copies share one immutable body; the first mutation of a
// shared body detaches a private copy (recursively for the encapsulated payload).
//
// Threading rule: a packet is owned by exactly one partition at a time and crosses partitions by
// move. Refcounts are std::shared_ptr's (atomic), so the handle plumbing is safe, but concurrent
// access to the same Packet object (or concurrent mutation through two handles) is not supported.
//
// A copy keeps the same id (it is the same logical packet); use clone() for a new identity.
//
// Size: size_bits() = own size + payload size. Own size is the sum of the format's field sizes,
// unless an abstract size override is set, which replaces that sum for this layer only.
//
// An empty handle (default constructed / moved-from) must only be assigned to or tested with valid().
class Packet : public FieldAccess<Packet> {
public:
    struct Decoded;

    Packet() = default;
    static Packet create(PacketIdGenerator& ids, SimTime now, std::shared_ptr<const Format> fmt = nullptr,
                         PacketPool* pool = nullptr);
    // Format-less packet of a given abstract size.
    static Packet abstract(PacketIdGenerator& ids, SimTime now, std::uint64_t size_bits, PacketPool* pool = nullptr);

    bool valid() const { return body_ != nullptr; }
    PacketId id() const;
    PacketId parent_id() const;  // id of the packet this was cloned from, else 0
    // The root of the copy tree: this packet's own id if it was created rather than copied, and
    // otherwise the id of the original every copy on the chain descends from. `op_pk_tree_id`.
    // Finding K9.
    PacketId tree_id() const;
    SimTime creation_time() const;
    const std::shared_ptr<const Format>& format() const;

    // New identity, same contents (COW-shared until modified). Creation time is kept.
    Packet clone(PacketIdGenerator& ids) const;
    // The reference's op_pk_copy deep-copies every structure field through its copy procedure
    // (finding K6): this replaces each structure value of this packet -- declared, numbered, in a
    // nested packet field and in the encapsulated payload -- by a deep copy. Detaches only what
    // holds one; a packet with none is untouched.
    void deep_copy_structs();

    std::uint64_t size_bits() const;
    // This layer's size: its structural size plus its bulk size. The two are separate because the
    // reference's `op_pk_bulk_size_set` ADDS unstructured bulk to the sizes the format's fields
    // declare rather than replacing them -- `ip/ip_encap_v4.pr.c:494-549` builds a datagram whose
    // `data` field is declared zero-sized precisely so the bulk size can carry the payload's size
    // without the 160-bit header being lost. Until 2026-12-18 there was one slot and bulk replaced
    // the fields, so that documented idiom dropped the header (finding K4).
    std::uint64_t own_size_bits() const;
    // This layer's size without its bulk: the structural override if one is installed, else the
    // sum of the format's field sizes.
    std::uint64_t structural_size_bits() const;
    std::uint64_t bulk_size() const;
    void set_bulk_size(std::uint64_t bits);
    // Overrides the structural size of this layer, which is our own abstraction and not the
    // reference's: a model that knows the bits it occupies states them instead of declaring fields
    // of the right widths. Independent of the bulk size, which is added to whichever applies.
    void set_abstract_size(std::optional<std::uint64_t> bits);
    std::optional<std::uint64_t> abstract_size() const;

    // Encapsulation.
    void encapsulate(Packet inner);       // replaces any existing payload
    const Packet* payload() const;        // nullptr if none
    Packet* payload_mut();                // detaches this layer; nullptr if none
    std::optional<Packet> decapsulate();  // removes and returns the payload
    std::size_t depth() const;            // number of nested payload layers below this one

    // Simulator-side attributes (priority, stamp, creator).
    const Attrs& attrs() const;
    Attrs& attrs_mut();  // detaches if shared

    // ICI.
    void set_ici(Ici ici);
    const Ici* ici() const;
    Ici* ici_mut();
    void clear_ici();

    // Optional modification trace; add_trace is a no-op unless enabled.
    void enable_trace(bool on = true);
    bool tracing() const;
    void add_trace(SimTime now, std::string what);
    const std::vector<TraceEntry>& trace() const;

    // Bit-exact serialization (header fields, then payload, big-endian bit order, zero padded).
    // Fails with not_serializable for abstract sizes, variable-width or nested-packet fields.
    Result<Bytes> to_bytes() const;
    // Decodes one packet whose format is `fmt`, starting at bit_offset. Bits after the header
    // are left to the caller (decode the payload with its own format and encapsulate it).
    static Result<Decoded> from_bytes(std::shared_ptr<const Format> fmt, std::span<const std::byte> data,
                                      PacketIdGenerator& ids, SimTime now, std::size_t bit_offset = 0,
                                      PacketPool* pool = nullptr);

    // COW introspection (tests, diagnostics).
    bool shares_storage_with(const Packet& o) const { return body_ == o.body_; }
    long use_count() const { return body_.use_count(); }

    const Record& rec() const;
    Record& rec_mut();  // detaches if shared

private:
    struct Body;
    void detach();
    Status serialize_into(BitWriter& w) const;
    std::shared_ptr<Body> body_;
};

struct Packet::Decoded {
    Packet packet;
    std::size_t end_bit;  // bit offset just past the decoded header
};

// Wrap a packet for storage in a Packet-kind field.
inline NestedPacket nested(Packet p) { return std::make_shared<const Packet>(std::move(p)); }

}  // namespace netlab::packet
