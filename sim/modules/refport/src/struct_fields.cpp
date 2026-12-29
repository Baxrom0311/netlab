#include "struct_fields.hpp"

#include <cstring>
#include <map>
#include <mutex>
#include <optional>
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
std::map<Key, PkStructCrossing>& pk_registry() {
    static std::map<Key, PkStructCrossing> r;
    return r;
}
// A copy of the entry, so that no procedure runs under the registry's lock.
std::optional<PkStructCrossing> pk_entry(const packet::Packet& pk, std::string_view field) {
    auto fmt = kp::op_pk_format(pk);
    if (!fmt) return std::nullopt;
    const std::lock_guard lk(registry_mutex());
    const auto it = pk_registry().find(Key{*fmt, std::string(field)});
    if (it == pk_registry().end()) return std::nullopt;
    return it->second;
}
std::map<Key, IciEntry>& ici_registry() {
    static std::map<Key, IciEntry> r;
    return r;
}
struct IciHooks {
    IciLifeHook on_install = nullptr;
    IciLifeHook on_destroy = nullptr;
};
std::map<std::string, IciHooks>& ici_hooks() {
    static std::map<std::string, IciHooks> r;
    return r;
}
// A copy of the entry, so that no hook runs under the registry's lock.
IciHooks hooks_of(const packet::Ici& ici) {
    auto fmt = kp::op_ici_format(ici);
    if (!fmt) return {};
    const std::lock_guard lk(registry_mutex());
    const auto it = ici_hooks().find(*fmt);
    return it == ici_hooks().end() ? IciHooks{} : it->second;
}

}  // namespace

void register_pk_struct(std::string format, std::string field, PkStructMaterialiser fn) {
    register_pk_struct(std::move(format), std::move(field), PkStructCrossing{fn, nullptr, nullptr, 0});
}

void register_pk_struct(std::string format, std::string field, PkStructCrossing crossing) {
    const std::lock_guard lk(registry_mutex());
    pk_registry()[Key{std::move(format), std::move(field)}] = crossing;
}

void register_ici_struct(std::string format, std::string attr, IciStructMaterialiser get,
                         IciStructStore set) {
    const std::lock_guard lk(registry_mutex());
    ici_registry()[Key{std::move(format), std::move(attr)}] = IciEntry{get, set};
}

bool has_pk_struct(const packet::Packet& pk, std::string_view field) {
    auto fmt = kp::op_pk_format(pk);
    if (!fmt) return false;
    const std::lock_guard lk(registry_mutex());
    return pk_registry().find(Key{*fmt, std::string(field)}) != pk_registry().end();
}

void* materialise_pk_struct(const packet::Packet& pk, std::string_view field) {
    const auto e = pk_entry(pk, field);
    return (!e || e->get == nullptr) ? nullptr : e->get(pk, field);
}

bool has_pk_struct_store(const packet::Packet& pk, std::string_view field) {
    const auto e = pk_entry(pk, field);
    return e && e->set != nullptr;
}

bool store_pk_struct(packet::Packet& pk, std::string_view field, const void* fdstruct) {
    const auto e = pk_entry(pk, field);
    return e && e->set != nullptr && fdstruct != nullptr && e->set(pk, field, fdstruct);
}

bool has_pk_struct_take(const packet::Packet& pk, std::string_view field) {
    const auto e = pk_entry(pk, field);
    return e && e->get != nullptr && e->strip != nullptr && e->size != 0;
}

void* take_pk_struct(packet::Packet& pk, std::string_view field) {
    const auto e = pk_entry(pk, field);
    if (!e || e->get == nullptr || e->strip == nullptr || e->size == 0) return nullptr;
    const void* built = e->get(pk, field);
    if (built == nullptr) return nullptr;
    void* mine = kp::op_prg_mem_alloc(e->size);
    std::memcpy(mine, built, e->size);
    if (!e->strip(pk, field)) {
        kp::op_prg_mem_free(mine);
        return nullptr;
    }
    return mine;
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

void* ici_struct_unbuildable() {
    static char marker;
    return &marker;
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

void register_ici_life_hooks(std::string format, IciLifeHook on_install, IciLifeHook on_destroy) {
    const std::lock_guard lk(registry_mutex());
    ici_hooks()[std::move(format)] = IciHooks{on_install, on_destroy};
}

void run_ici_install_hook(packet::Ici& ici) {
    if (const auto h = hooks_of(ici); h.on_install != nullptr) h.on_install(ici);
}

void run_ici_destroy_hook(packet::Ici& ici) {
    if (const auto h = hooks_of(ici); h.on_destroy != nullptr) h.on_destroy(ici);
}

}  // namespace netlab::refport
