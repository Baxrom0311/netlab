#pragma once
// Structure-valued packet fields and ICI attributes, which the reference reads and writes as
// pointers to its own C structs.
//
// Until 2026-12-23 this said packet::Value had no opaque alternative and must not grow one,
// because a struct behind a void* cannot be compared. It has one now, packet::StructRef (finding
// K6, closed): the reference's own structure fields -- a block the model allocated, with its copy
// and deallocation procedures -- are stored as they are, compared by the identity of the block
// (which is all the reference's pointer is), refused by serialization as a nested packet is, and
// copied by op_pk_copy through the model's procedure, which runs no stream. Nothing in the results
// path compares two packets' values. What follows is the OTHER case, and it stands: a field that
// THIS PRODUCT's models fill with typed values (the IP datagram's `fields`, ICIs' structure
// attributes) and that reference code reads as a C struct.
//
// Such a field is MATERIALISED: on access the seam builds the reference's struct
// out of the named fields this product does carry, and on set it takes the struct apart into them.
// For such a field nothing opaque is stored in the packet or the ICI. Registration is per (format, field), from
// the module that owns the struct -- src/ref_ip_support.cpp for the two ip_encap_v4 needs -- so
// this file knows no protocol.
#include <cstddef>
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

// A structure field whose struct is PLAIN DATA -- no pointer in it, the reference's own copy
// procedure a byte copy and its destroy procedure op_prg_mem_free -- is CARRIED instead: the format
// declares the field as `bytes` of the reference's bit size, and the field's value is the struct's
// bytes, which copy and compare like any other value. The reference hands out a pointer the model
// writes through (ref/src/ams_atm_trans_v3.pr.c:454-486 translates a cell's VPI and VCI that way),
// so op_pk_nfd_access gives the model a view: storage holding the bytes, written back into the
// field before the packet crosses any other KP, and freed when the packet is consumed or the
// invocation that made the view returns (src/opnet_c_shim.cpp). `bytes` is the struct's size.
void register_pk_carried_struct(std::string format, std::string field, std::size_t bytes);
// 0 when (format of `pk`, field) is not a carried structure field.
std::size_t carried_struct_size(const packet::Packet& pk, std::string_view field);
// The views of carried fields made from this point on are released by struct_views_release(mark).
std::size_t struct_views_mark();
void struct_views_release(std::size_t mark);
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

// The handle an ICI structure attribute carries. Deterministic by construction: the high half is
// the setting module's own object id and the low half a per-module sequence number, so it depends
// on nothing but that module's own event order, which is itself deterministic. It is never a
// pointer and never reaches a result.
std::int64_t next_struct_handle();

}  // namespace netlab::refport
