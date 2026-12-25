#pragma once
// Structure-valued packet fields and ICI attributes, which the reference reads and writes as
// pointers to its own C structs.
//
// Until 2026-12-23 this said packet::Value had no opaque alternative and must not grow one,
// because a struct behind a void* cannot be compared. It has one now, packet::StructRef (finding
// K6, closed): the reference's own structure fields -- a block the model allocated, with its copy
// and deallocation procedures -- are stored as they are, compared by the identity of the block
// (which is all the reference's pointer is), refused by serialization as a nested packet is, and
// copied by op_pk_copy through the model's procedure, which runs no stream, and charged the size
// its packet gives it -- the size argument of op_pk_fd_set's struct form, or op_pk_nfd_size_set
// (packet::Record::resize_at) -- or else its declared size. Nothing in the results path compares
// two packets' values, and a StructRef has no order. The second form this file had until
// 2026-12-24, a plain-data struct carried as its bytes beside StructRef for the ATM cell header,
// is gone: the cell header, SSCOP's PDU parameters with the lists inside STAT and USTAT, and the
// UNI signalling messages' structures are all StructRef. What follows is the OTHER case, and it
// stands: a field that THIS PRODUCT's models fill with typed values (the IP datagram's `fields`,
// ICIs' structure attributes) and that reference code reads as a C struct.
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
//
// Three answers, and they are different things. A struct: the attribute holds one. nullptr: the
// attribute holds NIL -- nobody wrote it, or a nil was written -- and the KP succeeds with a nil
// pointer, which is what the reference's kernel answers for an unset structure attribute
// (finding K2, measured). ici_struct_unbuildable(): the attribute holds something this seam
// cannot turn into the struct, and the KP fails rather than hand back a plausible nil.
using IciStructMaterialiser = void* (*)(const packet::Ici& ici, std::string_view attr);
// The third answer above: a distinguished address that is no struct.
void* ici_struct_unbuildable();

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

// The handle an ICI structure attribute carries. Deterministic by construction: the high half is
// the setting module's own object id and the low half a per-module sequence number, so it depends
// on nothing but that module's own event order, which is itself deterministic. It is never a
// pointer and never reaches a result.
std::int64_t next_struct_handle();

}  // namespace netlab::refport
