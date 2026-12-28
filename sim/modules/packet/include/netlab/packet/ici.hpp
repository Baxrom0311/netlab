#pragma once
#include <cstdint>
#include <limits>
#include <memory>

#include "netlab/packet/record.hpp"

namespace netlab::packet {

// Interface control info: a typed key/value bag described by a registered Format.
// Copy is O(1) (copy-on-write); attach to packets (Packet::set_ici) or to interrupts later.
// Threading: same rule as Packet - owned by one partition at a time, transferred by move.
class Ici : public FieldAccess<Ici> {
public:
    Ici() : rec_(std::make_shared<Record>()) {}
    explicit Ici(std::shared_ptr<const Format> fmt) : rec_(std::make_shared<Record>(std::move(fmt))) {}

    const std::shared_ptr<const Format>& format() const { return rec_->format(); }
    const Record& rec() const { return *rec_; }
    // Whether `attr` holds a value: one that somebody wrote, or the default its format declares.
    // False for an attribute nobody wrote whose format declares no default, and for a name the
    // format does not have.
    //
    // OURS, and beyond the reference: its kernel offers no such question for an ICI, and its
    // `op_ici_attr_get` answers an unwritten attribute with 0 or nil and SUCCESS (finding K2),
    // so a model of the reference cannot tell "never written" from "written as 0". A
    // hand-written module of this product may ask, where a refusal by name is better than acting
    // on a zero nobody meant. Not reachable from a port of reference C, deliberately.
    bool attr_is_written(std::string_view attr) const {
        const auto& fmt = rec_->format();
        if (!fmt) return false;
        const auto i = fmt->index_of(attr);
        return i && rec_->is_set(*i);
    }
    Record& rec_mut();  // detaches if shared -- unless this ICI is an object (see Identity)
    // In-place access to the shared record: a write is seen by every copy instead of detaching.
    // The reference simulator installs an ICI by pointer, so a called model writes into the
    // *caller's* ICI (that is how a TCP/UDP command ICI returns a connection id or a status to
    // the application). Only use it for an ICI whose holders all live in one partition (an
    // installed command ICI does); ordinary copies must use rec_mut().
    Record& rec_shared_mut() { return *rec_; }
    bool shares_storage_with(const Ici& o) const { return rec_ == o.rec_; }

    // IDENTITY (finding K58). By default an Ici is a value: a copy that is written detaches.
    // The reference's ICI is an OBJECT -- the receiver of an interrupt holds the very ICI the
    // sender created, may write an answer into it and may destroy it. An Ici marked Object
    // behaves that way: every copy made from it (the one an event carries, the one a packet
    // holds) shares its record, and a write through any of them is a write to all of them.
    //
    // That is only sound while every holder runs in one partition. `sever()` is called by the
    // sender, on its own thread, for the copy that is about to cross to another partition: the
    // copy takes a private record and is marked Severed, so the receiver reads the values as
    // they were when it was sent, and whoever maps it back to an object can see that it is no
    // longer one (the C boundary refuses a write or a destroy through it by name).
    //
    // One hazard is left and it is made visible instead of hidden: in the reference a sender that
    // writes its ICI AFTER scheduling the interrupt and BEFORE it is delivered changes what the
    // receiver reads. Inside a partition that happens here too; across partitions the receiver
    // has the snapshot. So that a run cannot give two answers by how it was partitioned, `sever`
    // records when the snapshot arrives, on a mark every same-partition copy of the object
    // shares, and `in_flight_until()` lets the writer's side refuse a write made at or before
    // that time.
    enum class Identity : unsigned char { Copy, Object, Severed };
    Identity identity() const { return identity_; }
    void make_object() {
        identity_ = Identity::Object;
        if (!flight_) flight_ = std::make_shared<std::int64_t>(std::numeric_limits<std::int64_t>::min());
    }
    // `arrival_ps` is the simulation time, in picoseconds, at which the severed copy is delivered.
    void sever(std::int64_t arrival_ps);
    // The latest arrival of a copy severed from this object; the minimum int64 when there is none.
    std::int64_t in_flight_until() const {
        return flight_ ? *flight_ : std::numeric_limits<std::int64_t>::min();
    }
    // Stable while the record is: what an object's copies have in common. Never dereferenced by
    // a caller and never ordered; it is a key for "is this the same object".
    const void* object_key() const { return rec_.get(); }

private:
    std::shared_ptr<Record> rec_;
    Identity identity_ = Identity::Copy;
    // Shared by an object and its same-partition copies; a severed copy drops it. Written and
    // read by one partition's thread only.
    std::shared_ptr<std::int64_t> flight_;
};

}  // namespace netlab::packet
