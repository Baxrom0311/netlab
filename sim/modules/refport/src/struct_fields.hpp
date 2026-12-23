#pragma once
// Structure-valued packet fields and ICI attributes, which the reference reads and writes as
// pointers to its own C structs.
//
// This product has no opaque alternative in packet::Value and must not grow one: Value's
// alternative index IS FieldKind (packet/value.hpp, packet/format.hpp), and the one heap-owning
// alternative it has -- NestedPacket -- is heap-owning AND FULLY KNOWN, so a packet can be copied,
// sized and compared. A reference struct behind a void* with its own copy and destroy procedures
// cannot be compared, and comparison is what determinism and the results path rest on.
//
// So a structure field is MATERIALISED instead: on access the seam builds the reference's struct
// out of the named fields this product does carry, and on set it takes the struct apart into them.
// Nothing opaque is ever stored in a packet or an ICI. Registration is per (format, field), from
// the module that owns the struct -- src/ref_ip_support.cpp for the two ip_encap_v4 needs -- so
// this file knows no protocol.
#include <cstdint>
#include <string>
#include <string_view>

namespace netlab::packet {
class Packet;
class Ici;
}  // namespace netlab::packet

namespace netlab::refport {

// Build the reference's struct for `field` of `pk` into storage the MATERIALISER owns, and return
// it. The reference's `access` form means the field stays in the packet, so the model must not
// free what comes back; the storage stays valid until the next access of the same field on the
// same thread. Returns nullptr when the materialiser cannot build it, and the caller then fails
// the KP rather than handing back a plausible zero.
using PkStructMaterialiser = void* (*)(const packet::Packet& pk, std::string_view field);

// As above for an ICI attribute, but the storage is the CALLER'S: ip_encap_v4's DECAP destroys
// what it gets (ip_encap_v4.pr.c:780), so this allocates with op_prg_mem_alloc and the model's own
// destroy procedure frees it.
using IciStructMaterialiser = void* (*)(const packet::Ici& ici, std::string_view attr);

// Take a reference struct apart into the named attributes of an ICI. The value the integer
// attribute ends up holding is a HANDLE minted by the seam, never a pointer (spec 20.24).
using IciStructStore = bool (*)(packet::Ici& ici, std::string_view attr, const void* fdstruct);

void register_pk_struct(std::string format, std::string field, PkStructMaterialiser fn);
void register_ici_struct(std::string format, std::string attr, IciStructMaterialiser get,
                         IciStructStore set);

// nullptr when no materialiser is registered for that (format, field).
void* materialise_pk_struct(const packet::Packet& pk, std::string_view field);
// True when a materialiser is registered for that (packet format, field). op_pk_nfd_access asks
// this BEFORE it looks the field up in the format, because a materialised struct is not a stored
// field: ip_dgram_v4 declares the reference's header as named fields and declares no `fields`
// member at all, so the lookup would fail and the model would read an uninitialised pointer.
bool has_pk_struct(const packet::Packet& pk, std::string_view field);
void* materialise_ici_struct(const packet::Ici& ici, std::string_view attr);
// True when a materialiser is registered for that (ICI format, attribute). The two op_ici_attr_*
// KPs ask this BEFORE the attribute's declared type decides, because a structure attribute is
// declared as an integer handle and the integer branch would otherwise read the caller's struct
// pointer as an int.
bool has_ici_struct(const packet::Ici& ici, std::string_view attr);
bool store_ici_struct(packet::Ici& ici, std::string_view attr, const void* fdstruct);

// A structure field the model SETS and later GETS, as igrp's `routing information`
// (ref/src/igrp.pr.c:1378, :1427, :3909, :5891). `store` takes the model's struct apart into the
// fields this product carries, and returns false when it cannot; `take` builds a new struct, owned
// by the CALLER and allocated with op_prg_mem_alloc so that the model's own destroy procedure frees
// it, and empties the field, as the reference's get form leaves it. Both return a failure rather
// than a plausible zero.
using PkStructStore = bool (*)(packet::Packet& pk, std::string_view field, const void* fdstruct);
using PkStructTake = void* (*)(packet::Packet& pk, std::string_view field);
void register_pk_struct_owned(std::string format, std::string field, PkStructStore store, PkStructTake take);
// nullptr when no store/take pair is registered for that (format, field).
PkStructStore pk_struct_store(const packet::Packet& pk, std::string_view field);
PkStructTake pk_struct_take(const packet::Packet& pk, std::string_view field);

// The handle an ICI structure attribute carries. Deterministic by construction: the high half is
// the setting module's own object id and the low half a per-module sequence number, so it depends
// on nothing but that module's own event order, which is itself deterministic. It is never a
// pointer and never reaches a result.
std::int64_t next_struct_handle();

}  // namespace netlab::refport
