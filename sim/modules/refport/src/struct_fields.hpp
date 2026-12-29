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

// The other two directions of a materialised packet structure, for a field the reference also
// SETS and GETS (2026-12-25, ethernet_v2 `fields`, ref/src/llm_mac.pr.c:3810-3827 and :4589-4606).
//  * set: op_pk_nfd_set's struct form hands the packet a block, its copy and deallocation procedures
//    and a size. The store takes the block apart into the packet's named fields; nothing opaque is
//    kept, so op_pk_nfd_set then frees the block with the model's OWN deallocation procedure, which
//    is what the packet would have done with it on destruction.
//  * get: the reference's get form hands the caller a block the CALLER owns and must free
//    (llm_mac.pr.c:4606 frees it with ethernet_mac_pk_fdstruct_destroy, which is op_prg_mem_free).
//    op_pk_nfd_get materialises, copies `size` bytes into a block from op_prg_mem_alloc and then
//    calls `strip`, because the reference's get also takes the field OUT of the packet
//    (kp.cpp struct_get strips a stored StructRef the same way).
// A null `set` or `strip` means that direction is not supported, and the KP refuses it by name.
using PkStructStore = bool (*)(packet::Packet& pk, std::string_view field, const void* fdstruct);
using PkStructStrip = bool (*)(packet::Packet& pk, std::string_view field);
struct PkStructCrossing {
    PkStructMaterialiser get = nullptr;
    PkStructStore set = nullptr;
    PkStructStrip strip = nullptr;
    std::size_t size = 0;   // bytes of the reference's struct, for the get form's copy
};

void register_pk_struct(std::string format, std::string field, PkStructMaterialiser fn);
void register_pk_struct(std::string format, std::string field, PkStructCrossing crossing);
void register_ici_struct(std::string format, std::string attr, IciStructMaterialiser get,
                         IciStructStore set);

// nullptr when no materialiser is registered for that (format, field).
void* materialise_pk_struct(const packet::Packet& pk, std::string_view field);
// True when a materialiser is registered for that (packet format, field). op_pk_nfd_access asks
// this BEFORE it looks the field up in the format, because a materialised struct is not a stored
// field: ip_dgram_v4 declares the reference's header as named fields and declares no `fields`
// member at all, so the lookup would fail and the model would read an uninitialised pointer.
bool has_pk_struct(const packet::Packet& pk, std::string_view field);
// The set direction. False when none is registered for the (format, field) or the store refused;
// the struct is only read, its ownership stays with the caller.
bool store_pk_struct(packet::Packet& pk, std::string_view field, const void* fdstruct);
// True when a set direction is registered, so op_pk_nfd_set can refuse by name when it is not.
bool has_pk_struct_store(const packet::Packet& pk, std::string_view field);
// The get direction: a block of the registered size from op_prg_mem_alloc, which the caller owns,
// and the field stripped from the packet. nullptr when nothing is registered, when no get
// direction is (no strip or no size), or when the field is not set.
void* take_pk_struct(packet::Packet& pk, std::string_view field);
bool has_pk_struct_take(const packet::Packet& pk, std::string_view field);
void* materialise_ici_struct(const packet::Ici& ici, std::string_view attr);
// True when a materialiser is registered for that (ICI format, attribute). The two op_ici_attr_*
// KPs ask this BEFORE the attribute's declared type decides, because a structure attribute is
// declared as an integer handle and the integer branch would otherwise read the caller's struct
// pointer as an int.
bool has_ici_struct(const packet::Ici& ici, std::string_view attr);
bool store_ici_struct(packet::Ici& ici, std::string_view attr, const void* fdstruct);

// Two moments in the life of an ICI that reference C holds, for a crossing that keeps something
// BESIDE the ICI and not in it (2026-12-28: the address structs the reference's TCP sets by
// pointer in `inet_encap_req`, src/ref_ip_support.cpp). `on_install` runs when reference code
// installs the ICI, before the kernel takes it, and may write its attributes; `on_destroy` runs
// when reference code destroys it, while it still exists. Both are given the block reference C
// holds, whose address is that ICI's identity for as long as it lives. Either may be null.
using IciLifeHook = void (*)(packet::Ici& ici);
void register_ici_life_hooks(std::string format, IciLifeHook on_install, IciLifeHook on_destroy);
void run_ici_install_hook(packet::Ici& ici);
void run_ici_destroy_hook(packet::Ici& ici);

// The handle an ICI structure attribute carries. Deterministic by construction: the high half is
// the setting module's own object id and the low half a per-module sequence number, so it depends
// on nothing but that module's own event order, which is itself deterministic. It is never a
// pointer and never reaches a result.
std::int64_t next_struct_handle();

}  // namespace netlab::refport
