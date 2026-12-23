#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <variant>
#include <vector>

#include "netlab/packet/format.hpp"

namespace netlab::packet {

class Packet;
using Bytes = std::vector<std::byte>;
using NestedPacket = std::shared_ptr<const Packet>;

// A structure field's value (finding K6): a block a model allocated, with the procedures the
// reference's setter takes for it -- `op_pk_fd_set_ptr (pk, index, ptr, size, copy_proc,
// dealloc_proc, alloc_size)`, kernel_include/pk_prim_prototypes.h:188-191. The deallocation
// procedure IS the shared_ptr's deleter, so the block is freed when the last packet holding it
// goes, which is op_pk_destroy's contract. Packets that are copies of one another share the block
// (Packet copies are copy-on-write); the reference's deep copy is made where the reference makes
// it, at op_pk_copy, and before any write through op_pk_fd_access_ptr, by `deep_copy`.
// The copy procedure is called as the reference's kernel calls it, `copy_proc (ptr, alloc_size)`.
//
// Equality is identity of the block: two structure values are equal when they hold the same one.
// A block cannot be compared by content -- it may hold pointers -- and a structure field is not
// serializable (Packet::serialize refuses it, as it refuses a nested packet).
struct StructRef {
    using CopyProc = void* (*)(void* org, std::size_t size);
    using DeallocProc = void (*)(void* ptr);
    std::shared_ptr<void> block;
    CopyProc copy = nullptr;
    DeallocProc dealloc = nullptr;
    std::size_t alloc_size = 0;
    bool operator==(const StructRef& o) const { return block == o.block; }
    // A new block of the same contents, by the copy procedure; null when there is none to call.
    StructRef deep_copy() const {
        StructRef r = *this;
        if (!block || copy == nullptr) return r;
        r.block = adopt(copy(block.get(), alloc_size), dealloc);
        return r;
    }
    // The deleter: the model's deallocation procedure, unless the block was handed to a caller.
    struct Deleter {
        DeallocProc d = nullptr;
        bool released = false;
        void operator()(void* p) const {
            if (!released && d != nullptr) d(p);
        }
    };
    // Owns `p`, freeing it with `d` (or not at all when `d` is null: the reference allows a
    // structure field with no deallocation procedure, and then the model owns it).
    static std::shared_ptr<void> adopt(void* p, DeallocProc d) {
        if (p == nullptr) return {};
        return std::shared_ptr<void>(p, Deleter{d, false});
    }
    // Hands the block to the caller, who frees it from now on (the reference's destructive get).
    // Only when this is its one holder; otherwise null and nothing changes.
    void* release() {
        if (!block || block.use_count() != 1) return nullptr;
        if (auto* del = std::get_deleter<Deleter>(block)) del->released = true;
        void* p = block.get();
        block.reset();
        return p;
    }
};

// Alternative index == FieldKind.
using Value = std::variant<std::uint64_t, std::int64_t, double, std::string, Bytes, NestedPacket, StructRef>;

inline Value default_value(FieldKind k) {
    switch (k) {
        case FieldKind::UInt: return Value{std::in_place_index<0>, std::uint64_t{0}};
        case FieldKind::Int: return Value{std::in_place_index<1>, std::int64_t{0}};
        case FieldKind::Double: return Value{std::in_place_index<2>, 0.0};
        case FieldKind::String: return Value{std::in_place_index<3>};
        case FieldKind::Bytes: return Value{std::in_place_index<4>};
        case FieldKind::Packet: return Value{std::in_place_index<5>};
        case FieldKind::Struct: return Value{std::in_place_index<6>};
    }
    return Value{};
}

// The value a field starts at: its declared default when the format declares one, else the kind's
// zero. FieldDefault's alternatives are the first four of Value's in the same order, so the
// conversion is a visit that preserves the alternative index.
inline Value initial_value(const FieldDef& f) {
    if (!f.initial) return default_value(f.kind);
    return std::visit([](const auto& x) { return Value{x}; }, *f.initial);
}

}  // namespace netlab::packet
