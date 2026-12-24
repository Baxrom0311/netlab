#pragma once
#include <cstdint>
#include <memory>
#include <memory_resource>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "netlab/packet/value.hpp"

namespace netlab::packet {

// What one field contributes to its packet's size, in bits: its declared width when the field's
// `sizing` is `Declared` (zero for a pseudo field, which holds a value and is charged nothing),
// and what the stored value occupies when it is `FromValue`. `fd` must come from a validated
// Format, so that its `sizing` is never `Default`.
//
// The single definition on purpose. Until 2026-12-20 this arithmetic existed twice -- here, in
// Record::size_bits, and again in `netlab::process::kp`'s `value_bits` behind `op_pk_fd_size` and
// `op_pk_nfd_size` -- and the two already asked the Packet/Declared question in different orders.
// A pseudo string, which K7 and K10 need, would have made them disagree about a real answer.
std::uint64_t field_bits(const FieldDef& fd, const Value& v);

// A numbered field the packet carries that its format does not declare. The reference's
// indexed-field API addresses a SPARSE MAP, not the format's array: a setter creates a field at any
// index with an explicit bit size, a strip deletes it, and `is_set` reports presence.
// `include/ip_dgram_sup.h:35-38` reserves three such indices under the comment "Numbered fields of
// zero length used for special purposes" -- `IPC_DGRAM_FD_INDEX_VRF_INDEX 1000`,
// `IPC_DGRAM_FD_INDEX_ROUTE_RECORD 500` and `IPC_DGRAM_FD_INDEX_6PE 501` -- and
// `include/oms_rr.h:51` pins 500 again for the route recorder, warning at `:48-50` that "care must
// be taken to ensure that this field is not overwritten with other information". Finding K7.
//
// `def` is synthesised by the setter from the kind written and the bit size passed, so a numbered
// field is charged exactly what the caller declared: `ip/ip_encap_v4.pr.c:509` and
// `mpls/mpls_mgr.pr.c:4203-4204` both pass `0 /* pseudo-field, no size */`, which is the
// FieldSizing::Declared zero this header's `string_pseudo` note describes.
struct SparseField {
    std::size_t index = 0;
    FieldDef def;
    Value value;
};

// Typed field storage for one Format: the shared core of Packet headers and ICIs.
class Record {
public:
    Record() = default;
    explicit Record(std::shared_ptr<const Format> fmt,
                    std::pmr::memory_resource* res = std::pmr::get_default_resource());
    Record(const Record& o)
        : fmt_(o.fmt_),
          values_(o.values_, o.values_.get_allocator()),
          set_(o.set_, o.set_.get_allocator()),
          sparse_(o.sparse_, o.sparse_.get_allocator()),
          resized_(o.resized_, o.resized_.get_allocator()) {}
    Record(Record&&) = default;
    Record& operator=(const Record&) = default;
    Record& operator=(Record&&) = default;

    const std::shared_ptr<const Format>& format() const { return fmt_; }
    std::pmr::memory_resource* resource() const { return values_.get_allocator().resource(); }

    Status set_uint(std::string_view f, std::uint64_t v);
    Status set_int(std::string_view f, std::int64_t v);
    Status set_double(std::string_view f, double v);
    Status set_string(std::string_view f, std::string v);
    Status set_bytes(std::string_view f, Bytes v);
    Status set_packet(std::string_view f, const Packet& v);

    Result<std::uint64_t> get_uint(std::string_view f) const;
    Result<std::int64_t> get_int(std::string_view f) const;
    Result<double> get_double(std::string_view f) const;
    Result<std::string> get_string(std::string_view f) const;
    Result<Bytes> get_bytes(std::string_view f) const;
    Result<Packet> get_packet(std::string_view f) const;
    // The byte count of a `bytes` field without copying its value: a caller that only needs the
    // length (MPLS reads the shim header's depth on every forwarded packet) must not pay for a
    // copy of the whole field.
    Result<std::size_t> bytes_size(std::string_view f) const;

    const Value& at(std::size_t index) const { return values_[index]; }
    Status set_at(std::size_t index, Value v);  // validated against the field definition

    // `op_pk_fd_is_set`: whether this field has been set. The reference keeps a boolean PER FIELD,
    // initialised from the format's `set`/`unset` token, raised by any setter and lowered by a
    // strip -- it is NOT recomputed from the value, and that distinction is finding K3. A model
    // that writes a legal zero must read back as set: `x25/x25_funcs.ex.c:288-293` uses the flag
    // purely as "did the set succeed", so a clear or reset with cause 0 ("no additional
    // information") must not look like an absent field, and
    // `tcp/tcp_conn_v3.pr.c:3440-3447` enables window scaling on the peer only when the option
    // field is set -- which at the default receive buffer computes a shift of exactly 0.
    bool is_set(std::size_t index) const { return index < set_.size() && set_[index] != 0; }
    // What a strip does: the value goes back to the format's default and the field reads unset.
    void clear_set(std::size_t index) {
        if (index < set_.size()) set_[index] = 0;
    }

    // ---- numbered fields outside the format (finding K7) --------------------------------------
    // These address indices at or past `format()->fields().size()`; an index inside the format is
    // the business of `at` / `set_at` / `is_set` above and these refuse it, so there is exactly one
    // home for every index and no shadowing.
    //
    // `bits` is the field's size as the caller declares it, read as FieldSizing::Declared: 0 is the
    // reference's pseudo-field, charged nothing. A second set of the same index overwrites the
    // value and the size, as the reference's does.
    Status set_sparse(std::size_t index, Value v, unsigned bits);
    // nullptr when the packet carries no such field. The returned pointer is invalidated by the
    // next set_sparse / strip_sparse on this record.
    const SparseField* find_sparse(std::size_t index) const;
    // `op_pk_fd_strip` of a numbered field DELETES it, rather than putting it back to a declared
    // default: the format declares nothing for it. True if there was one.
    bool strip_sparse(std::size_t index);
    // Ascending by index, always: the storage is a sorted vector and never a hash, so iteration
    // order is a property of the data and not of the allocator or the thread (CONTRACT.md).
    const std::pmr::vector<SparseField>& sparse() const { return sparse_; }

    // ---- a declared field's size, set by the packet ----------------------------------------------
    // The reference keeps a size per field of each packet, initialised from the format and changed
    // by `op_pk_nfd_size_set` or by the size argument of `op_pk_fd_set`. `atm/ams_aal_sscop.pr.c`
    // sets `PDU Parameters` (declared 56 bits) to the size of the PDU type it builds,
    // "fd_set is used to set the correct size" (`refport/ref/src/ams_aal_sscop.pr.c:1399-1400`). A resized field is charged its
    // size whatever it holds, and copied with the record. Empty for every packet that never sets
    // one, so it costs nothing on the common path. Index must be one the format declares.
    Status resize_at(std::size_t index, unsigned bits);
    // The size this packet set for `index`, if it set one.
    std::optional<unsigned> resized(std::size_t index) const;
    // What field `index` of the format is charged in this packet: its resized size, or what
    // field_bits() says of its declaration and value.
    std::uint64_t declared_field_bits(std::size_t index) const;
    bool has_resized_fields() const { return !resized_.empty(); }

    // Sum of field sizes in bits (variable fields count their current value), the format's own
    // fields and any numbered fields outside it alike.
    std::uint64_t size_bits() const;

private:
    Result<std::size_t> locate(std::string_view f, FieldKind want) const;
    // Index into sparse_ of `index`, or sparse_.size() when absent: a binary search, so a packet
    // carrying several numbered fields stays cheap and the vector stays sorted.
    std::size_t sparse_pos(std::size_t index) const;

    std::shared_ptr<const Format> fmt_;
    std::pmr::vector<Value> values_;
    std::pmr::vector<std::uint8_t> set_;  // parallel to values_; see is_set()
    // Empty for all but the handful of packets that carry a numbered field, and copied by value
    // with the record -- so a packet copy duplicates it and the body's destructor frees it with
    // everything else. Deliberately NOT a side table hanging off the body: that would have to be
    // walked by every copy and every destruction, which is the cost K6's scoping ruled out.
    std::pmr::vector<SparseField> sparse_;
    // (index, bits), ascending by index; see resize_at().
    std::pmr::vector<std::pair<std::size_t, unsigned>> resized_;
};

// Mixin giving Packet and Ici the same typed field API. D provides rec() / rec_mut().
template <class D>
struct FieldAccess {
    Status set_uint(std::string_view f, std::uint64_t v) { return self().rec_mut().set_uint(f, v); }
    Status set_int(std::string_view f, std::int64_t v) { return self().rec_mut().set_int(f, v); }
    Status set_double(std::string_view f, double v) { return self().rec_mut().set_double(f, v); }
    Status set_string(std::string_view f, std::string v) { return self().rec_mut().set_string(f, std::move(v)); }
    Status set_bytes(std::string_view f, Bytes v) { return self().rec_mut().set_bytes(f, std::move(v)); }
    Status set_packet(std::string_view f, const Packet& v) { return self().rec_mut().set_packet(f, v); }
    Result<std::uint64_t> get_uint(std::string_view f) const { return self().rec().get_uint(f); }
    Result<std::int64_t> get_int(std::string_view f) const { return self().rec().get_int(f); }
    Result<double> get_double(std::string_view f) const { return self().rec().get_double(f); }
    Result<std::string> get_string(std::string_view f) const { return self().rec().get_string(f); }
    Result<Bytes> get_bytes(std::string_view f) const { return self().rec().get_bytes(f); }
    Result<std::size_t> bytes_size(std::string_view f) const { return self().rec().bytes_size(f); }
    // Templated so Packet may be incomplete when the mixin is instantiated (Packet derives from it).
    template <class P = Packet>
    Result<P> get_packet(std::string_view f) const { return self().rec().get_packet(f); }

private:
    D& self() { return static_cast<D&>(*this); }
    const D& self() const { return static_cast<const D&>(*this); }
};

}  // namespace netlab::packet
