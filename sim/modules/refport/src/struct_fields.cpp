#include "struct_fields.hpp"

#include <map>
#include <mutex>
#include <utility>

#include "netlab/packet/ici.hpp"
#include "netlab/packet/packet.hpp"
#include "netlab/process/kp.hpp"

namespace netlab::refport {
namespace {

namespace kp = netlab::process::kp;

using Key = std::pair<std::string, std::string>;

struct IciEntry {
    IciStructMaterialiser get = nullptr;
    IciStructStore set = nullptr;
};

std::mutex& registry_mutex() {
    static std::mutex m;
    return m;
}
std::map<Key, PkStructMaterialiser>& pk_registry() {
    static std::map<Key, PkStructMaterialiser> r;
    return r;
}
std::map<Key, IciEntry>& ici_registry() {
    static std::map<Key, IciEntry> r;
    return r;
}
struct PkOwnedEntry {
    PkStructStore store = nullptr;
    PkStructTake take = nullptr;
};
std::map<Key, PkOwnedEntry>& pk_owned_registry() {
    static std::map<Key, PkOwnedEntry> r;
    return r;
}

}  // namespace

void register_pk_struct(std::string format, std::string field, PkStructMaterialiser fn) {
    const std::lock_guard lk(registry_mutex());
    pk_registry()[Key{std::move(format), std::move(field)}] = fn;
}

void register_ici_struct(std::string format, std::string attr, IciStructMaterialiser get,
                         IciStructStore set) {
    const std::lock_guard lk(registry_mutex());
    ici_registry()[Key{std::move(format), std::move(attr)}] = IciEntry{get, set};
}

void register_pk_struct_owned(std::string format, std::string field, PkStructStore store, PkStructTake take) {
    const std::lock_guard lk(registry_mutex());
    pk_owned_registry()[Key{std::move(format), std::move(field)}] = PkOwnedEntry{store, take};
}

namespace {
const PkOwnedEntry* pk_owned(const packet::Packet& pk, std::string_view field) {
    auto fmt = kp::op_pk_format(pk);
    if (!fmt) return nullptr;
    const std::lock_guard lk(registry_mutex());
    const auto it = pk_owned_registry().find(Key{*fmt, std::string(field)});
    return it == pk_owned_registry().end() ? nullptr : &it->second;
}
}  // namespace

PkStructStore pk_struct_store(const packet::Packet& pk, std::string_view field) {
    const PkOwnedEntry* e = pk_owned(pk, field);
    return e == nullptr ? nullptr : e->store;
}
PkStructTake pk_struct_take(const packet::Packet& pk, std::string_view field) {
    const PkOwnedEntry* e = pk_owned(pk, field);
    return e == nullptr ? nullptr : e->take;
}

bool has_pk_struct(const packet::Packet& pk, std::string_view field) {
    auto fmt = kp::op_pk_format(pk);
    if (!fmt) return false;
    const std::lock_guard lk(registry_mutex());
    return pk_registry().find(Key{*fmt, std::string(field)}) != pk_registry().end();
}

void* materialise_pk_struct(const packet::Packet& pk, std::string_view field) {
    auto fmt = kp::op_pk_format(pk);
    if (!fmt) return nullptr;
    PkStructMaterialiser fn = nullptr;
    {
        const std::lock_guard lk(registry_mutex());
        const auto it = pk_registry().find(Key{*fmt, std::string(field)});
        if (it == pk_registry().end()) return nullptr;
        fn = it->second;
    }
    return fn == nullptr ? nullptr : fn(pk, field);
}

void* materialise_ici_struct(const packet::Ici& ici, std::string_view attr) {
    auto fmt = kp::op_ici_format(ici);
    if (!fmt) return nullptr;
    IciStructMaterialiser fn = nullptr;
    {
        const std::lock_guard lk(registry_mutex());
        const auto it = ici_registry().find(Key{*fmt, std::string(attr)});
        if (it == ici_registry().end()) return nullptr;
        fn = it->second.get;
    }
    return fn == nullptr ? nullptr : fn(ici, attr);
}

bool has_ici_struct(const packet::Ici& ici, std::string_view attr) {
    auto fmt = kp::op_ici_format(ici);
    if (!fmt) return false;
    const std::lock_guard lk(registry_mutex());
    return ici_registry().find(Key{*fmt, std::string(attr)}) != ici_registry().end();
}

bool store_ici_struct(packet::Ici& ici, std::string_view attr, const void* fdstruct) {
    auto fmt = kp::op_ici_format(ici);
    if (!fmt) return false;
    IciStructStore fn = nullptr;
    {
        const std::lock_guard lk(registry_mutex());
        const auto it = ici_registry().find(Key{*fmt, std::string(attr)});
        if (it == ici_registry().end()) return false;
        fn = it->second.set;
    }
    return fn != nullptr && fn(ici, attr, fdstruct);
}

std::int64_t next_struct_handle() {
    // Per-module, so that the value depends on one module's own event order and on nothing else.
    // A single counter shared by every module would make the value depend on the interleaving
    // between partitions, which the determinism contract forbids even for a value no result reads.
    // Not thread_local: a module's process can be served by a different worker thread from one
    // event to the next, and a per-thread counter would then restart mid-run and make the value
    // depend on the thread count after all.
    static std::mutex m;
    static std::map<process::ObjId, std::int64_t> seq;
    const process::ObjId self = kp::op_id_self().value_or(process::kInvalidObjId);
    const std::lock_guard lk(m);
    const std::int64_t n = ++seq[self];
    return (static_cast<std::int64_t>(self) << 32) | (n & 0xFFFFFFFF);
}

}  // namespace netlab::refport
