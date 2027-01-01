// opnet_c_shim.cpp -- the C side of opnet.h, over netlab::process::kp.
//
// PROVENANCE: ours. Nothing here is copied from the reference. The names and signatures it
// satisfies come from ../include/opnet.h, which is our reconstruction of the reference's kernel
// header from reference usage; the behaviour comes from netlab::process::kp, which is this
// product's own KP layer. This file does not reimplement any semantics: every procedure is a
// translation of calling convention (out-parameters, sentinel return values, heap ownership of
// Packet/Ici/Distribution) onto the C++ one.
//
// Three rules it keeps:
//  1. A procedure this product implements is translated and nothing else. Failure becomes the
//     reference's own failure spelling: OPC_COMPCODE_FAILURE, OPC_OBJID_INVALID, OPC_NIL,
//     OPC_DBL_INVALID -- never a silent success.
//  2. A procedure this product has NO analogue for is defined here as an abort that names
//     itself. A reference file that calls one compiles and then stops loudly, so "it builds"
//     cannot be mistaken for "it works".
//  3. No allocation order, container order or rng draw is introduced that the C++ layer does not
//     already make. The shim owns heap blocks for Packet/Ici/Distribution handles, which is
//     ordinary malloc traffic and does not reach the event ordering or the rng streams.

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <memory>
#include <new>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <tuple>
#include <type_traits>
#include <variant>
#include <vector>

#include "netlab/netmodel/geometry.hpp"
#include "netlab/wireless/medium.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/refport/unimplemented.hpp"
#include "gdf_search.hpp"
#include "netlab/refport/ref_ici_formats.hpp"
#include "struct_fields.hpp"

// The KP layer's constants that cross this boundary AS NUMBERS, captured before opnet.h's macros
// of the same names shadow them for the rest of this file. Each is asserted equal to the header's
// below (finding K57).
namespace netlab_kp_number {
namespace k = netlab::process::kp;
inline constexpr double dbl_invalid = k::OPC_DBL_INVALID;
inline constexpr double dbl_undef = k::OPC_DBL_UNDEF;
inline constexpr double dbl_infinity = k::OPC_DBL_INFINITY;
inline constexpr double dbl_neg_infinity = k::OPC_DBL_NEG_INFINITY;
inline constexpr int qpos_head = k::OPC_QPOS_HEAD;
inline constexpr int qpos_tail = k::OPC_QPOS_TAIL;
inline constexpr int qpos_prio = k::OPC_QPOS_PRIO;
inline constexpr int listpos_head = k::OPC_LISTPOS_HEAD;
inline constexpr int listpos_tail = k::OPC_LISTPOS_TAIL;
inline constexpr unsigned log_no_event = k::OPC_LOG_ENTRY_OPTION_NO_EVENT;
inline constexpr unsigned log_no_time = k::OPC_LOG_ENTRY_OPTION_NO_TIME;
inline constexpr unsigned log_no_node = k::OPC_LOG_ENTRY_OPTION_NO_NODE;
inline constexpr unsigned sar_pk_bndry = netlab::process::OPC_SAR_BUF_OPT_PK_BNDRY;
inline constexpr unsigned sar_seg_pad = netlab::process::OPC_SAR_BUF_OPT_SEG_PAD;
inline constexpr unsigned sar_flush_auto = netlab::process::OPC_SAR_BUF_OPT_FLUSH_AUTO;
inline constexpr unsigned sar_flush_timed = netlab::process::OPC_SAR_BUF_OPT_FLUSH_TIMED;
}  // namespace netlab_kp_number

extern "C" {
#include "opnet.h"
#include "prg.h"
}

namespace kp = netlab::process::kp;
namespace np = netlab::process;
namespace npk = netlab::packet;

// ---- layout contracts ---------------------------------------------------------------------
// The three handles reference code holds BY VALUE must have the same layout on both sides, or a
// state variable written by C and read by C++ is garbage. These are checked, not assumed.
static_assert(sizeof(::Stathandle) == sizeof(np::Stathandle));
static_assert(alignof(::Stathandle) == alignof(np::Stathandle));
static_assert(std::is_trivially_copyable_v<np::Stathandle>);
static_assert(sizeof(::Prohandle) == sizeof(np::ProHandle));
static_assert(alignof(::Prohandle) == alignof(np::ProHandle));
static_assert(std::is_trivially_copyable_v<np::ProHandle>);
static_assert(sizeof(np::Evhandle) <= sizeof(::Evhandle));
static_assert(alignof(np::Evhandle) <= alignof(::Evhandle));
static_assert(std::is_trivially_copyable_v<np::Evhandle>);
static_assert(sizeof(::Objid) == sizeof(np::ObjId));
static_assert(static_cast<np::ObjId>(OPC_OBJID_INVALID) == np::kInvalidObjId);
// And the separation the value exists for: p_objid_const.h:23-26 gives four DISTINCT constants,
// and 0xFFFFFFFF for INVALID made it equal to UNIVERSAL. The cast is what Objid being `int` and
// ObjId being uint32_t needs; the assert is on the bit patterns, which is what a ported model
// comparing an id against either constant actually sees.
static_assert(static_cast<np::ObjId>(OPC_OBJID_UNIVERSAL) != np::kInvalidObjId);
static_assert(static_cast<np::ObjId>(OPC_OBJID_KERNEL) != np::kInvalidObjId);
static_assert(static_cast<np::ObjId>(OPC_OBJID_NULL) != np::kInvalidObjId);
// Every object type and meta type the kernel names, against this product's own enumeration.
// The two numberings are NOT one and cannot be: the kernel's run 0..59 with OPC_OBJTYPE_INVALID
// at INT_MAX (p_objtype_const.h:27-128, p_obj_mtype_const.h:29-39), ObjType is a dense uint8_t
// with a member the kernel has no name for. Until finding K57 the header carried ObjType's
// numbers under the kernel's names and every crossing was a cast, which is how K48 happened.
// Now the header has the kernel's numbers and these two switches are the only crossing; a
// duplicate on either side is a compile error.
#define NETLAB_OBJTYPES(X) \
    X(OPC_OBJTYPE_NDFIX, Node) \
    X(OPC_OBJTYPE_PROC, Processor) \
    X(OPC_OBJTYPE_QUEUE, Queue) \
    X(OPC_OBJTYPE_STRM, Stream) \
    X(OPC_OBJTYPE_STATWIRE, Statwire) \
    X(OPC_OBJTYPE_SUBQ, Subqueue) \
    X(OPC_OBJTYPE_GENERIC, Generic) \
    X(OPC_OBJTYPE_NDMOB, NodeMobile) \
    X(OPC_OBJTYPE_NDSAT, NodeSat) \
    X(OPC_OBJTYPE_SUBNET_FIX, SubnetFix) \
    X(OPC_OBJTYPE_SUBNET_MOB, SubnetMobile) \
    X(OPC_OBJTYPE_SUBNET_SAT, SubnetSat) \
    X(OPC_OBJTYPE_LKSIMP, LinkSimplex) \
    X(OPC_OBJTYPE_LKDUP, LinkDuplex) \
    X(OPC_OBJTYPE_LKBUS, LinkBus) \
    X(OPC_OBJTYPE_LKTAP, LinkTap) \
    X(OPC_OBJTYPE_PTTX, PtTx) \
    X(OPC_OBJTYPE_PTRX, PtRx) \
    X(OPC_OBJTYPE_PTTXCH, PtTxCh) \
    X(OPC_OBJTYPE_PTRXCH, PtRxCh) \
    X(OPC_OBJTYPE_RATX, RaTx) \
    X(OPC_OBJTYPE_RARX, RaRx) \
    X(OPC_OBJTYPE_RATXCH, RaTxCh) \
    X(OPC_OBJTYPE_RARXCH, RaRxCh) \
    X(OPC_OBJTYPE_BUTX, BusTx) \
    X(OPC_OBJTYPE_BURX, BusRx) \
    X(OPC_OBJTYPE_BUTXCH, BusTxCh) \
    X(OPC_OBJTYPE_BURXCH, BusRxCh) \
    X(OPC_OBJTYPE_ANT, Antenna) \
    X(OPC_OBJTYPE_COMP, Compound) \
    X(OPC_OBJTYPE_PATH, Path) \
    X(OPC_OBJTYPE_DEMAND_FLOW, DemandFlow) \
    X(OPC_OBJTYPE_DEMAND_CONN, DemandConn) \
    X(OPC_OBJTYPE_WDOMAIN, WDomain) \
    X(OPC_OBJTYPE_CGEN, CGen) \
    X(OPC_OBJTYPE_IGEN, IGen) \
    X(OPC_OBJMTYPE_SITE, MetaSite) \
    X(OPC_OBJMTYPE_NODE, MetaNode) \
    X(OPC_OBJMTYPE_LINK, MetaLink) \
    X(OPC_OBJMTYPE_MODULE, MetaModule) \
    X(OPC_OBJMTYPE_QPS, MetaQps) \
    X(OPC_OBJMTYPE_XMIT, MetaXmit) \
    X(OPC_OBJMTYPE_RECV, MetaRecv) \
    X(OPC_OBJMTYPE_CONN, MetaConn) \
    X(OPC_OBJMTYPE_SUBNET, MetaSubnet) \
    X(OPC_OBJMTYPE_DEMAND, MetaDemand) \
    X(OPC_OBJMTYPE_ALL, MetaAll)
// Every object type here has a kernel number since finding K70: the top object is a fixed subnet,
// as the reference's is, and the object type of our own that it used to be is gone.
np::ObjType objtype_of(int c) {
    switch (c) {
#define X(c_name, e) case c_name: return np::ObjType::e;
        NETLAB_OBJTYPES(X)
#undef X
        default: return np::ObjType::Invalid;
    }
}
int objtype_c(np::ObjType t) {
    switch (t) {
#define X(c_name, e) case np::ObjType::e: return c_name;
        NETLAB_OBJTYPES(X)
#undef X
        case np::ObjType::Invalid: break;
    }
    return OPC_OBJTYPE_INVALID;
}
// The two spellings of the three node types are one number each (p_objtype_const.h:33-39).
static_assert(OPC_OBJTYPE_NODE_FIX == OPC_OBJTYPE_NDFIX && OPC_OBJTYPE_NODE_MOB == OPC_OBJTYPE_NDMOB &&
              OPC_OBJTYPE_NODE_SAT == OPC_OBJTYPE_NDSAT);
#undef NETLAB_SAME_OBJTYPE
static_assert(OPC_DBL_INFINITY == np::kInfiniteDouble);
// The KP layer answers with its own OPC_DBL_INVALID (an unread statistic, kp.cpp), and that number
// reaches a ported model, which compares it with the header's. They are one value, the kernel's
// (p_kp_const.h:36); np::kDisabledDouble is a different thing and a different number.
static_assert(OPC_DBL_INVALID == netlab_kp_number::dbl_invalid);
static_assert(OPC_DBL_UNDEF == netlab_kp_number::dbl_undef);
static_assert(OPC_DBL_NEG_INFINITY == netlab_kp_number::dbl_neg_infinity);
static_assert(OPC_DBL_INFINITY == netlab_kp_number::dbl_infinity);
static_assert(OPC_DBL_INVALID != OPC_DBL_UNDEF && OPC_DBL_UNDEF != OPC_DBL_NEG_INFINITY);
static_assert(OPC_INT_INVALID != OPC_INT_UNDEF);
// Positions travel as plain ints through op_subq_pk_* and op_prg_list_*, and the log options as
// plain bits through op_prg_log_entry_write_options.
static_assert(OPC_QPOS_HEAD == netlab_kp_number::qpos_head && OPC_QPOS_TAIL == netlab_kp_number::qpos_tail &&
              OPC_QPOS_PRIO == netlab_kp_number::qpos_prio);
static_assert(OPC_LISTPOS_HEAD == netlab_kp_number::listpos_head &&
              OPC_LISTPOS_TAIL == netlab_kp_number::listpos_tail);
static_assert(OPC_SAR_BUF_OPT_PK_BNDRY == netlab_kp_number::sar_pk_bndry &&
              OPC_SAR_BUF_OPT_SEG_PAD == netlab_kp_number::sar_seg_pad &&
              OPC_SAR_BUF_OPT_FLUSH_AUTO == netlab_kp_number::sar_flush_auto &&
              OPC_SAR_BUF_OPT_FLUSH_TIMED == netlab_kp_number::sar_flush_timed);
static_assert(OPC_LOG_ENTRY_OPTION_NO_EVENT == netlab_kp_number::log_no_event &&
              OPC_LOG_ENTRY_OPTION_NO_TIME == netlab_kp_number::log_no_time &&
              OPC_LOG_ENTRY_OPTION_NO_NODE == netlab_kp_number::log_no_node);
static_assert(OPC_LISTPOS_HEAD == PRGC_LISTPOS_HEAD && OPC_LISTPOS_TAIL == PRGC_LISTPOS_TAIL);

namespace {

// An ICI attribute's DECLARED kind, from the format rather than from what the attribute currently
// holds. The reference's op_ici_attr_set takes one varargs argument whose type only the
// declaration says, and reading the CURRENT value cannot say it: the reference's own ICI formats
// declare most attributes with an EMPTY default (finding K2), so a first write would find nothing
// to read the type from. ip_encap_v4's DECAP is where that showed -- five of the six attributes it
// sets on ip_encap_ind_v4 are empty-defaulted, and inferring from the value left all five at 0.
std::optional<npk::FieldKind> ici_attr_kind(const npk::Ici& ic, std::string_view attr) {
    const auto& fmt = ic.format();
    if (!fmt) return std::nullopt;
    auto i = fmt->index_of(attr);
    if (!i) return std::nullopt;
    return fmt->fields()[*i].kind;
}

// Finding K143. An ICI structure attribute nobody set reads SUCCESS and nil in the reference
// (finding K2, measured), and in two places the reference's own code then dereferences what it
// read: ip_encap_v4.pr.c:339-347 (`dest_addr` of a version-6 request, `dest_addr = *addr_ptr`) and
// ams_ipif_v4.pr.c:1082-1088 (`next_addr`, `next_addr = *inet_next_addr_ptr`). The reference
// faults there. Handing the nil over would make a port of that code fault here too, in C where
// nothing can name it; so the get that would hand it over refuses, by name. Until 2026-12-25 the
// get failed for an unset attribute and each model ended the run with its own message instead.
void refuse_nil_the_reference_dereferences(const npk::Ici& ic, std::string_view attr, const char* who) {
    const auto& fmt = ic.format();
    if (!fmt) return;
    const char* model = nullptr;
    if (fmt->name() == "inet_encap_req" && attr == "dest_addr") model = "ip_encap_v4";
    if (fmt->name() == "ip_arp_req_v4" && attr == "next_addr") model = "ams_ipif_v4";
    if (model == nullptr) return;
    static thread_local std::string name;
    name = std::string(who) + " (" + fmt->name() + " " + std::string(attr) + " reads nil, and the reference's " +
           model + " dereferences it; finding K143)";
    netlab::refport::unimplemented(name.c_str());
}

// A structure attribute, read as the pointer reference C expects (findings K2, K144). Three ways
// this product carries one: a registered materialiser builds the reference's struct; a 64-bit
// integer holds the pointer or handle itself, which the integer branches below move whole; or a
// STRING holds it as text -- an address, in the transports' ICIs. The reference declares no
// string ICI attribute at all (sim/tools/opnet/ici_reference_defaults.tsv), so whoever reads a
// string attribute of ours through these KPs is reading a structure and gets a whole pointer:
// nil for the empty text, and a refusal by name for any other text, which only a materialiser
// could turn into the struct. Until 2026-12-25 the untyped get copied the text's bytes over the
// caller's pointer -- one NUL of it for "", which cleared the pointer's low byte and left the
// other seven.
//
// Returns nothing when `attr` is not carried in the first or the third way.
std::optional<::Compcode> structure_get(const npk::Ici& ic, std::string_view attr, void** out, const char* who) {
    if (netlab::refport::has_ici_struct(ic, attr)) {
        void* built = netlab::refport::materialise_ici_struct(ic, attr);
        if (built == netlab::refport::ici_struct_unbuildable() || out == nullptr) return OPC_COMPCODE_FAILURE;
        if (built == nullptr) refuse_nil_the_reference_dereferences(ic, attr, who);
        *out = built;
        return OPC_COMPCODE_SUCCESS;
    }
    if (ici_attr_kind(ic, attr) != npk::FieldKind::String) return std::nullopt;
    auto text = kp::op_ici_attr_get_str(ic, attr);
    if (!text || out == nullptr) return OPC_COMPCODE_FAILURE;
    if (!text->empty()) {
        static thread_local std::string name;
        name = std::string(who) +
               " (a structure attribute carried as text, with no materialiser registered for it; finding K144)";
        netlab::refport::unimplemented(name.c_str());
    }
    refuse_nil_the_reference_dereferences(ic, attr, who);
    *out = nullptr;
    return OPC_COMPCODE_SUCCESS;
}

// Which ICI handles this translation unit allocated, and for each the object it is (finding K58).
//
// An ICI the C side creates is an OBJECT (packet::Ici::Identity): the copy an event or a packet
// carries shares its record. The second table goes back from that record to the block, so that
// op_intrpt_ici (), op_ev_ici () and op_pk_ici_get () answer with the very pointer op_ici_create
// returned -- which is what the reference's receiver holds, writes through and destroys.
// Membership and lookup only: nothing iterates either table and no result depends on a pointer
// value. One lock, because blocks are created and destroyed from every partition's thread; a
// block is only ever FOUND from the partition that made it, since a copy that leaves a partition
// is severed from its record first (ProcessorModule::post).
std::mutex& c_owned_ici_mutex() {
    static std::mutex m;
    return m;
}
std::unordered_set<const void*>& c_owned_icis() {
    static std::unordered_set<const void*> s;
    return s;
}
std::unordered_map<const void*, npk::Ici*>& c_ici_by_object() {
    static std::unordered_map<const void*, npk::Ici*> m;
    return m;
}
void note_c_owned_ici(npk::Ici* p) {
    const std::lock_guard lk(c_owned_ici_mutex());
    c_owned_icis().insert(p);
    c_ici_by_object()[p->object_key()] = p;
}
bool forget_c_owned_ici(const npk::Ici* p) {
    const std::lock_guard lk(c_owned_ici_mutex());
    if (c_owned_icis().erase(p) == 0) return false;
    c_ici_by_object().erase(p->object_key());
    return true;
}
// The block a carried copy stands for, or the copy itself when it stands for none (an ICI a
// native module installed, or one severed on its way from another partition).
npk::Ici* c_block_of(npk::Ici* carried) {
    if (carried == nullptr || carried->identity() != npk::Ici::Identity::Object) return carried;
    const std::lock_guard lk(c_owned_ici_mutex());
    const auto it = c_ici_by_object().find(carried->object_key());
    return it == c_ici_by_object().end() ? carried : it->second;
}


// One definition, shared with the prg shim; see netlab/refport/unimplemented.hpp.
using netlab::refport::unimplemented;

// A write or a destroy through an ICI that arrived from another partition. In the reference it
// reaches the sender's object; here the sender's object is in another thread's hands, the copy
// that arrived is a snapshot, and answering as if the write had happened -- or leaving the
// sender's block allocated for ever -- would be a silent default. Refused by name.
//
// The other half of the same rule is on the SENDER'S side: a write to an object while a snapshot
// of it is still on its way to another partition. In the reference the receiver would read the
// new value; here it reads the old one, and in one partition it reads the new one -- two answers
// by partitioning. Refused by name too, for a write at or before the snapshot's arrival.
void refuse_severed(const npk::Ici* i, const char* who) {
    static thread_local std::string name;
    if (i->identity() == npk::Ici::Identity::Severed) {
        name = std::string(who) + " (an ICI that arrived from another partition; finding K58)";
        unimplemented(name.c_str());
    }
    if (i->identity() != npk::Ici::Identity::Object) return;
    const auto now = kp::op_sim_time();
    if (now && i->in_flight_until() >= now->ps() && std::strncmp(who, "op_ici_destroy", 14) != 0) {
        name = std::string(who) + " (an ICI with a copy on its way to another partition; finding K58)";
        unimplemented(name.c_str());
    }
}

// The same abort, reachable from C. src/oma_ot_shim.c has to be C -- oma_ot.h includes the
// reference's own vos.h, which does not compile as C++ -- so it cannot call the inline C++ one.
extern "C" [[noreturn]] void netlab_refport_unimplemented(const char* name) { unimplemented(name); }

// Registered ICI structure-attribute print procedures; see op_ici_format_print_proc_set.
std::vector<std::tuple<std::string, std::string, ::SimT_Ici_Struct_Print_Meth>>& ici_print_procs() {
    static std::vector<std::tuple<std::string, std::string, ::SimT_Ici_Struct_Print_Meth>> t;
    return t;
}

// Handle conversions. The C side sees opaque structs; the C++ objects live on the heap and the
// pointer is the handle.
npk::Packet* pk(::Packet* p) { return reinterpret_cast<npk::Packet*>(p); }
const npk::Packet* pk(const ::Packet* p) { return reinterpret_cast<const npk::Packet*>(p); }
// For the KPs that consume the handle.
npk::Packet* take(::Packet* p) { return pk(p); }
::Packet* cpk(npk::Packet* p) { return reinterpret_cast<::Packet*>(p); }
npk::Ici* ici(::Ici* p) { return reinterpret_cast<npk::Ici*>(p); }
const npk::Ici* ici(const ::Ici* p) { return reinterpret_cast<const npk::Ici*>(p); }

// Field by field rather than by memcpy: the layouts are asserted above, but naming the members
// is what makes a later change to either side a compile error instead of silent garbage.
np::Stathandle in_sh(::Stathandle h) { return np::Stathandle{h.module, h.index, h.gen}; }
::Stathandle out_sh(const np::Stathandle& h) { return ::Stathandle{h.module, h.index, h.gen}; }
np::ProHandle in_ph(::Prohandle h) { return np::ProHandle{h.module, h.slot, h.gen}; }
::Prohandle out_ph(const np::ProHandle& h) { return ::Prohandle{h.module, h.slot, h.gen}; }
// Evhandle has no C spelling, so it does travel as bytes. The void* casts are deliberate: they
// tell the compiler this is a byte copy of a type whose layout the static_asserts above pin.
np::Evhandle in_ev(::Evhandle h) {
    np::Evhandle o{};
    // All zero is OPC_EV_HANDLE_INVALID (opnet.h): the default handle, which names no event.
    bool zero = true;
    for (unsigned char b : h._opaque.bytes) zero = zero && b == 0;
    if (zero) return o;
    std::memcpy(static_cast<void*>(&o), static_cast<const void*>(h._opaque.bytes), sizeof o);
    return o;
}
::Evhandle out_ev(const np::Evhandle& h) {
    ::Evhandle o{};
    std::memset(static_cast<void*>(&o), 0, sizeof o);
    std::memcpy(static_cast<void*>(o._opaque.bytes), static_cast<const void*>(&h), sizeof h);
    return o;
}

// Reference failure spellings.
constexpr ::Compcode ok_fail(bool ok) { return ok ? OPC_COMPCODE_SUCCESS : OPC_COMPCODE_FAILURE; }
template <class T>
::Compcode store(const np::KpResult<T>& r, T* out) {
    if (!r) return OPC_COMPCODE_FAILURE;
    if (out) *out = *r;
    return OPC_COMPCODE_SUCCESS;
}

// The one conversion the C/C++ seam needs: `Objid` is `int` (p_objid_type.h:30-31) and
// netlab::process::ObjId is std::uint32_t. The same 32 bits, which the static_asserts above pin;
// every crossing is spelled with one of these three so that a reinterpretation is never silent.
// GCC's -Wsign-conversion does not flag an implicit crossing here and Clang's does, which is how
// the omissions were found; the explicit form is what both compilers and a reader want.
constexpr np::ObjId oid(::Objid v) noexcept { return static_cast<np::ObjId>(v); }
constexpr ::Objid cid(np::ObjId v) noexcept { return static_cast<::Objid>(v); }
template <class Out, class T>
::Compcode store_as(const np::KpResult<T>& r, Out* out) {
    if (!r) return OPC_COMPCODE_FAILURE;
    if (out) *out = static_cast<Out>(*r);
    return OPC_COMPCODE_SUCCESS;
}

np::SimErrorKind error_kind(int severity) {
    switch (severity) {
        case OPC_SIM_ERROR_WARNING: return np::SimErrorKind::Warning;
        case OPC_SIM_ERROR_RECOVER: return np::SimErrorKind::Recover;
        case OPC_SIM_ERROR_DIAGNOSTIC: return np::SimErrorKind::Diagnostic;
        default: return np::SimErrorKind::Abort;
    }
}
const char* sv(const char* s) { return s ? s : ""; }

// op_prg_log_handle_create hands back a value type; ours owns std::strings, so the C side gets
// an index into this table. Append-only and never reordered, so the id is stable.
std::vector<np::ProcessorModule::LogHandle>& log_table() {
    static std::vector<np::ProcessorModule::LogHandle> t;
    return t;
}

// The odb print procedures take a NIL-terminated list of lines (2427 of 2455 reference call
// sites end in OPC_NIL). The KP layer takes three, so the lines are joined with newlines and
// handed over as one; dropping all but the first would lose most of every trace message. It
// lives out here and not beside its callers because a function inside `extern "C" {}` has C
// linkage even in an anonymous namespace, and clang refuses one that returns std::string.
// printf-style text for the three log-entry procedures. Out here for the reason join_lines is.
std::string vformat(const char* format, std::va_list ap) {
    std::va_list ap2;
    va_copy(ap2, ap);
    const int n = std::vsnprintf(nullptr, 0, format ? format : "", ap);
    std::string text;
    if (n > 0) {
        text.resize(static_cast<size_t>(n));
        std::vsnprintf(text.data(), static_cast<size_t>(n) + 1, format ? format : "", ap2);
    }
    va_end(ap2);
    return text;
}

// The interrupt kinds, both ways. opnet.h carries the kernel's numbers (p_irpt_const.h:22-45) and
// netlab::process::IntrptType carries ours; until finding K57 the header carried ours too and
// this was a cast. A kind the reference names and this product never raises has no translation,
// and the caller refuses it by name.
int c_intrpt(np::IntrptType t) {
    switch (t) {
        case np::IntrptType::BeginSim: return OPC_INTRPT_BEGSIM;
        case np::IntrptType::EndSim: return OPC_INTRPT_ENDSIM;
        case np::IntrptType::Stream: return OPC_INTRPT_STRM;
        case np::IntrptType::Self: return OPC_INTRPT_SELF;
        case np::IntrptType::Remote: return OPC_INTRPT_REMOTE;
        case np::IntrptType::Process: return OPC_INTRPT_PROCESS;
        case np::IntrptType::Stat: return OPC_INTRPT_STAT;
        case np::IntrptType::Access: return OPC_INTRPT_ACCESS;
        case np::IntrptType::Fail: return OPC_INTRPT_FAIL;
        case np::IntrptType::Recover: return OPC_INTRPT_RECOVER;
        case np::IntrptType::Regular: return OPC_INTRPT_REGULAR;
        case np::IntrptType::Procedure: return OPC_INTRPT_PROCEDURE;
        case np::IntrptType::Mcast: return OPC_INTRPT_MCAST;
        case np::IntrptType::Invalid: break;
    }
    return OPC_INTRPT_INVALID;
}
std::optional<np::IntrptType> k_intrpt(int t) {
    switch (t) {
        case OPC_INTRPT_BEGSIM: return np::IntrptType::BeginSim;
        case OPC_INTRPT_ENDSIM: return np::IntrptType::EndSim;
        case OPC_INTRPT_STRM: return np::IntrptType::Stream;
        case OPC_INTRPT_SELF: return np::IntrptType::Self;
        case OPC_INTRPT_REMOTE: return np::IntrptType::Remote;
        case OPC_INTRPT_PROCESS: return np::IntrptType::Process;
        case OPC_INTRPT_STAT: return np::IntrptType::Stat;
        case OPC_INTRPT_ACCESS: return np::IntrptType::Access;
        case OPC_INTRPT_FAIL: return np::IntrptType::Fail;
        case OPC_INTRPT_RECOVER: return np::IntrptType::Recover;
        case OPC_INTRPT_REGULAR: return np::IntrptType::Regular;
        case OPC_INTRPT_PROCEDURE: return np::IntrptType::Procedure;
        case OPC_INTRPT_MCAST: return np::IntrptType::Mcast;
        default: return std::nullopt;
    }
}

// Qwhandle is held BY VALUE in reference state (oms_bgutil.ex.c:1200 reads a member of one), so
// it travels as its nine members, named, in both directions.
np::kp::Qwhandle in_qw(const ::Qwhandle& h) {
    np::kp::Qwhandle o;
    o.est_start_time = h.est_start_time;
    o.residual_work_in_q = h.residual_work_in_q;
    o.prev_est_end_time = h.prev_est_end_time;
    o.est_job_work_proc = h.est_job_work_proc;
    o.est_job_inter_arrvl_proc = h.est_job_inter_arrvl_proc;
    o.long_interval_work_proc = h.long_interval_work_proc;
    o.long_interval_ia_num = h.long_interval_ia_num;
    o.long_interval_single_job_num = h.long_interval_single_job_num;
    o.status = h.status == SIMC_DIST_QWAIT_HANDLE_NEW    ? np::kp::QwaitStatus::New
               : h.status == SIMC_DIST_QWAIT_HANDLE_USED ? np::kp::QwaitStatus::Used
                                                         : np::kp::QwaitStatus::Invalid;
    return o;
}
::Qwhandle out_qw(const np::kp::Qwhandle& h) {
    ::Qwhandle o{};
    o.est_start_time = h.est_start_time;
    o.residual_work_in_q = h.residual_work_in_q;
    o.prev_est_end_time = h.prev_est_end_time;
    o.est_job_work_proc = h.est_job_work_proc;
    o.est_job_inter_arrvl_proc = h.est_job_inter_arrvl_proc;
    o.long_interval_work_proc = h.long_interval_work_proc;
    o.long_interval_ia_num = h.long_interval_ia_num;
    o.long_interval_single_job_num = h.long_interval_single_job_num;
    o.status = h.status == np::kp::QwaitStatus::New    ? SIMC_DIST_QWAIT_HANDLE_NEW
               : h.status == np::kp::QwaitStatus::Used ? SIMC_DIST_QWAIT_HANDLE_USED
                                                       : SIMC_DIST_QWAIT_HANDLE_INVALID;
    return o;
}

std::string join_lines(const char* first, std::va_list ap) {
    std::string out = first ? first : "";
    for (int i = 0; i < 64; ++i) {
        const char* next = va_arg(ap, const char*);
        if (!next) break;
        out += '\n';
        out += next;
    }
    return out;
}

}  // namespace

extern "C" {

// ---- simulation context ---------------------------------------------------------------------
OpT_Sim_Context* op_sim_context_ptr(void) {
    // One per thread: the reference's multi-threaded build threads this pointer through every
    // model entry point, and a partition thread here must not see another's state block.
    static thread_local OpT_Sim_Context ctx = {nullptr, nullptr};
    // A generated .pr.c reads _op_mod_state_ptr as ITS PROCESS'S state-variable block: that is
    // what FIN_PREAMBLE_CODE casts to <model>_state. While one runs, the FSM driver owns the
    // answer and nothing else may supply it -- two processes of one module have different blocks,
    // and module memory is not one of them. Outside a generated model the field keeps the
    // meaning it had before the FSM driver existed.
    if (void* sv = op_netlab_sv_current()) {
        ctx._op_mod_state_ptr = sv;
        return &ctx;
    }
    auto* m = kp::op_kp_module();
    ctx._op_mod_state_ptr = m ? kp::op_pro_modmem_access().value_or(nullptr) : nullptr;
    return &ctx;
}

// ---- op_prg_mem_* -----------------------------------------------------------------------------
void* op_prg_mem_alloc(size_t size) { return kp::op_prg_mem_alloc(size); }
void* op_prg_mem_realloc(void* ptr, size_t size) { return kp::op_prg_mem_realloc(ptr, size); }
void op_prg_mem_free(void* ptr) { kp::op_prg_mem_free(ptr); }
// FROM first, TO second -- the reference's order, which is the OPPOSITE of memcpy's and was
// reversed here until finding K33. kernel_include/op_kp_cover.h:1474 is
// `#define op_prg_mem_copy(fptr, tptr, size) Vos_Copy_Memory ((fptr), (tptr), (size))` and
// kernel_include/prg_prim_prototypes.h:105 names the parameters `from_ptr` and `to_ptr`. Our
// own kp::op_prg_mem_copy keeps destination-first, which is this project's convention for its
// C++ API, so the swap belongs at this boundary and nowhere else.
void op_prg_mem_copy(const void* from, void* to, size_t size) { kp::op_prg_mem_copy(to, from, size); }
void* op_prg_mem_copy_create(const void* src, unsigned size) { return kp::op_prg_mem_copy_create(src, size); }

char* op_prg_string_copy(const char* string) {
    const size_t n = std::strlen(sv(string)) + 1;
    char* p = static_cast<char*>(kp::op_prg_mem_alloc(n));
    if (p) std::memcpy(p, sv(string), n);
    return p;
}

// ---- op_prg_list_* ----------------------------------------------------------------------------
// These forward to the prg list in src/prg_c_shim.cpp rather than to netlab::process::kp, because
// opnet.h's List IS PrgT_List -- see the note on that typedef for the reference code that proves
// it. kp::List stays as it is and stays reachable from C++; it is simply not what a C `List*`
// points at, and casting one to the other (which this file used to do) would now be wrong.
::List* op_prg_list_create(void) { return prg_list_create(); }
void op_prg_list_init(::List* l) { prg_list_init(l); }
int op_prg_list_size(const ::List* l) { return prg_list_size(l); }
::Compcode op_prg_list_insert(::List* l, void* element, int position) {
    return ok_fail(prg_list_insert(l, element, position) == PrgC_Compcode_Success);
}
void* op_prg_list_access(const ::List* l, int position) { return prg_list_access(l, position); }
void* op_prg_list_remove(::List* l, int position) { return prg_list_remove(l, position); }
void op_prg_list_free(::List* l) { prg_list_free(l); }
::Compcode op_prg_list_insert_sorted(::List* l, void* element, OpT_Compare_Proc cmp) {
    return ok_fail(prg_list_insert_sorted(l, element, cmp) == PrgC_Compcode_Success);
}
::Compcode op_prg_list_sort(::List* l, OpT_Compare_Proc cmp) {
    return ok_fail(prg_list_sort(l, cmp) == PrgC_Compcode_Success);
}
void* op_prg_list_elem_find(const ::List* l, OpT_Compare_Proc cmp, const void* key, int* low_pos,
                            int* high_pos) {
    return prg_list_elem_find(l, cmp, key, low_pos, high_pos);
}
::Compcode op_prg_list_elems_copy(const ::List* from, ::List* to) {
    return ok_fail(prg_list_elems_copy(from, to) == PrgC_Compcode_Success);
}

::List* op_prg_str_decomp(const char* string, const char* delimiters) {
    return prg_str_decomp(string, delimiters);
}

// ---- op_prg_odb_* / logging ---------------------------------------------------------------------
void op_prg_odb_print_major(const char* l1, ...) {
    std::va_list ap;
    va_start(ap, l1);
    const std::string text = join_lines(l1, ap);
    va_end(ap);
    (void) kp::op_prg_odb_print_major(text);
}
void op_prg_odb_print_minor(const char* l1, ...) {
    std::va_list ap;
    va_start(ap, l1);
    const std::string text = join_lines(l1, ap);
    va_end(ap);
    (void) kp::op_prg_odb_print_minor(text);
}
::Boolean op_prg_odb_ltrace_active(const char* label) { return kp::op_prg_odb_ltrace_active(sv(label)); }
::Boolean op_prg_odb_trace_active(void) { return kp::op_prg_odb_trace_active(); }
::Boolean op_prg_odb_pktrace_active(const ::Packet* p) {
    return p ? kp::op_prg_odb_pktrace_active(*pk(p)) : OPC_FALSE;
}
void op_prg_odb_bkpt(const char* label) { kp::op_prg_odb_bkpt(sv(label)); }

::Log_Handle op_prg_log_handle_create(::Log_Category category, const char* class_name,
                                      const char* subclass, int max_entries) {
    ::Log_Handle out{0};
    auto r = kp::op_prg_log_handle_create(static_cast<int>(category), sv(class_name), sv(subclass), max_entries);
    if (!r) return out;
    log_table().push_back(*r);
    out.id = static_cast<unsigned>(log_table().size());  // 1-based; 0 is "invalid"
    return out;
}
void op_prg_log_entry_write(::Log_Handle handle, const char* format, ...) {
    // printf-style, unlike the odb print procedures: see the note in opnet.h.
    if (handle.id == 0 || handle.id > log_table().size()) return;
    std::va_list ap;
    va_start(ap, format);
    std::va_list ap2;
    va_copy(ap2, ap);
    const int n = std::vsnprintf(nullptr, 0, sv(format), ap);
    va_end(ap);
    std::string text;
    if (n > 0) {
        text.resize(static_cast<size_t>(n));
        std::vsnprintf(text.data(), static_cast<size_t>(n) + 1, sv(format), ap2);
    }
    va_end(ap2);
    (void) kp::op_prg_log_entry_write(log_table()[handle.id - 1], text);
}

// ---- op_sim_* ---------------------------------------------------------------------------------
double op_sim_time(void) { return kp::op_sim_time_sec().value_or(0.0); }
// Records the end, then DOES NOT RETURN -- finding K42. kp::op_sim_end keeps returning, because
// ours is a simulation TIME chosen as the minimum over every call (Network::end_simulation, with
// a module-id tie-break that the determinism contract rests on) and because our own C++ uses it
// that way at 65 sites. This boundary is the only place the reference's C reaches it, and there
// the reference's assumption is the opposite, so the two meanings part here and nowhere else.
void op_sim_end(const char* l1, const char* l2, const char* l3, const char* l4) {
    (void) kp::op_sim_end(sv(l1), sv(l2), sv(l3), sv(l4));
    std::string text;
    for (const char* part : {l1, l2, l3, l4}) {
        if (part == nullptr || *part == '\0') continue;
        if (!text.empty()) text += ' ';
        text += part;
    }
    throw netlab::refport::SimEnded{std::move(text)};
}
void op_sim_message(const char* l1, const char* l2) { (void) kp::op_sim_message(sv(l1), sv(l2)); }
void op_sim_error(int severity, const char* l1, const char* l2) {
    (void) kp::op_sim_error(error_kind(severity), sv(l1), sv(l2));
}
::Boolean op_sim_debug(void) { return kp::op_sim_debug(); }

// op_sim_info_get was NETLAB_NO_ANALOGUE here while kp::op_sim_info_get was fully implemented
// (process/src/kp.cpp:1284, reading the `output file name` simulation attribute) -- finding K35.
// The reference's prototype is kernel_include/sim_prim_prototypes.h:74, `prim_sim_info_get
// (OpT_Value_Type, SimT_Info_Type, void*)`, and it passes no buffer length: every one of the eight
// call sites in the studied installation asks for OPC_SIM_INFO_OUTPUT_FILE_NAME into a char array
// it sized itself, and the SMALLEST of those is 128 bytes (applications/gna_support.ex.c's
// temp_str). With no length to work from, a name that does not fit in 128 is refused rather than
// written -- truncating would hand the caller a wrong file name and copying would overflow its
// buffer, and the callers that check anything check this return.
//
// The numeric kinds, ELAPSED_TIME and EXECUTED_EVENTS, come from kp::op_sim_info_get_dbl, which
// says why the first is the fixed 0.0. The second is refused by name with more than one partition,
// not answered FAILURE: the one caller (starburst_end_sim_info.pr.c) does not test the return and
// would print an uninitialised double.
//
// The other five kinds of sim_prim_prototypes.h:27-37 are refused by name, not answered FAILURE:
// the one caller in the installation, utilities/oms/oms_sim_stat_collect.pr.c:105, asks for
// OPC_SIM_INFO_NETWORK_DIR into a buffer it never initialised, tests nothing, and prefixes the
// answer to the name of a file it then opens. This product reads no network model from a
// directory, so it has no directory to give; the release, patch level and build number are an
// OPNET installation's, and this product is not one. NETWORK_NAME has no caller at all; the
// `net_name` simulation attribute the reference's models read for it (oms_ext_file_support.ex.c:100)
// is reachable through op_ima_sim_attr_get.
::Compcode op_sim_info_get(int info_value_type, int info_type, void* value_ptr) {
    switch (info_type) {
        case OPC_SIM_INFO_OPNET_RELEASE:
            unimplemented("op_sim_info_get (OPC_SIM_INFO_OPNET_RELEASE) -- this product is not an "
                          "OPNET release");
        case OPC_SIM_INFO_OPNET_PATCH_LEVEL:
            unimplemented("op_sim_info_get (OPC_SIM_INFO_OPNET_PATCH_LEVEL) -- this product is not an "
                          "OPNET release");
        case OPC_SIM_INFO_OPNET_BUILD_NUMBER:
            unimplemented("op_sim_info_get (OPC_SIM_INFO_OPNET_BUILD_NUMBER) -- this product is not an "
                          "OPNET release");
        case OPC_SIM_INFO_NETWORK_NAME:
            unimplemented("op_sim_info_get (OPC_SIM_INFO_NETWORK_NAME) -- no reference caller, and "
                          "net_name holds it");
        case OPC_SIM_INFO_NETWORK_DIR:
            unimplemented("op_sim_info_get (OPC_SIM_INFO_NETWORK_DIR) -- no network model is read "
                          "from a directory");
        default:
            break;
    }
    if (value_ptr == nullptr) return OPC_COMPCODE_FAILURE;
    if (info_type == OPC_SIM_INFO_ELAPSED_TIME || info_type == OPC_SIM_INFO_EXECUTED_EVENTS) {
        auto v = kp::op_sim_info_get_dbl(info_type == OPC_SIM_INFO_ELAPSED_TIME ? kp::SimInfo::ElapsedTime
                                                                                : kp::SimInfo::ExecutedEvents);
        if (!v && v.error() == np::KpError::Unimplemented)
            unimplemented("op_sim_info_get (OPC_SIM_INFO_EXECUTED_EVENTS) with more than one partition");
        if (!v) return OPC_COMPCODE_FAILURE;
        if (info_value_type == OPC_IMA_DOUBLE) {
            *static_cast<double*>(value_ptr) = *v;
        } else if (info_value_type == OPC_IMA_INTEGER) {
            *static_cast<int*>(value_ptr) = static_cast<int>(*v);
        } else {
            return OPC_COMPCODE_FAILURE;
        }
        return OPC_COMPCODE_SUCCESS;
    }
    if (info_value_type != OPC_STRING) return OPC_COMPCODE_FAILURE;
    if (info_type != OPC_SIM_INFO_OUTPUT_FILE_NAME) return OPC_COMPCODE_FAILURE;
    auto name = kp::op_sim_info_get(kp::SimInfo::OutputFileName);
    if (!name) return OPC_COMPCODE_FAILURE;
    constexpr std::size_t kSmallestEvidencedCallerBuffer = 128;
    if (name->size() + 1 > kSmallestEvidencedCallerBuffer) return OPC_COMPCODE_FAILURE;
    std::memcpy(value_ptr, name->c_str(), name->size() + 1);
    return OPC_COMPCODE_SUCCESS;
}

// ---- op_stat_* --------------------------------------------------------------------------------
::Stathandle op_stat_reg(const char* stat_name, int index, int stat_mode) {
    auto r = kp::op_stat_reg(sv(stat_name), index,
                             stat_mode == OPC_STAT_GLOBAL ? np::StatScope::Global : np::StatScope::Local);
    return r ? out_sh(*r) : ::Stathandle{0, 0, 0};
}
::Stathandle op_stat_obj_reg(const char* stat_name, ::Objid objid, int index) {
    auto r = kp::op_stat_obj_reg(oid(objid), sv(stat_name), index, np::StatScope::Local);
    return r ? out_sh(*r) : ::Stathandle{0, 0, 0};
}
void op_stat_write(::Stathandle h, double value) { (void) kp::op_stat_write(in_sh(h), value); }
void op_stat_write_t(::Stathandle h, double value, double time) {
    (void) kp::op_stat_write_t(in_sh(h), value, time);
}
void op_stat_scalar_write(const char* stat_name, double value) {
    (void) kp::op_stat_scalar_write(sv(stat_name), value);
}
void op_stat_annotate(::Stathandle h, const char* text) { (void) kp::op_stat_annotate(in_sh(h), sv(text)); }
::Boolean op_stat_valid(::Stathandle h) { return kp::op_stat_valid(in_sh(h)); }
double op_stat_local_read(int instat_index) { return kp::op_stat_local_read(instat_index).value_or(OPC_DBL_INVALID); }
// Dimensioned statistics: the KP layer grew these in #190 (kp.cpp), so they are translated
// rather than stubbed. The scope argument is the reference's own OPC_STAT_LOCAL/GLOBAL.
::Compcode op_stat_dim_size_get(const char* stat_name, int stat_mode, int* size_ptr) {
    auto r = kp::op_stat_dim_size_get(sv(stat_name),
                                     stat_mode == OPC_STAT_GLOBAL ? np::StatScope::Global : np::StatScope::Local);
    return store(r, size_ptr);
}
::Compcode op_stat_obj_dim_size_get(const char* stat_name, ::Objid objid, int* size_ptr) {
    return store(kp::op_stat_obj_dim_size_get(sv(stat_name), oid(objid)), size_ptr);
}
::Compcode op_stat_rename(::Stathandle h, const char* display_name) {
    return ok_fail(kp::op_stat_rename(in_sh(h), sv(display_name)).has_value());
}

// ---- op_id_* / op_topo_* ------------------------------------------------------------------------
namespace {
// The reference's kernel has two answers where the KP has a value or an error, and they mean
// different things (finding K242): OPC_OBJID_NULL for an object that has no parent -- the top of
// the hierarchy -- and OPC_OBJID_INVALID for an id that names no object. Its own callers tell them
// apart: utilities/oms/oms_tan.ex.c:220-224 stops at NULL ("Top subnet is defined as a subnet
// without parent") and guards against INVALID separately, and wireless/smac/smart_mac.pr.c:468-503
// climbs `while ((parent_objid = op_topo_parent (child_objid)) != OPC_OBJID_NULL)`. Until
// 2026-12-31 both were INVALID here, and INVALID's parent is INVALID, so that climb never ended.
// op_id_parent and op_topo_parent are one primitive (kernel_include/op_kp_cover.h:511, 2203).
::Objid parent_c(::Objid objid) {
    auto r = kp::op_topo_parent(oid(objid));
    if (r) return cid(*r);
    return r.error() == np::KpError::NotFound ? OPC_OBJID_NULL : OPC_OBJID_INVALID;
}
}  // namespace
::Objid op_id_self(void) { return cid(kp::op_id_self().value_or(np::kInvalidObjId)); }
::Objid op_id_parent(::Objid objid) { return parent_c(objid); }
int op_id_to_type(::Objid objid) {
    auto r = kp::op_id_to_type(oid(objid));
    return r ? objtype_c(*r) : OPC_OBJTYPE_INVALID;
}
::Objid op_id_from_name(::Objid parent_objid, int objtype, const char* name) {
    return cid(kp::op_id_from_name(oid(parent_objid), objtype_of(objtype), sv(name))
        .value_or(np::kInvalidObjId));
}
::Boolean op_id_check(::Objid objid) { return kp::op_id_check(oid(objid)).value_or(false); }
::Objid op_topo_parent(::Objid objid) { return parent_c(objid); }
::Objid op_topo_child(::Objid parent_objid, int objtype, int index) {
    return cid(kp::op_topo_child(oid(parent_objid), objtype_of(objtype), index).value_or(np::kInvalidObjId));
}
int op_topo_child_count(::Objid parent_objid, int objtype) {
    return kp::op_topo_child_count(oid(parent_objid), objtype_of(objtype)).value_or(0);
}
::Objid op_topo_assoc(::Objid objid, int assoc, int objtype, int index) {
    return cid(kp::op_topo_assoc(oid(objid), static_cast<np::TopoAssoc>(assoc), objtype_of(objtype), index)
        .value_or(np::kInvalidObjId));
}
int op_topo_assoc_count(::Objid objid, int assoc, int objtype) {
    return kp::op_topo_assoc_count(oid(objid), static_cast<np::TopoAssoc>(assoc), objtype_of(objtype))
        .value_or(0);
}
// The objtype and index arguments were missing from the declaration of both of these; the KP
// layer's two KPs of the same name mean something ELSE, and until 2026-12-21 this forwarded to
// them and was wrong in both directions. kp::op_topo_connect_count takes a STREAM and answers how
// many modules it joins (always 1); kp::op_topo_connect takes a stream and a module and answers
// which module is at the other end. The reference's pair takes TWO MODULES and answers how many
// objects of a type run from the first to the second, and which one is at a given index -- so the
// old forwarding passed a module where a stream was expected, which fails InvalidObject and reads
// as 0, and dropped module_objid entirely. The effect was that the reference's own
// oms_tan_neighbor_streams_find could never find a stream pair: it saw 0 in both directions and
// returned OPC_COMPCODE_FAILURE for every argument. Finding K26.
//
// What they mean here is the reference's meaning, and it lives in the process layer now
// (Network::connections), because since finding K43 it has to answer for links between two nodes
// as well as for streams between two modules.
::Objid op_topo_connect(::Objid objid, ::Objid module_objid, int objtype, int index) {
    const auto found = kp::topo_connecting(oid(objid), oid(module_objid), objtype_of(objtype));
    if (!found || index < 0 || static_cast<std::size_t>(index) >= found->size()) return OPC_OBJID_INVALID;
    return cid((*found)[static_cast<std::size_t>(index)]);
}
int op_topo_connect_count(::Objid objid, ::Objid module_objid, int objtype) {
    const auto found = kp::topo_connecting(oid(objid), oid(module_objid), objtype_of(objtype));
    return found ? static_cast<int>(found->size()) : 0;
}
::Objid op_topo_object(int objtype, int index) {
    return cid(kp::op_topo_object(objtype_of(objtype), index).value_or(np::kInvalidObjId));
}
int op_topo_object_count(int objtype) {
    return kp::op_topo_object_count(objtype_of(objtype)).value_or(0);
}

// ---- op_ima_* ---------------------------------------------------------------------------------
namespace {
// The READ, decided 2026-12-22. A read of another partition's object is safe exactly when the
// object's attributes are not written during the run, and that is most reads there are -- every
// walk of the topology reads names and addresses set at build time. So it is not refused
// outright; it is refused when the object HAS been written during the run, and recorded
// otherwise so that a later write is the one refused (kp::attr_read_allowed).
void refuse_read_of_written(::Objid objid) {
    auto ok = kp::attr_read_allowed(oid(objid));
    if (ok && !*ok) unimplemented("op_ima_obj_attr_get (object of another partition, written during the run)");
}
}  // namespace
::Compcode op_ima_obj_attr_get_dbl(::Objid objid, const char* attr_name, double* value_ptr) {
    refuse_read_of_written(objid);
    return store(kp::op_ima_obj_attr_get_dbl(oid(objid), sv(attr_name)), value_ptr);
}
::Compcode op_ima_obj_attr_get_int32(::Objid objid, const char* attr_name, OpT_Int32* value_ptr) {
    refuse_read_of_written(objid);
    return store(kp::op_ima_obj_attr_get_int32(oid(objid), sv(attr_name)), value_ptr);
}
::Compcode op_ima_obj_attr_get_int64(::Objid objid, const char* attr_name, OpT_Int64* value_ptr) {
    refuse_read_of_written(objid);
    std::int64_t v = 0;
    if (!kp::op_ima_obj_attr_get(oid(objid), sv(attr_name), v)) return OPC_COMPCODE_FAILURE;
    if (value_ptr) *value_ptr = v;
    return OPC_COMPCODE_SUCCESS;
}
::Compcode op_ima_obj_attr_get_str(::Objid objid, const char* attr_name, int size, char* value) {
    refuse_read_of_written(objid);
    auto r = kp::op_ima_obj_attr_get_str(oid(objid), sv(attr_name));
    if (!r || !value || size <= 0) return OPC_COMPCODE_FAILURE;
    std::snprintf(value, static_cast<size_t>(size), "%s", r->c_str());
    return OPC_COMPCODE_SUCCESS;
}
::Compcode op_ima_obj_attr_get_objid(::Objid objid, const char* attr_name, ::Objid* value_ptr) {
    refuse_read_of_written(objid);
    return store_as(kp::op_ima_obj_attr_get_objid(oid(objid), sv(attr_name)), value_ptr);
}
::Compcode op_ima_obj_attr_get_toggle(::Objid objid, const char* attr_name, ::Boolean* value_ptr) {
    refuse_read_of_written(objid);
    auto r = kp::op_ima_obj_attr_get_toggle(oid(objid), sv(attr_name));
    if (!r) return OPC_COMPCODE_FAILURE;
    if (value_ptr) *value_ptr = *r ? OPC_TRUE : OPC_FALSE;
    return OPC_COMPCODE_SUCCESS;
}
// Finding K50. Reference code writes attributes of objects it does not own: tr_ring_id_resolve
// sets "Ring ID" on every MAC of a ring from whichever station registers first
// (tr/tr_addr_resolve_sup.ex.c:304). Inside one partition that is one write after another in a
// fixed order. Across two it is a write into memory another thread is running on, at a moment no
// rule fixes -- measured, a three-station ring split over two partitions ended differently from
// the same ring in one. So the write is refused in the procedure's name, before it happens.
namespace {
void refuse_foreign_write(::Objid objid) {
    auto mine = kp::object_in_callers_partition(oid(objid));
    if (mine && !*mine) unimplemented("op_ima_obj_attr_set (object of another partition)");
    // Its own object, but one a process of another partition has already read during this run:
    // that reader saw the value from before this write whatever the simulation times were.
    auto free = kp::attr_write_allowed(oid(objid));
    if (mine && free && !*free)
        unimplemented("op_ima_obj_attr_set (object another partition has read during the run)");
}
// A node's or a link's `condition` is how the reference FAILS it during a run: the kernel takes a
// disabled object out of service and interrupts the modules that asked for failure interrupts
// (oms_failrec_support.ex.c:549-591 and :656-695 write it for exactly that). Here a node or a link
// fails only through process::Network::fail / recover between runs: its whole timeline is known
// before the run, which is what makes "does this link carry this packet" the same in every
// partition (finding K150). The reference's own Failure Recovery node has its schedules read into
// that timeline before the run (src/refport_failrec.cpp), and its process then writes `condition`
// at each scheduled instant as the reference does. Such a write AGREES with the timeline -- the
// object is already in that state at that time -- and is accepted without storing anything; it is
// the run's own cross-check of the translation. Any other write of a node's or link's `condition`
// during the run would change an object other partitions may already have read past the writer's
// time, and is refused by name. Writing `condition` on any other object is not refused.
//
// Returns true when the write is accepted here (the caller stores nothing), false when it is not
// a `condition` write on a node or a link; does not return when it is one that disagrees.
// `value` is the written integer, or nullopt for a string, which never agrees.
bool condition_write_agrees(::Objid objid, const char* attr_name, std::optional<std::int64_t> value) {
    if (attr_name == nullptr || std::string_view(attr_name) != "condition") return false;
    switch (kp::op_id_to_type(oid(objid)).value_or(np::ObjType::Invalid)) {
        case np::ObjType::Node: case np::ObjType::NodeMobile: case np::ObjType::NodeSat:
        case np::ObjType::LinkSimplex: case np::ObjType::LinkDuplex: case np::ObjType::LinkBus:
        case np::ObjType::LinkTap:
            if (value && kp::condition_write_agrees(oid(objid), *value).value_or(false)) return true;
            unimplemented("op_ima_obj_attr_set (condition of a node or link: failing one during a run, "
                          "other than as its timeline already says)");
        default: return false;
    }
}
}  // namespace
::Compcode op_ima_obj_attr_set_dbl(::Objid objid, const char* attr_name, double value) {
    if (condition_write_agrees(objid, attr_name, static_cast<std::int64_t>(value))) return OPC_COMPCODE_SUCCESS;
    refuse_foreign_write(objid);
    return ok_fail(kp::op_ima_obj_attr_set_dbl(oid(objid), sv(attr_name), value).has_value());
}
::Compcode op_ima_obj_attr_set_int32(::Objid objid, const char* attr_name, OpT_Int32 value) {
    if (condition_write_agrees(objid, attr_name, value)) return OPC_COMPCODE_SUCCESS;
    refuse_foreign_write(objid);
    return ok_fail(kp::op_ima_obj_attr_set(oid(objid), sv(attr_name), np::AttrValue{static_cast<std::int64_t>(value)})
                       .has_value());
}
::Compcode op_ima_obj_attr_set_str(::Objid objid, const char* attr_name, const char* value) {
    if (condition_write_agrees(objid, attr_name, std::nullopt)) return OPC_COMPCODE_SUCCESS;
    refuse_foreign_write(objid);
    return ok_fail(kp::op_ima_obj_attr_set_str(oid(objid), sv(attr_name), sv(value)).has_value());
}
::Boolean op_ima_obj_attr_exists(::Objid objid, const char* attr_name) {
    return kp::op_ima_obj_attr_exists(oid(objid), sv(attr_name)).value_or(false);
}
::Compcode op_ima_sim_attr_get_dbl(const char* attr_name, double* value_ptr) {
    return store(kp::op_ima_sim_attr_get_dbl(sv(attr_name)), value_ptr);
}
::Compcode op_ima_sim_attr_get_int32(const char* attr_name, OpT_Int32* value_ptr) {
    return store(kp::op_ima_sim_attr_get_int32(sv(attr_name)), value_ptr);
}
::Compcode op_ima_sim_attr_get_str(const char* attr_name, size_t size, char* value) {
    auto r = kp::op_ima_sim_attr_get_str(sv(attr_name));
    if (!r || !value || size == 0) return OPC_COMPCODE_FAILURE;
    if (r->size() + 1 > size) return OPC_COMPCODE_FAILURE;
    std::memcpy(value, r->c_str(), r->size() + 1);
    return OPC_COMPCODE_SUCCESS;
}
::Boolean op_ima_sim_attr_exists(const char* attr_name) {
    return kp::op_ima_sim_attr_exists(sv(attr_name)).value_or(false);
}
::Compcode op_ima_obj_hname_get(::Objid objid, char* name, int size) {
    auto r = kp::op_ima_obj_hname_get(oid(objid));
    if (!r || !name || size <= 0) return OPC_COMPCODE_FAILURE;
    std::snprintf(name, static_cast<size_t>(size), "%s", r->c_str());
    return OPC_COMPCODE_SUCCESS;
}
// The node model's self description (sim/docs/node-models.md 1b). A name the node does not carry
// is OPC_COMPCODE_FAILURE with neither buffer touched: the kernel headers document only the
// Compcode (ima_prim_prototypes.h:133-135), and every caller in the reference reads the buffers
// only after SUCCESS (ip_dispatch.pr.c:909, ams_atm_layer_v3.pr.c:254). The stored comparator is
// the type written through the fifth argument; the headers leave three cases open, refused here.
::Compcode op_ima_obj_selfdesc_characteristic_get(::Objid objid, const char* characteristic_name, int dest_buffer_len,
                                                  char* dest_buffer_str,
                                                  OpT_Sim_Selfdesc_Characteristic_Type* dest_characteristic_type) {
    auto r = kp::op_ima_obj_selfdesc_characteristic_get(oid(objid), sv(characteristic_name));
    if (!r && r.error() == netlab::process::KpError::Unimplemented)
        unimplemented("op_ima_obj_selfdesc_characteristic_get (an object that is not a node: a module, link or "
                      "demand self description is not carried)");
    if (!r) return OPC_COMPCODE_FAILURE;
    if (r->comparator > OPC_SELFDESC_CHARACTERISTIC_CONTAINS)
        unimplemented("op_ima_obj_selfdesc_characteristic_get (a characteristic stored with the `is` comparator, "
                      "opnet_constants.h:288, which OpT_Sim_Selfdesc_Characteristic_Type has no member for, "
                      "p_ima_const.h:49-56)");
    if (dest_buffer_str == nullptr || dest_buffer_len <= 0 || r->value.size() >= static_cast<std::size_t>(dest_buffer_len))
        unimplemented("op_ima_obj_selfdesc_characteristic_get (a value that does not fit dest_buffer_len; what the "
                      "reference writes then is not documented, ima_prim_prototypes.h:133-135)");
    std::memcpy(dest_buffer_str, r->value.c_str(), r->value.size() + 1);
    if (dest_characteristic_type != nullptr) *dest_characteristic_type = r->comparator;
    return OPC_COMPCODE_SUCCESS;
}

// ---- op_intrpt_* ------------------------------------------------------------------------------
int op_intrpt_type(void) {
    auto r = kp::op_intrpt_type();
    return r ? c_intrpt(*r) : OPC_INTRPT_INVALID;
}
int op_intrpt_code(void) { return kp::op_intrpt_code().value_or(OPC_INT_INVALID); }
int op_intrpt_strm(void) { return kp::op_intrpt_strm().value_or(OPC_STRM_INVALID); }
int op_intrpt_stat(void) { return kp::op_intrpt_stat().value_or(OPC_INT_INVALID); }
double op_intrpt_stat_value(void) { return kp::op_intrpt_stat_value().value_or(OPC_DBL_INVALID); }
::Objid op_intrpt_source(void) { return cid(kp::op_intrpt_source().value_or(np::kInvalidObjId)); }
::Ici* op_intrpt_ici(void) {
    // The writable form: the reference installs an ICI by pointer and the callee writes its
    // answer into the caller's own ICI. op_intrpt_ici_mut is the pointer that does that; the
    // read-only snapshot would silently drop those writes.
    // Either way the answer is the sender's OWN block when the sender made one with
    // op_ici_create (finding K58): the receiver may destroy it, as 149 reference sites do.
    auto r = kp::op_intrpt_ici_mut();
    if (r) return reinterpret_cast<::Ici*>(c_block_of(*r));
    auto ro = kp::op_intrpt_ici();
    return ro ? reinterpret_cast<::Ici*>(c_block_of(const_cast<npk::Ici*>(*ro))) : nullptr;
}
void* op_intrpt_state_ptr_get(void) { return kp::op_intrpt_state_ptr_get().value_or(nullptr); }
::Evhandle op_intrpt_schedule_self(double time, int code) {
    auto r = kp::op_intrpt_schedule_self(time, code);
    return r ? out_ev(*r) : out_ev(np::Evhandle{});
}
::Evhandle op_intrpt_schedule_remote(double time, int code, ::Objid module_objid) {
    auto r = kp::op_intrpt_schedule_remote(time, code, oid(module_objid));
    return r ? out_ev(*r) : out_ev(np::Evhandle{});
}
::Evhandle op_intrpt_schedule_process(::Prohandle prohandle, double time, int code) {
    auto r = kp::op_intrpt_schedule_process(in_ph(prohandle), time, code);
    return r ? out_ev(*r) : out_ev(np::Evhandle{});
}
// A scheduled procedure runs outside any process invocation, so an op_sim_end inside it
// (ams_atm_ima_support.ex.c:701, :749) unwinds past RefProcess::run_invocation, the one place
// that caught it, and out of the kernel. The end is already recorded (op_sim_end above), so the
// unwind stops here, as it does there.
void run_scheduled_call(OpT_Sched_Call_Proc proc, void* a, int code) {
    if (!proc) return;
    try {
        netlab::refport::run_as_current_process(proc, a, code);
    } catch (const netlab::refport::SimEnded&) {
    }
}
::Evhandle op_intrpt_schedule_call(double time, int code, OpT_Sched_Call_Proc proc, void* state_ptr) {
    // The end-of-simulation marker is not a time (finding K54). No event exists for it until the
    // run ends, so the handle returned is the invalid one; none of the reference's 52 sites keeps
    // it. A refusal is NOT swallowed: the procedure would silently never run.
    if (time == static_cast<double>(OPC_INTRPT_SCHED_CALL_ENDSIM)) {
        // One refusal IS the reference's: from inside an endsim interrupt its kernel logs
        // `Cannot schedule endsim procedure call during delivery of ENDSIM interrupts` and goes
        // on (measured; Network::run_until has the provenance). The process layer has recorded
        // that as a run error, so it is not swallowed here either.
        if (!kp::schedule_call_at_endsim(code, [proc, code](void* a) { run_scheduled_call(proc, a, code); }, state_ptr) &&
            !kp::op_sim_at_end())
            unimplemented("op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM outside a running simulation)");
        return out_ev(np::Evhandle{});
    }
    auto r = kp::op_intrpt_schedule_call(time, code,
                                         [proc, code](void* a) { run_scheduled_call(proc, a, code); },
                                         state_ptr);
    return r ? out_ev(*r) : out_ev(np::Evhandle{});
}
::Compcode op_intrpt_force_remote(int code, ::Objid module_objid) {
    return ok_fail(kp::op_intrpt_force_remote(code, oid(module_objid)).has_value());
}
::Compcode op_intrpt_disable(int intrpt_type, int index, ::Boolean discard_pending) {
    const auto t = k_intrpt(intrpt_type);
    if (!t) unimplemented("op_intrpt_disable (an interrupt type this product never raises)");
    return ok_fail(kp::op_intrpt_disable(*t, index, discard_pending != 0).has_value());
}
::Compcode op_intrpt_enable(int intrpt_type, int index) {
    const auto t = k_intrpt(intrpt_type);
    if (!t) unimplemented("op_intrpt_enable (an interrupt type this product never raises)");
    return ok_fail(kp::op_intrpt_enable(*t, index).has_value());
}
::Compcode op_intrpt_enable_all(void) { return ok_fail(kp::op_intrpt_enable_all().has_value()); }
int op_intrpt_clear_self(void) { return static_cast<int>(kp::op_intrpt_clear_self().value_or(0)); }

// ---- op_ev_* ----------------------------------------------------------------------------------
// kp::op_ev_valid carries the meaning and the measurement behind it (finding K56). Between
// 2026-12-22's two rounds this procedure had its own, "issued AND still pending", which was
// wrong for the event being executed: the reference answers TRUE for that one.
::Boolean op_ev_valid(::Evhandle h) { return kp::op_ev_valid(in_ev(h)); }
::Boolean op_ev_pending(::Evhandle h) { const auto e = in_ev(h); return kp::op_ev_pending(e).value_or(false); }
::Compcode op_ev_cancel(::Evhandle h) { const auto e = in_ev(h); return ok_fail(kp::op_ev_cancel(e).has_value()); }
::Compcode op_ev_cancel_if_pending(::Evhandle h) {
    const auto e = in_ev(h);
    return ok_fail(kp::op_ev_cancel_if_pending(e).has_value());
}
::Compcode op_ev_cancel_if_valid(::Evhandle h) {
    const auto e = in_ev(h);
    return ok_fail(kp::op_ev_cancel_if_valid(e).has_value());
}
// A handle that names no event the kernel holds answers OPC_TIME_INVALID, which is what the
// constant is for (kernel_include/p_ev_const.h:36) and what fddi_mac_v4's fddi_tk_block tests
// for before it cancels a station's timer. "Holds" is op_ev_valid's meaning (finding K56).
// READ FROM THE HEADER AND THE CALLER, NOT MEASURED on the reference: no probe has asked
// op_ev_time about an executed or cancelled event. Until this the answer was the time the handle
// was issued for, whatever had become of the event.
double op_ev_time(::Evhandle h) {
    const auto e = in_ev(h);
    if (!kp::op_ev_valid(e)) return OPC_TIME_INVALID;
    return kp::op_ev_time(e).seconds();
}
int op_ev_code(::Evhandle h) { const auto e = in_ev(h); return kp::op_ev_code(e); }
int op_ev_type(::Evhandle h) { const auto e = in_ev(h); return c_intrpt(kp::op_ev_type(e)); }
OpT_uInt64 op_ev_id(::Evhandle h) { const auto e = in_ev(h); return kp::op_ev_id(e); }
::Boolean op_ev_equal(::Evhandle a, ::Evhandle b) {
    const auto ea = in_ev(a), eb = in_ev(b);
    return kp::op_ev_equal(ea, eb);
}
::Evhandle op_ev_current(void) {
    auto r = kp::op_ev_current();
    return r ? out_ev(*r) : out_ev(np::Evhandle{});
}
void* op_ev_state_install(void* state_ptr, void* print_proc) {
    auto r = kp::op_ev_state_install(state_ptr, print_proc);
    return r ? *r : nullptr;
}
void op_ev_id_str_get(::Evhandle h, char* id_str) {
    const auto e = in_ev(h);
    auto r = kp::op_ev_id_str_get(e);
    if (!id_str) return;
    std::snprintf(id_str, 64, "%s", r ? r->c_str() : "");
}
OpT_uInt64 op_ev_count(void) { return kp::op_ev_count(); }

// ---- op_strm_* --------------------------------------------------------------------------------
::Boolean op_strm_empty(int instrm_index) { return kp::op_strm_empty(instrm_index).value_or(true); }
::Compcode op_strm_flush(int instrm_index) { return ok_fail(kp::op_strm_flush(instrm_index).has_value()); }
::Compcode op_strm_access(int instrm_index) { return ok_fail(kp::op_strm_access(instrm_index).has_value()); }
int op_strm_max_index_in(void) { return kp::op_strm_max_index_in().value_or(-1); }
int op_strm_max_index_out(void) { return kp::op_strm_max_index_out().value_or(-1); }

// ---- op_subq_* / op_q_* -------------------------------------------------------------------------
int op_subq_pk_insert(int subq_index, ::Packet* pkptr, int position) {
    if (!pkptr) return OPC_QINS_FAIL;
    std::unique_ptr<npk::Packet> owned(take(pkptr));
    auto r = kp::op_subq_pk_insert(subq_index, std::move(*owned), position);
    if (!r) return OPC_QINS_FAIL;
    return *r == np::QIns::Ok ? OPC_QINS_OK : OPC_QINS_FAIL;
}
::Packet* op_subq_pk_remove(int subq_index, int position) {
    auto r = kp::op_subq_pk_remove(subq_index, position);
    if (!r) return nullptr;
    return cpk(new npk::Packet(std::move(*r)));
}
::Packet* op_subq_pk_access(int subq_index, int position) {
    auto r = kp::op_subq_pk_access(subq_index, position);
    // Borrowed, as in the reference: the packet stays in the subqueue and must not be destroyed.
    return r ? cpk(const_cast<npk::Packet*>(*r)) : nullptr;
}
::Boolean op_subq_empty(int subq_index) { return kp::op_subq_empty(subq_index).value_or(true); }
::Compcode op_subq_flush(int subq_index) { return ok_fail(kp::op_subq_flush(subq_index).has_value()); }
// The kernel's eight statistics (p_q_const.h:85-92) against QStat, which is this product's own and
// has no "in" pair: the kernel's IN_PKSIZE and IN_BITSIZE have no reference caller in the studied
// installation and no stated meaning in the header, so they are refused by name rather than
// guessed at. Anything else is not a statistic and answers OPC_DBL_INVALID.
// C++ linkage: it returns a C++ type, and Clang refuses that of a function with C linkage.
extern "C++" {
static std::optional<np::QStat> qstat_of(int stat, const char* who) {
    switch (stat) {
        case OPC_QSTAT_PKSIZE: return np::QStat::PkSize;
        case OPC_QSTAT_BITSIZE: return np::QStat::BitSize;
        case OPC_QSTAT_FREE_PKSIZE: return np::QStat::FreePkSize;
        case OPC_QSTAT_FREE_BITSIZE: return np::QStat::FreeBitSize;
        case OPC_QSTAT_DELAY: return np::QStat::Delay;
        case OPC_QSTAT_OVERFLOWS: return np::QStat::Overflows;
        case OPC_QSTAT_IN_PKSIZE:
        case OPC_QSTAT_IN_BITSIZE: unimplemented(who);
        default: return std::nullopt;
    }
}
}  // extern "C++"
double op_subq_stat(int subq_index, int stat) {
    const auto s = qstat_of(stat, "op_subq_stat (OPC_QSTAT_IN_PKSIZE / OPC_QSTAT_IN_BITSIZE)");
    return s ? kp::op_subq_stat(subq_index, *s).value_or(OPC_DBL_INVALID) : OPC_DBL_INVALID;
}
::Boolean op_q_empty(void) { return kp::op_q_empty().value_or(true); }
::Compcode op_q_flush(void) { return ok_fail(kp::op_q_flush().has_value()); }
double op_q_stat(int stat) {
    const auto s = qstat_of(stat, "op_q_stat (OPC_QSTAT_IN_PKSIZE / OPC_QSTAT_IN_BITSIZE)");
    return s ? kp::op_q_stat(*s).value_or(OPC_DBL_INVALID) : OPC_DBL_INVALID;
}
double op_q_insert_time(const ::Packet* pkptr) {
    if (!pkptr) return OPC_DBL_INVALID;
    auto r = kp::op_q_insert_time(*pk(pkptr));
    return r ? r->seconds() : OPC_DBL_INVALID;
}
double op_q_wait_time(const ::Packet* pkptr) {
    if (!pkptr) return OPC_DBL_INVALID;
    auto r = kp::op_q_wait_time(*pk(pkptr));
    return r ? r->seconds() : OPC_DBL_INVALID;
}

// ---- op_dist_* --------------------------------------------------------------------------------
::Distribution* op_dist_load(const char* name, double arg0, double arg1) {
    // "powerfunction" is the spelling oms_dist_load_from_string gives `power function` before it
    // loads it (ref/src/oms_dist_support.ex.c:157-158); the KP knows it with the blank or the
    // underscore.
    std::string_view n = sv(name);
    if (n == "powerfunction") n = "power_function";
    auto r = kp::op_dist_load(n, arg0, arg1);
    if (!r) return nullptr;
    return reinterpret_cast<::Distribution*>(new netlab::rng::Distribution(std::move(*r)));
}
double op_dist_outcome(::Distribution* d) {
    if (!d) return OPC_DBL_INVALID;
    return kp::op_dist_outcome(*reinterpret_cast<netlab::rng::Distribution*>(d)).value_or(OPC_DBL_INVALID);
}
double op_dist_uniform(double limit) { return kp::op_dist_uniform(limit).value_or(OPC_DBL_INVALID); }
double op_dist_exponential(double mean) { return kp::op_dist_exponential(mean).value_or(OPC_DBL_INVALID); }
void op_dist_unload(::Distribution* d) { delete reinterpret_cast<netlab::rng::Distribution*>(d); }

// ---- op_pk_* ----------------------------------------------------------------------------------
::Packet* op_pk_create(int size_bits) {
    auto r = kp::op_pk_create(static_cast<std::uint64_t>(size_bits < 0 ? 0 : size_bits));
    return r ? cpk(new npk::Packet(std::move(*r))) : nullptr;
}
::Packet* op_pk_create_fmt(const char* format_name) {
    auto r = kp::op_pk_create_fmt(sv(format_name));
    return r ? cpk(new npk::Packet(std::move(*r))) : nullptr;
}
void op_pk_destroy(::Packet* pkptr) {
    if (!pkptr) return;
    std::unique_ptr<npk::Packet> owned(take(pkptr));
    (void) kp::op_pk_destroy(*owned);
}
::Packet* op_pk_copy(const ::Packet* pkptr) {
    if (!pkptr) return nullptr;
    auto r = kp::op_pk_copy(*pk(pkptr));
    return r ? cpk(new npk::Packet(std::move(*r))) : nullptr;
}
OpT_Packet_Id op_pk_id(const ::Packet* pkptr) {
    if (!pkptr) return 0;
    auto r = kp::op_pk_id(*pk(pkptr));
    return r ? static_cast<OpT_Packet_Id>(*r) : 0;
}
OpT_Packet_Id op_pk_tree_id(const ::Packet* pkptr) {
    if (!pkptr) return 0;
    auto r = kp::op_pk_tree_id(*pk(pkptr));
    return r ? static_cast<OpT_Packet_Id>(*r) : 0;
}
void op_pk_id_str_get(OpT_Packet_Id pk_id, char* id_str) {
    if (id_str) std::snprintf(id_str, 32, "%llu", static_cast<unsigned long long>(pk_id));
}
double op_pk_creation_time_get(const ::Packet* pkptr) {
    if (!pkptr) return OPC_DBL_INVALID;
    auto r = kp::op_pk_creation_time_get(*pk(pkptr));
    return r ? r->seconds() : OPC_DBL_INVALID;
}
::Objid op_pk_creation_mod_get(const ::Packet* pkptr) {
    if (!pkptr) return OPC_OBJID_INVALID;
    return cid(kp::op_pk_creation_mod_get(*pk(pkptr)).value_or(np::kInvalidObjId));
}
OpT_Packet_Size op_pk_total_size_get(const ::Packet* pkptr) {
    if (!pkptr) return 0;
    auto r = kp::op_pk_total_size_get(*pk(pkptr));
    return r ? static_cast<OpT_Packet_Size>(*r) : 0;
}
::Compcode op_pk_total_size_set(::Packet* pkptr, OpT_Packet_Size size_bits) {
    if (!pkptr || size_bits < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_total_size_set(*pk(pkptr), static_cast<std::uint64_t>(size_bits)).has_value());
}
OpT_Packet_Size op_pk_bulk_size_get(const ::Packet* pkptr) {
    if (!pkptr) return 0;
    auto r = kp::op_pk_bulk_size_get(*pk(pkptr));
    return r ? static_cast<OpT_Packet_Size>(*r) : 0;
}
::Compcode op_pk_bulk_size_set(::Packet* pkptr, OpT_Packet_Size size_bits) {
    if (!pkptr || size_bits < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_bulk_size_set(*pk(pkptr), static_cast<std::uint64_t>(size_bits)).has_value());
}
::Compcode op_pk_format(const ::Packet* pkptr, char* format_name) {
    if (!pkptr) return OPC_COMPCODE_FAILURE;
    auto r = kp::op_pk_format(*pk(pkptr));
    if (!r || !format_name) return OPC_COMPCODE_FAILURE;
    std::snprintf(format_name, 128, "%s", r->c_str());
    return OPC_COMPCODE_SUCCESS;
}
void op_pk_print(const ::Packet* pkptr) { if (pkptr) (void) kp::op_pk_print(*pk(pkptr)); }

::Compcode op_pk_nfd_set_int32(::Packet* p, const char* f, OpT_Int32 v) {
    return p ? ok_fail(kp::op_pk_nfd_set_int32(*pk(p), sv(f), v).has_value()) : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_nfd_set_int64(::Packet* p, const char* f, OpT_Int64 v) {
    return p ? ok_fail(kp::op_pk_nfd_set_int64(*pk(p), sv(f), v).has_value()) : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_nfd_set_dbl(::Packet* p, const char* f, double v) {
    return p ? ok_fail(kp::op_pk_nfd_set_dbl(*pk(p), sv(f), v).has_value()) : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_nfd_set_objid(::Packet* p, const char* f, ::Objid v) {
    return p ? ok_fail(kp::op_pk_nfd_set_objid(*pk(p), sv(f), oid(v)).has_value()) : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_nfd_set_pkid(::Packet* p, const char* f, OpT_Packet_Id v) {
    return p ? ok_fail(kp::op_pk_nfd_set_int64(*pk(p), sv(f), static_cast<std::int64_t>(v)).has_value())
             : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_nfd_set_pkt(::Packet* p, const char* f, ::Packet* inner) {
    if (!p || !inner) return OPC_COMPCODE_FAILURE;
    std::unique_ptr<npk::Packet> owned(take(inner));
    return ok_fail(kp::op_pk_nfd_set_pkt(*pk(p), sv(f), std::move(*owned)).has_value());
}
::Compcode op_pk_nfd_get_int32(const ::Packet* p, const char* f, OpT_Int32* out) {
    return p ? store(kp::op_pk_nfd_get_int32(*pk(p), sv(f)), out) : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_nfd_get_int64(const ::Packet* p, const char* f, OpT_Int64* out) {
    return p ? store(kp::op_pk_nfd_get_int64(*pk(p), sv(f)), out) : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_nfd_get_dbl(const ::Packet* p, const char* f, double* out) {
    return p ? store(kp::op_pk_nfd_get_dbl(*pk(p), sv(f)), out) : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_nfd_get_objid(const ::Packet* p, const char* f, ::Objid* out) {
    return p ? store_as(kp::op_pk_nfd_get_objid(*pk(p), sv(f)), out) : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_nfd_get_pkid(const ::Packet* p, const char* f, OpT_Packet_Id* out) {
    if (!p) return OPC_COMPCODE_FAILURE;
    auto r = kp::op_pk_nfd_get_int64(*pk(p), sv(f));
    if (!r) return OPC_COMPCODE_FAILURE;
    if (out) *out = static_cast<OpT_Packet_Id>(*r);
    return OPC_COMPCODE_SUCCESS;
}
::Compcode op_pk_nfd_get_pkt(::Packet* p, const char* f, ::Packet** out) {
    if (!p) return OPC_COMPCODE_FAILURE;
    auto r = kp::op_pk_nfd_get_pkt(*pk(p), sv(f));
    if (!r) return OPC_COMPCODE_FAILURE;
    if (out) *out = cpk(new npk::Packet(std::move(*r)));
    return OPC_COMPCODE_SUCCESS;
}
::Compcode op_pk_nfd_access_pkt(const ::Packet* p, const char* f, ::Packet** out) {
    if (!p) return OPC_COMPCODE_FAILURE;
    auto r = kp::op_pk_nfd_access_pkt(*pk(p), sv(f));
    if (!r) return OPC_COMPCODE_FAILURE;
    if (out) *out = cpk(new npk::Packet(std::move(*r)));
    return OPC_COMPCODE_SUCCESS;
}
::Boolean op_pk_nfd_is_set(const ::Packet* p, const char* f) {
    return p ? kp::op_pk_nfd_is_set(*pk(p), sv(f)).value_or(false) : OPC_FALSE;
}
::Boolean op_pk_nfd_exists(const ::Packet* p, const char* f) {
    return p ? kp::op_pk_nfd_exists(*pk(p), sv(f)).value_or(false) : OPC_FALSE;
}
::Compcode op_pk_nfd_strip(::Packet* p, const char* f) {
    return p ? ok_fail(kp::op_pk_nfd_strip(*pk(p), sv(f)).has_value()) : OPC_COMPCODE_FAILURE;
}
// Returns the size, not a completion code: all 12 reference call sites use the value.
::OpT_Packet_Size op_pk_nfd_size(const ::Packet* p, const char* f) {
    if (!p) return OPC_FIELD_SIZE_INVALID;
    auto r = kp::op_pk_nfd_size(*pk(p), sv(f));
    return r ? static_cast<::OpT_Packet_Size>(*r) : OPC_FIELD_SIZE_INVALID;
}
int op_pk_nfd_name_to_index(const ::Packet* p, const char* f) {
    if (!p) return OPC_FIELD_INDEX_INVALID;
    auto r = kp::op_pk_nfd_name_to_index(*pk(p), sv(f));
    return r ? static_cast<int>(*r) : OPC_FIELD_INDEX_INVALID;
}
namespace {
int field_type_code(npk::FieldKind k) {
    switch (k) {
        case npk::FieldKind::UInt:
        case npk::FieldKind::Int: return OPC_FIELD_TYPE_INTEGER;
        case npk::FieldKind::Double: return OPC_FIELD_TYPE_DOUBLE;
        case npk::FieldKind::Packet: return OPC_FIELD_TYPE_PACKET;
        case npk::FieldKind::String:
        case npk::FieldKind::Bytes:
        case npk::FieldKind::Struct: return OPC_FIELD_TYPE_STRUCT;
    }
    return OPC_FIELD_TYPE_UNSPEC;
}
}  // namespace
int op_pk_nfd_type(const ::Packet* p, const char* f) {
    if (!p) return OPC_FIELD_TYPE_UNSPEC;
    auto r = kp::op_pk_nfd_type(*pk(p), sv(f));
    return r ? field_type_code(*r) : OPC_FIELD_TYPE_UNSPEC;
}
int op_pk_fd_type(const ::Packet* p, int i) {
    if (!p || i < 0) return OPC_FIELD_TYPE_UNSPEC;
    auto r = kp::op_pk_fd_type(*pk(p), static_cast<std::size_t>(i));
    return r ? field_type_code(*r) : OPC_FIELD_TYPE_UNSPEC;
}
int op_pk_name_to_index(const char* format_name, const char* field_name) {
    auto r = kp::op_pk_name_to_index(sv(format_name), sv(field_name));
    return r ? static_cast<int>(*r) : OPC_FIELD_INDEX_INVALID;
}

// A field size as the kernel's procedures take it (OpT_Packet_Size, pk_prim_prototypes.h:175-187).
// OPC_FIELD_SIZE_UNCHANGED (p_pk_const.h:50, the size op_pk_fd_set2_* pass) asks for the size the
// field already has; field_bits alone cannot know it and refuses it by name (until finding K57 the
// constant was an int of ours, fell into "negative means zero" below and silently set the field's
// size to nothing), and the six setters of one field ask sized_bits, which can. The variadic
// op_pk_fd_set reads its size as an int -- a call site passes a
// literal there -- so it is recognised by its low 32 bits as well.
namespace {
unsigned field_bits(::OpT_Packet_Size size_bits, const char* who) {
    if (size_bits == OPC_FIELD_SIZE_UNCHANGED || size_bits == static_cast<int>(OPC_FIELD_SIZE_UNCHANGED)) {
        static thread_local std::string name;
        name = std::string(who) + " (OPC_FIELD_SIZE_UNCHANGED)";
        unimplemented(name.c_str());
    }
    return static_cast<unsigned>(size_bits < 0 ? 0 : size_bits);
}
// The size a setter of a FIELD OF THIS PACKET passes on. OPC_FIELD_SIZE_UNCHANGED keeps what the
// field has: a declared field's size is its declaration, or what op_pk_nfd_size_set or a structure
// setter gave it in this packet (packet::Record::resize_at, finding K6), which these setters leave
// as it is (fd_set_number and op_pk_fd_set_pkt ignore the size for one), and a numbered field keeps the
// size it was set with, 0 for a new one -- the rule struct_bits below applies to a structure,
// whose UNCHANGED case was measured (finding K6). The reference's WLAN MAC passes it on 140
// calls of op_pk_fd_set_int32, _ptr and _pkt, every one on a declared field.
unsigned sized_bits(const npk::Packet& p, std::size_t index, ::OpT_Packet_Size size, const char* who) {
    if (size != OPC_FIELD_SIZE_UNCHANGED && size != static_cast<int>(OPC_FIELD_SIZE_UNCHANGED))
        return field_bits(size, who);
    // An empty handle has no record to ask; the setter it is passed to fails on it.
    if (!p.valid()) return 0;
    if (const auto* sp = p.rec().find_sparse(index)) return sp->def.bits;
    return 0;
}
}  // namespace
::Compcode op_pk_fd_set_int32(::Packet* p, int i, OpT_Int32 v, ::OpT_Packet_Size size_bits) {
    if (!p || i < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_fd_set_int32(*pk(p), static_cast<size_t>(i), v,
                                          sized_bits(*pk(p), static_cast<std::size_t>(i), size_bits, "op_pk_fd_set_int32"))
                       .has_value());
}
::Compcode op_pk_fd_set_int64(::Packet* p, int i, OpT_Int64 v, ::OpT_Packet_Size size_bits) {
    if (!p || i < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_fd_set_int64(*pk(p), static_cast<size_t>(i), v,
                                          sized_bits(*pk(p), static_cast<std::size_t>(i), size_bits, "op_pk_fd_set_int64"))
                       .has_value());
}
::Compcode op_pk_fd_set_dbl(::Packet* p, int i, double v, ::OpT_Packet_Size size_bits) {
    if (!p || i < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_fd_set_dbl(*pk(p), static_cast<size_t>(i), v,
                                        sized_bits(*pk(p), static_cast<std::size_t>(i), size_bits, "op_pk_fd_set_dbl"))
                       .has_value());
}
::Compcode op_pk_fd_set_objid(::Packet* p, int i, ::Objid v, ::OpT_Packet_Size size_bits) {
    if (!p || i < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_fd_set_objid(*pk(p), static_cast<size_t>(i), oid(v),
                                          sized_bits(*pk(p), static_cast<std::size_t>(i), size_bits, "op_pk_fd_set_objid"))
                       .has_value());
}
::Compcode op_pk_fd_set_pkid(::Packet* p, int i, OpT_Packet_Id v, ::OpT_Packet_Size size_bits) {
    if (!p || i < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_fd_set_pkid(*pk(p), static_cast<size_t>(i), static_cast<npk::PacketId>(v),
                                         sized_bits(*pk(p), static_cast<std::size_t>(i), size_bits, "op_pk_fd_set_pkid"))
                       .has_value());
}
::Compcode op_pk_fd_set_pkt(::Packet* p, int i, ::Packet* inner, ::OpT_Packet_Size size_bits) {
    if (!p || !inner || i < 0) return OPC_COMPCODE_FAILURE;
    std::unique_ptr<npk::Packet> owned(take(inner));
    return ok_fail(kp::op_pk_fd_set_pkt(*pk(p), static_cast<size_t>(i), std::move(*owned),
                                        sized_bits(*pk(p), static_cast<std::size_t>(i), size_bits, "op_pk_fd_set_pkt"))
                       .has_value());
}
::Compcode op_pk_fd_get_int32(const ::Packet* p, int i, OpT_Int32* out) {
    return (p && i >= 0) ? store(kp::op_pk_fd_get_int32(*pk(p), static_cast<size_t>(i)), out) : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_fd_get_int64(const ::Packet* p, int i, OpT_Int64* out) {
    return (p && i >= 0) ? store(kp::op_pk_fd_get_int64(*pk(p), static_cast<size_t>(i)), out) : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_fd_get_dbl(const ::Packet* p, int i, double* out) {
    return (p && i >= 0) ? store(kp::op_pk_fd_get_dbl(*pk(p), static_cast<size_t>(i)), out) : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_fd_get_objid(const ::Packet* p, int i, ::Objid* out) {
    return (p && i >= 0) ? store_as(kp::op_pk_fd_get_objid(*pk(p), static_cast<size_t>(i)), out) : OPC_COMPCODE_FAILURE;
}
::Compcode op_pk_fd_get_pkid(const ::Packet* p, int i, OpT_Packet_Id* out) {
    if (!p || i < 0) return OPC_COMPCODE_FAILURE;
    auto r = kp::op_pk_fd_get_pkid(*pk(p), static_cast<size_t>(i));
    if (!r) return OPC_COMPCODE_FAILURE;
    if (out) *out = static_cast<OpT_Packet_Id>(*r);
    return OPC_COMPCODE_SUCCESS;
}
::Compcode op_pk_fd_get_pkt(::Packet* p, int i, ::Packet** out) {
    if (!p || i < 0) return OPC_COMPCODE_FAILURE;
    auto r = kp::op_pk_fd_get_pkt(*pk(p), static_cast<size_t>(i));
    if (!r) return OPC_COMPCODE_FAILURE;
    if (out) *out = cpk(new npk::Packet(std::move(*r)));
    return OPC_COMPCODE_SUCCESS;
}
::Boolean op_pk_fd_is_set(const ::Packet* p, int i) {
    return (p && i >= 0) ? kp::op_pk_fd_is_set(*pk(p), static_cast<size_t>(i)).value_or(false) : OPC_FALSE;
}
int op_pk_fd_max_index(const ::Packet* p) {
    if (!p) return OPC_FIELD_INDEX_INVALID;
    auto r = kp::op_pk_fd_max_index(*pk(p));
    return r ? static_cast<int>(*r) : OPC_FIELD_INDEX_INVALID;
}
::OpT_Packet_Size op_pk_fd_size(const ::Packet* p, int i) {
    if (!p || i < 0) return OPC_FIELD_SIZE_INVALID;
    auto r = kp::op_pk_fd_size(*pk(p), static_cast<size_t>(i));
    return r ? static_cast<::OpT_Packet_Size>(*r) : OPC_FIELD_SIZE_INVALID;
}
::Compcode op_pk_fd_strip(::Packet* p, int i) {
    return (p && i >= 0) ? ok_fail(kp::op_pk_fd_strip(*pk(p), static_cast<size_t>(i)).has_value())
                         : OPC_COMPCODE_FAILURE;
}

// The second argument of both procedures is a packet FORMAT name, not a field name:
// pk_prim_prototypes.h:116-122 calls it `format_name`, and of the 24 call sites of the access form
// in the 555 sources 20 pass "bgutil_tracer", 2 "demand_info" and oms_rr.ex.c:239 a format a
// callback was registered for. Until 2026-12-22 both took it for the name of a packet-valued
// FIELD; the first reference caller to reach either was oms_rr_route_pkt_get, and it found
// nothing (finding K62).
//
// The 24th site is ip/ip_qos_support.ex.c:1146, which passes "data". There is a FIELD of that
// name in ip_dgram_v4 and no format of that name in the installation (`find ~/opnet_std/std
// -iname data.pk.m` is empty, where bgutil_tracer.pk.m and demand_info.pk.m exist). Read with the
// kernel's prototype that call always fails and the `&&` it stands in skips the tracer's port
// information without a word; whether the kernel is more forgiving than its header is
// UNVERIFIED, and that file is not ported.
//
// "Encapsulated" in the reference is "carried in a packet-valued field, at any depth"; here it is
// that or this product's own payload chain. The search is depth first: the packet's payload, its
// format's packet fields in declaration order, then its numbered packet fields in index order.
namespace {
const npk::Packet* encapsulated_of_format(const npk::Packet& outer, std::string_view format) {
    const auto matches = [format](const npk::Packet& candidate) {
        return candidate.valid() && candidate.format() && candidate.format()->name() == format;
    };
    const auto descend = [&](const npk::Packet& inner) -> const npk::Packet* {
        if (!inner.valid()) return nullptr;
        return matches(inner) ? &inner : encapsulated_of_format(inner, format);
    };
    if (!outer.valid()) return nullptr;
    if (const npk::Packet* inner = outer.payload(); inner != nullptr)
        if (const npk::Packet* found = descend(*inner)) return found;
    const auto in_value = [&](const npk::Value& v) -> const npk::Packet* {
        if (v.index() != 5) return nullptr;
        const auto& nested = std::get<5>(v);
        return nested ? descend(*nested) : nullptr;
    };
    if (outer.format()) {
        const std::size_t count = outer.format()->fields().size();
        for (std::size_t i = 0; i < count; ++i)
            if (outer.format()->fields()[i].kind == npk::FieldKind::Packet)
                if (const npk::Packet* found = in_value(outer.rec().at(i))) return found;
    }
    for (const auto& s : outer.rec().sparse())
        if (const npk::Packet* found = in_value(s.value)) return found;
    return nullptr;
}
}  // namespace

// The get form with a format name is NOT a removal. MEASURED 2026-12-22 on the reference kernel
// (probe ~/netlab-oracles/opnet/ema/src/NLENCmk.em.c, mode 6): it succeeds, the packet it hands
// back is not the encapsulated one, the outer packet's field is still set, and the access form
// asked afterwards still finds the original in place. So it is a copy for the caller to own, and
// the search is the access form's. No reference source calls it. With no name it is this
// product's own payload form.
::Compcode op_pk_encap_pk_get(::Packet* p, const char* f, ::Packet** out) {
    if (!p) return OPC_COMPCODE_FAILURE;
    if (f && *f) {
        const npk::Packet* found = encapsulated_of_format(*pk(p), f);
        if (found == nullptr) return OPC_COMPCODE_FAILURE;
        if (out) *out = cpk(new npk::Packet(*found));
        return OPC_COMPCODE_SUCCESS;
    }
    auto r = kp::op_pk_encap_pk_get(*pk(p));
    if (!r) return OPC_COMPCODE_FAILURE;
    if (out) *out = cpk(new npk::Packet(std::move(*r)));
    return OPC_COMPCODE_SUCCESS;
}
// What comes back is the encapsulated packet IN PLACE, as in the reference: no handle is
// created, nothing is for the caller to destroy (none of the 24 callers destroys it), and it is
// good for as long as the outer packet is. MEASURED 2026-12-22 on the reference kernel (probe
// ~/netlab-oracles/opnet/ema/src/NLENCmk.em.c, eight modes; finding K62 has the lines):
//   * the name is a FORMAT and nothing else. A field's name ("data", which
//     ip/ip_qos_support.ex.c:1146 passes) fails, with or without the encapsulation flag;
//   * a packet that IS of the format does not answer for itself, only for what it encapsulates,
//     so a datagram in a datagram answers with the inner one;
//   * the search goes through a packet field of a formatted packet and through a numbered field
//     of an unformatted one, three levels down at least;
//   * two calls give the same pointer; a name that matches nothing fails and reports no error.
// All of which this does. One thing it does not: in the reference a COPY of the outer packet
// holds its own inner packet, and a write through the handle is not seen by the copy. A nested
// packet is shared between the copies of its outer packet here (packet/value.hpp), so this
// handle is for READING -- the part of K62 that is still open.
::Compcode op_pk_encap_pk_access(const ::Packet* p, const char* f, ::Packet** out) {
    if (!p) return OPC_COMPCODE_FAILURE;
    if (f && *f) {
        const npk::Packet* found = encapsulated_of_format(*pk(p), f);
        if (found == nullptr) return OPC_COMPCODE_FAILURE;
        if (out) *out = cpk(const_cast<npk::Packet*>(found));
        return OPC_COMPCODE_SUCCESS;
    }
    auto r = kp::op_pk_encap_pk_access(*pk(p));
    if (!r || !*r) return OPC_COMPCODE_FAILURE;
    if (out) *out = cpk(const_cast<npk::Packet*>(*r));
    return OPC_COMPCODE_SUCCESS;
}

::Compcode op_pk_ici_set(::Packet* p, ::Ici* i) {
    if (!p || !i) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_ici_set(*pk(p), *ici(i)).has_value());
}
::Ici* op_pk_ici_get(const ::Packet* p) {
    if (!p) return nullptr;
    auto r = kp::op_pk_ici_get(*pk(p));
    return (r && *r) ? reinterpret_cast<::Ici*>(c_block_of(const_cast<npk::Ici*>(*r))) : nullptr;
}
::Compcode op_pk_priority_set(::Packet* p, double priority) {
    return p ? ok_fail(kp::op_pk_priority_set(*pk(p), priority).has_value()) : OPC_COMPCODE_FAILURE;
}
double op_pk_priority_get(const ::Packet* p) {
    return p ? kp::op_pk_priority_get(*pk(p)).value_or(OPC_DBL_INVALID) : OPC_DBL_INVALID;
}
::Compcode op_pk_stamp(::Packet* p) { return p ? ok_fail(kp::op_pk_stamp(*pk(p)).has_value()) : OPC_COMPCODE_FAILURE; }
double op_pk_stamp_time_get(const ::Packet* p) {
    if (!p) return OPC_DBL_INVALID;
    auto r = kp::op_pk_stamp_time_get(*pk(p));
    return r ? r->seconds() : OPC_DBL_INVALID;
}
::Objid op_pk_stamp_mod_get(const ::Packet* p) {
    return p ? cid(kp::op_pk_stamp_mod_get(*pk(p)).value_or(np::kInvalidObjId)) : OPC_OBJID_INVALID;
}

// Send and deliver consume the packet, as in the reference: after a successful call the pointer
// is dead. On failure the kernel has destroyed it too, so the wrapper is freed either way.
#define NETLAB_PK_CONSUME(_expr)                               \
    if (!pkptr) return OPC_COMPCODE_FAILURE;                   \
    std::unique_ptr<npk::Packet> owned(take(pkptr));             \
    return ok_fail((_expr).has_value())

::Compcode op_pk_send(::Packet* pkptr, int outstrm_index) {
    NETLAB_PK_CONSUME(kp::op_pk_send(std::move(*owned), outstrm_index));
}
::Compcode op_pk_send_delayed(::Packet* pkptr, int outstrm_index, double delay) {
    NETLAB_PK_CONSUME(kp::op_pk_send_delayed(std::move(*owned), outstrm_index, delay));
}
::Compcode op_pk_send_forced(::Packet* pkptr, int outstrm_index) {
    NETLAB_PK_CONSUME(kp::op_pk_send_forced(std::move(*owned), outstrm_index));
}
::Compcode op_pk_send_quiet(::Packet* pkptr, int outstrm_index) {
    NETLAB_PK_CONSUME(kp::op_pk_send_quiet(std::move(*owned), outstrm_index));
}
::Compcode op_pk_deliver(::Packet* pkptr, ::Objid module_objid, int instrm_index) {
    NETLAB_PK_CONSUME(kp::op_pk_deliver(std::move(*owned), oid(module_objid), instrm_index));
}
::Compcode op_pk_deliver_delayed(::Packet* pkptr, ::Objid module_objid, int instrm_index, double delay) {
    NETLAB_PK_CONSUME(
        kp::op_pk_deliver_delayed(std::move(*owned), oid(module_objid), instrm_index,
                                  netlab::SimTime::from_seconds(delay)));
}
::Compcode op_pk_deliver_forced(::Packet* pkptr, ::Objid module_objid, int instrm_index) {
    NETLAB_PK_CONSUME(kp::op_pk_deliver_forced(std::move(*owned), oid(module_objid), instrm_index));
}
::Compcode op_pk_deliver_quiet(::Packet* pkptr, ::Objid module_objid, int instrm_index) {
    NETLAB_PK_CONSUME(kp::op_pk_deliver_quiet(std::move(*owned), oid(module_objid), instrm_index));
}
#undef NETLAB_PK_CONSUME

::Packet* op_pk_get(int instrm_index) {
    auto r = kp::op_pk_get(instrm_index);
    return r ? cpk(new npk::Packet(std::move(*r))) : nullptr;
}

// ---- op_sar_* ---------------------------------------------------------------------------------
// The five tr/tr_mac_op_v2.pr.c reaches (:3098 creates the reassembly buffer in `init`'s connected
// branch, :1220-1225 use it). They stood among the procedures "with no analogue" below, which was
// false: kp::op_sar_* has implemented them since the SAR wave. The other thirteen stay there until
// a ported file reaches one, because two of the option bits are numbered the other way round in
// opnet.h and in sar.hpp (FLUSH_AUTO / FLUSH_TIMED) and nothing here has had to settle which.
//
// An Sbhandle is a bare pointer on this side and a std::shared_ptr on the other, and the
// reference's models never destroy a buffer, so the module that created it keeps it alive.
extern "C++" {
namespace {
np::Sbhandle sb(::Sbhandle h) {
    return np::Sbhandle(std::shared_ptr<void>(), static_cast<np::SarBuffer*>(h));  // non-owning
}
}  // namespace
}  // extern "C++"
::Sbhandle op_sar_buf_create(int buf_type, int options) {
    auto* m = kp::op_kp_module();
    if (m == nullptr || (buf_type != OPC_SAR_BUF_TYPE_SEGMENT && buf_type != OPC_SAR_BUF_TYPE_RESEGMENT &&
                         buf_type != OPC_SAR_BUF_TYPE_REASSEMBLY))
        return nullptr;
    if ((options & ~(OPC_SAR_BUF_OPT_PK_BNDRY | OPC_SAR_BUF_OPT_SEG_PAD)) != 0) unimplemented("op_sar_buf_create (flush options)");
    // PK_BNDRY and SEG_PAD are bits 0 and 1 on both sides (sar.hpp:42-43), and nothing else gets
    // this far. opnet.h's macros shadow the process layer's constants of the same names in this
    // file, so the agreement is stated here and not asserted.
    const unsigned o = static_cast<unsigned>(options);
    np::SarBufType type = np::SarBufType::Segment;
    if (buf_type == OPC_SAR_BUF_TYPE_REASSEMBLY) type = np::SarBufType::Reassembly;
    if (buf_type == OPC_SAR_BUF_TYPE_RESEGMENT) type = np::SarBufType::Resegment;
    auto r = kp::op_sar_buf_create(type, o);
    if (!r) return nullptr;
    m->keep_alive(*r);
    return r->get();
}
::Boolean op_sar_pk_is_segment(const ::Packet* pkptr) { return pkptr && kp::op_sar_pk_is_segment(*pk(pkptr)); }

// ---- the bit ranges of a segment ------------------------------------------------------------------
// kernel_include/sar_prim_prototypes.h:43-54 under op_kp_cover.h:1906-1918. Sar_Bitrange is opaque
// in the kernel's headers (p_sr_type.h:33), so the struct below is ours, and so is the reading of
// what its four values are (process/include/netlab/process/sar.hpp, SarBitrange).
//
// Whose memory: the list and its elements are the caller's. The one reference model that calls
// this (wimax/wimax_mac.pr.m; :1236 and :2683 of its C form) removes each element, prints it, and
// frees the list with op_prg_mem_free -- and never destroys an element, so in a traced run that
// model leaks them here, as it either leaks or does not in the reference depending on something
// its kernel does not show. Elements come from op_prg_mem_alloc, so op_sar_bitrange_destroy and
// op_prg_mem_free both return one.
//
// op_sar_bitrange_info_get answers the four *_INT64 properties, whose destination is an OpT_Int64
// by name. The four without the suffix are refused by name: the width of their destination is in
// no header, and writing the wrong width through a `void*` is silent corruption.
//
// Not here, because nothing in the model library calls them: op_sar_bitrange_create and
// op_sar_seg_create_vvec (op_kp_cover.h:1911-1921).
}  // extern "C"
struct SimT_Sar_Bitrange {
    OpT_Int64 label;
    OpT_Int64 start_bit;
    OpT_Int64 count;
    OpT_Int64 pk_size;
};
extern "C" {
::List* op_sar_seg_bitrange_list_get(::Packet* pkptr) {
    if (pkptr == nullptr) unimplemented("op_sar_seg_bitrange_list_get (a nil packet)");
    auto r = kp::op_sar_seg_bitrange_list_get(*pk(pkptr));
    if (!r) unimplemented("op_sar_seg_bitrange_list_get (a packet that is not a segment)");
    ::List* out = prg_list_create();
    for (const np::SarBitrange& b : *r) {
        auto* e = static_cast<::Sar_Bitrange*>(kp::op_prg_mem_alloc(sizeof(::Sar_Bitrange)));
        *e = ::Sar_Bitrange{b.label, b.start_bit, b.count, b.pk_size};
        (void) prg_list_insert(out, e, OPC_LISTPOS_TAIL);
    }
    return out;
}
void op_sar_bitrange_print(::Sar_Bitrange* b) {
    if (b == nullptr) return;
    (void) kp::op_sar_bitrange_print(np::SarBitrange{b->label, b->start_bit, b->count, b->pk_size});
}
::Compcode op_sar_bitrange_info_get(::Sar_Bitrange* b, ::Sar_Bitrange_Info_Property property, void* dest) {
    if (b == nullptr || dest == nullptr) return OPC_COMPCODE_FAILURE;
    auto* out = static_cast<OpT_Int64*>(dest);
    switch (property) {
        case OPC_SAR_BITRANGE_PROPERTY_LABEL_INT64: *out = b->label; return OPC_COMPCODE_SUCCESS;
        case OPC_SAR_BITRANGE_PROPERTY_STARTBIT_INT64: *out = b->start_bit; return OPC_COMPCODE_SUCCESS;
        case OPC_SAR_BITRANGE_PROPERTY_COUNT_INT64: *out = b->count; return OPC_COMPCODE_SUCCESS;
        case OPC_SAR_BITRANGE_PROPERTY_PKSIZE_INT64: *out = b->pk_size; return OPC_COMPCODE_SUCCESS;
        default: break;
    }
    unimplemented("op_sar_bitrange_info_get (a property without the _INT64 suffix: its destination's width is in no header)");
}
void op_sar_bitrange_destroy(::Sar_Bitrange* b) { kp::op_prg_mem_free(b); }
// The buffer takes the segment: tr/tr_mac_op_v2.pr.c:1222 never touches data_pkptr again.
::Compcode op_sar_rsmbuf_seg_insert(::Sbhandle buf, ::Packet* pkptr) {
    if (buf == nullptr || pkptr == nullptr) return OPC_COMPCODE_FAILURE;
    std::unique_ptr<npk::Packet> owned(take(pkptr));
    return ok_fail(kp::op_sar_rsmbuf_seg_insert(sb(buf), *owned).has_value());
}
int op_sar_rsmbuf_pk_count(::Sbhandle buf) {
    if (buf == nullptr) return 0;
    auto r = kp::op_sar_rsmbuf_pk_count(sb(buf));
    return r ? static_cast<int>(*r) : 0;
}
::Packet* op_sar_rsmbuf_pk_remove(::Sbhandle buf) {
    if (buf == nullptr) return nullptr;
    auto r = kp::op_sar_rsmbuf_pk_remove(sb(buf));
    return r ? cpk(new npk::Packet(std::move(*r))) : nullptr;
}

// ---- op_ici_* ---------------------------------------------------------------------------------
// A format the network holds -- one a module of this product declares by hand -- is found first.
// Failing that, the reference's own declaration from its `.ic.m` (finding K241,
// ref_ici_formats.cpp): the reference's kernel knows every ICI format of the installation, and
// until 2026-12-31 this answered nil for each one no module here declares, which ended
// tdma/tdma_mac.pr.c at :430. Only a format the network does not have falls back; a missing
// simulation context or any other failure stays what it was.
::Ici* op_ici_create(const char* format_name) {
    auto r = kp::op_ici_create(sv(format_name));
    if (!r && r.error() == np::KpError::InvalidFormat && format_name != nullptr) {
        if (auto fmt = netlab::refport::reference_ici_format(sv(format_name))) r = npk::Ici(std::move(fmt));
    }
    if (!r) return nullptr;
    auto* made = new npk::Ici(std::move(*r));
    made->make_object();
    note_c_owned_ici(made);
    return reinterpret_cast<::Ici*>(made);
}
// The reference's kernel frees every ICI the model hands it, including one the model got from
// op_pk_ici_get -- there the kernel's ICI is a free-standing object the packet merely points at,
// and ip_encap_v4's DECAP does exactly that (:755 then :781). This product's packet OWNS its ICI by
// value, so destroying the borrowed one would be a double free. Hence the set: this frees what the
// C side allocated and leaves a borrowed ICI to the packet that holds it, which frees it in turn.
void op_ici_destroy(::Ici* i) {
    if (!i) return;
    if (!forget_c_owned_ici(ici(i))) {
        // Not a block of ours, so `i` is a live copy an event or a packet holds.
        refuse_severed(ici(i), "op_ici_destroy");
        return;
    }
    kp::ici_forget_origin(i);  // its address may be handed out again (finding K75)
    std::unique_ptr<npk::Ici> owned(ici(i));
    netlab::refport::run_ici_destroy_hook(*owned);  // and whatever a crossing keyed by it
    (void) kp::op_ici_destroy(*owned);
}
// The reference's kernel takes the installed ICI by pointer and it stays the MODEL'S object:
// whoever holds the pointer may write through it, install it again, and destroy it -- the sender
// or the receiver. kp::op_ici_install takes a copy of the handle, and since finding K58 was
// closed that copy shares the block's record (packet::Ici::Identity::Object), so the event carries
// the object and op_intrpt_ici () maps it back to this very block (c_block_of).
//
// The block is freed by op_ici_destroy and by nothing else. Until 2026-12-22 the first half of
// K58 was that this procedure freed it at the next install -- false for the commonest shape, an
// ICI created ONCE and installed for every packet (tr/tr_mac_op_v2.pr.c:2706, :1161, :1267) --
// and the second half was that the receiver's ICI was the event's own copy, so a model that
// creates one per packet and leaves the RECEIVER to destroy it (ip_encap_v4.pr.c:429-435; 149
// sites in 63 of the 555 sources, sim/tools/opnet/census/ici_identity.py) never had it destroyed.
//
// AN INSTALLED ICI IS THE MODEL'S OWN OBJECT IN THE REFERENCE (finding K75). tr_mac_interface
// creates its `mac_request` once and installs it once, in its init state
// (ref/src/tr_mac_interface.pr.c:271-272), and then writes `dest_addr` and `pri` into it before
// every send (:430, :437) without installing again. Until K75 an install took a private copy, so
// every frame that process sent carried the values the ICI had when it was installed -- the
// format's defaults. K75 made each write through this file take the installed copy again. Since
// K58 was closed the same day the installed copy SHARES the block's record
// (packet::Ici::Identity::Object), so a write is seen without being copied, by the installed
// copy and by a copy an event already carries inside the partition; the re-install below is
// kept because it costs nothing and holds for an ICI that is not an object.
namespace {
::Compcode ici_written(::Ici* i, ::Compcode rc) {
    if (i != nullptr && rc == OPC_COMPCODE_SUCCESS) kp::ici_refresh_installed(i, *ici(i));
    return rc;
}
}  // namespace
::Compcode op_ici_install(::Ici* i) {
    // A crossing that keeps something beside the ICI brings the ICI up to date first
    // (struct_fields.hpp, register_ici_life_hooks).
    if (i) netlab::refport::run_ici_install_hook(*ici(i));
    return i ? ok_fail(kp::ici_install_from(*ici(i), i).has_value())
             : ok_fail(kp::op_ici_install(std::nullopt).has_value());
}
::Compcode op_ici_attr_set_int32(::Ici* i, const char* a, OpT_Int32 v) {
    if (i) refuse_severed(ici(i), "op_ici_attr_set_int32");
    return i ? ici_written(i, ok_fail(kp::op_ici_attr_set_int32(*ici(i), sv(a), v).has_value())) : OPC_COMPCODE_FAILURE;
}
::Compcode op_ici_attr_set_int64(::Ici* i, const char* a, OpT_Int64 v) {
    if (i) refuse_severed(ici(i), "op_ici_attr_set_int64");
    return i ? ici_written(i, ok_fail(kp::op_ici_attr_set_int64(*ici(i), sv(a), v).has_value())) : OPC_COMPCODE_FAILURE;
}
::Compcode op_ici_attr_set_dbl(::Ici* i, const char* a, double v) {
    if (i) refuse_severed(ici(i), "op_ici_attr_set_dbl");
    return i ? ici_written(i, ok_fail(kp::op_ici_attr_set_dbl(*ici(i), sv(a), v).has_value())) : OPC_COMPCODE_FAILURE;
}
::Compcode op_ici_attr_set_ptr(::Ici* i, const char* a, void* v) {
    if (i) refuse_severed(ici(i), "op_ici_attr_set_ptr");
    // A registered structure first, as the untyped set and op_ici_attr_get_ptr do: OSPF writes
    // inet_encap_req's addresses with this name (ospf_interface_v2.ex.c:540-552), and without
    // this the set of a text-carried attribute failed where the reference's succeeds.
    if (i && netlab::refport::has_ici_struct(*ici(i), sv(a)))
        return ici_written(i, ok_fail(netlab::refport::store_ici_struct(*ici(i), sv(a), v)));
    return i ? ici_written(i, ok_fail(kp::op_ici_attr_set_ptr(*ici(i), sv(a), v).has_value())) : OPC_COMPCODE_FAILURE;
}
::Compcode op_ici_attr_set_str(::Ici* i, const char* a, const char* v) {
    if (i) refuse_severed(ici(i), "op_ici_attr_set_str");
    return i ? ici_written(i, ok_fail(kp::op_ici_attr_set_str(*ici(i), sv(a), sv(v)).has_value())) : OPC_COMPCODE_FAILURE;
}
::Compcode op_ici_attr_get_int32(const ::Ici* i, const char* a, OpT_Int32* out) {
    return i ? store(kp::op_ici_attr_get_int32(*ici(i), sv(a)), out) : OPC_COMPCODE_FAILURE;
}
::Compcode op_ici_attr_get_int64(const ::Ici* i, const char* a, OpT_Int64* out) {
    return i ? store(kp::op_ici_attr_get_int64(*ici(i), sv(a)), out) : OPC_COMPCODE_FAILURE;
}
::Compcode op_ici_attr_get_dbl(const ::Ici* i, const char* a, double* out) {
    return i ? store(kp::op_ici_attr_get_dbl(*ici(i), sv(a)), out) : OPC_COMPCODE_FAILURE;
}
::Compcode op_ici_attr_get_ptr(const ::Ici* i, const char* a, void** out) {
    if (!i) return OPC_COMPCODE_FAILURE;
    if (auto rc = structure_get(*ici(i), sv(a), out, "op_ici_attr_get_ptr")) return *rc;
    auto r = kp::op_ici_attr_get_ptr(*ici(i), sv(a));
    if (r && *r == nullptr) refuse_nil_the_reference_dereferences(*ici(i), sv(a), "op_ici_attr_get_ptr");
    return store(std::move(r), out);
}
::Compcode op_ici_attr_get_str(const ::Ici* i, const char* a, char* out) {
    if (!i) return OPC_COMPCODE_FAILURE;
    auto r = kp::op_ici_attr_get_str(*ici(i), sv(a));
    if (!r || !out) return OPC_COMPCODE_FAILURE;
    std::memcpy(out, r->c_str(), r->size() + 1);  // reference convention: caller's buffer is big enough
    return OPC_COMPCODE_SUCCESS;
}
::Boolean op_ici_attr_exists(const ::Ici* i, const char* a) {
    return i ? kp::op_ici_attr_exists(*ici(i), sv(a)).value_or(false) : OPC_FALSE;
}
::Compcode op_ici_format(const ::Ici* i, char* format_name) {
    if (!i) return OPC_COMPCODE_FAILURE;
    auto r = kp::op_ici_format(*ici(i));
    if (!r || !format_name) return OPC_COMPCODE_FAILURE;
    std::snprintf(format_name, 128, "%s", r->c_str());
    return OPC_COMPCODE_SUCCESS;
}
void op_ici_print(const ::Ici* i) { if (i) (void) kp::op_ici_print(*ici(i)); }
// The debugger print procedure for a structure attribute of an ICI format. Recorded, and nothing
// consults the record: this product has no ODB and no structure attributes for one to print, so
// the registration has no consumer. It is not an abort (rule 2) because the procedure cannot
// reach a simulation result either way -- the reference calls it only to change how ODB DISPLAYS
// an attribute -- and because ref/src/ip_encap_v4.pr.c makes five of these calls in its INIT
// state, so aborting would make an otherwise working model unusable for a debugger feature.
::Compcode op_ici_format_print_proc_set(const char* format_name, const char* attr_name,
                                        ::SimT_Ici_Struct_Print_Meth print_proc) {
    if (format_name == nullptr || attr_name == nullptr || print_proc == nullptr)
        return OPC_COMPCODE_FAILURE;
    ici_print_procs().emplace_back(format_name, attr_name, print_proc);
    return OPC_COMPCODE_SUCCESS;
}

// The same for a structure field of a PACKET format, and for the same reason: recorded, with no
// consumer, because what it changes is how ODB displays a field. It stood in the no-analogue
// list until tr_llc_interface_v2 was ported: oms_vlan_mac_pk_tagstruct_create
// (ref/src/oms_vlan_support.ex.c:43) registers the tag's print procedure the first time a frame
// tag is created, which is for a frame whose ICI carries a "vlan_id" -- a path no test here takes
// yet, so this body is compiled and linked and has not been run. ONLY THIS MUCH IS IMPLEMENTED:
// kp::op_pk_format_print_proc_set exists and takes a procedure of another shape
// (packet::Value -> string); adapting the reference's (structure pointer, list) procedure to it
// is part of finding K52 and is not done here.
::Compcode op_pk_format_print_proc_set(const char* format_name, const char* field_name,
                                       ::SimT_Pk_Fd_Struct_Print_Meth print_proc) {
    if (format_name == nullptr || field_name == nullptr || print_proc == nullptr) return OPC_COMPCODE_FAILURE;
    static std::mutex mu;
    static std::vector<std::tuple<std::string, std::string, ::SimT_Pk_Fd_Struct_Print_Meth>> procs;
    std::lock_guard lk(mu);
    procs.emplace_back(format_name, field_name, print_proc);
    return OPC_COMPCODE_SUCCESS;
}

// ---- op_pro_* ---------------------------------------------------------------------------------
// The name-resolution rule for reference code (sim/docs/refport.md, "Reference names that this
// product also uses"): a process model the reference creates BY NAME is looked up first as
// `ref:<name>`, then as `<name>`. Only reference C calls this shim, so the rule is "reference code
// sees the reference's models first": wlan_dispatch.pr.c:157-158 creates "wlan_mac_hcf" or
// "wlan_mac", and this product's own wireless module already registers a `wlan_mac` of its own
// (wireless/src/mac.cpp); the reference's is registered as `ref:wlan_mac` (src/refport_models.cpp)
// so that both can be in one registry, and a reference parent gets the reference's child.
//
// A model this product's registry does not hold is refused in its own name. The reference's code
// never asks whether the create worked: of the 555 sources, none tests the handle with
// op_prohandle_valid within three lines of an op_pro_create (measured 2026-12-23), and every site
// goes on to register interrupts for it or invoke it. Handing back an invalid handle made the
// refusal come one call later and in another procedure's name -- op_intrpt_type_register, for
// dhcp_mgr's dhcp_client (ref/src/dhcp_mgr.pr.c:90-100). UNVERIFIED: what the reference's kernel
// does for a name it has no model of; the VM was not asked this round.
::Prohandle op_pro_create(const char* model_name, void* parmem) {
    std::string name = model_name ? model_name : "";
    if (auto* m = kp::op_kp_module(); m != nullptr && !name.empty()) {
        const std::string ref = "ref:" + name;
        if (m->network().models().find(ref) != nullptr) name = ref;
    }
    auto r = kp::op_pro_create(name, parmem);
    if (!r && r.error() == np::KpError::NotFound) {
        static thread_local std::string why;
        why = std::string("op_pro_create (process model '") + (model_name ? model_name : "") +
              "', which is not in this product's registry)";
        unimplemented(why.c_str());
    }
    return r ? out_ph(*r) : out_ph(np::ProHandle{});
}
::Compcode op_pro_invoke(::Prohandle h, void* argmem) {
    return ok_fail(kp::op_pro_invoke(in_ph(h), argmem).has_value());
}
::Compcode op_pro_destroy(::Prohandle h) { return ok_fail(kp::op_pro_destroy(in_ph(h)).has_value()); }
::Compcode op_pro_destroy_options(::Prohandle h, int options) {
    return ok_fail(kp::op_pro_destroy_options(in_ph(h), options).has_value());
}
::Prohandle op_pro_self(void) {
    auto r = kp::op_pro_self();
    return r ? out_ph(*r) : out_ph(np::ProHandle{});
}
OpT_Pro_Id op_pro_id(::Prohandle h) { return kp::op_pro_id(in_ph(h)).value_or(np::kInvalidProId); }
::Prohandle op_pro_parent(::Prohandle h) {
    auto r = kp::op_pro_parent(in_ph(h));
    return r ? out_ph(*r) : out_ph(np::ProHandle{});
}
// The reference's takes a MODULE (kernel_include/pro_prim_prototypes.h:63, `prim_pro_root
// (SimT_Objid mod_objid)`); kp::op_pro_root takes a process handle and is a different question.
// A module's root handle is fixed when the module is created, so reading another module's -- which
// is what a MAC registering itself in the process registry does with its own objid
// (tr/tr_mac_op_v2.pr.c:3107) and what a neighbour does with someone else's -- reads nothing a
// running partition writes.
::Prohandle op_pro_root(::Objid module_objid) {
    auto m = kp::op_kp_module_of(oid(module_objid));
    return m ? out_ph((*m)->root()) : out_ph(np::ProHandle{});
}
::Boolean op_pro_valid(::Prohandle h) { return kp::op_pro_valid(in_ph(h)); }
::Boolean op_pro_equal(::Prohandle a, ::Prohandle b) { return kp::op_pro_equal(in_ph(a), in_ph(b)); }
// Takes the process whose invoker is wanted, which the declaration was missing; the KP layer
// already took one and the shim was substituting op_pro_self for it.
::Prohandle op_pro_invoker(::Prohandle prohandle, int* mode_ptr) {
    np::InvokeMode mode = np::InvokeMode::Indirect;
    auto r = kp::op_pro_invoker(in_ph(prohandle), &mode);
    if (mode_ptr) *mode_ptr = static_cast<int>(mode);
    return r ? out_ph(*r) : out_ph(np::ProHandle{});
}
void* op_pro_argmem_access(void) { return kp::op_pro_argmem_access().value_or(nullptr); }
void* op_pro_parmem_access(void) { return kp::op_pro_parmem_access().value_or(nullptr); }
::Compcode op_pro_modmem_install(void* mem) { return ok_fail(kp::op_pro_modmem_install(mem).has_value()); }
void* op_pro_modmem_access(void) { return kp::op_pro_modmem_access().value_or(nullptr); }
::Objid op_pro_mod_objid(::Prohandle h) { return cid(kp::op_pro_mod_objid(in_ph(h)).value_or(np::kInvalidObjId)); }
::Compcode op_pro_tag_set(::Prohandle h, const char* tag) {
    return ok_fail(kp::op_pro_tag_set(in_ph(h), sv(tag)).has_value());
}

// ---- the variadic field / attribute procedures --------------------------------------------------
// The reference can make these variadic because the packet format, the ICI format and the
// attribute declaration each carry the type and the width. So does ours: the type comes from
// kp::op_pk_nfd_type / the value already stored, the width from kp::op_pk_nfd_size. An integer
// field of 32 bits or fewer is read as int, a wider one as long long -- that is the default
// argument promotion the caller performed, and the declared width is the only thing that says
// which it was.

// Whether the untyped op_pk_nfd_set / op_pk_nfd_get pass a 64-bit integer for this field
// (finding K69). The reference decides by the field's TYPE, `integer` or `integer (64 bit)`, and a
// format that says which is believed (packet::FieldDef::int64_type). The formats declared before
// that slot existed do not say, so for them the width still decides: 33 to 64 bits is taken as
// the 64-bit type. ABOVE 64 it is not -- the width is then only what the field adds to the packet
// (finding K51): `type` of tr_mac_fr, 168 bits, is a plain `integer` that the reference reads
// into an `int` (ref/src/tr_mac_op_v2.pr.c:564, :597). Measured before this rule: that read wrote
// eight bytes into the four of `value`, and `dest_addr` -- `integer (64 bit)` of 0 bits -- was
// written as four bytes into an eight-byte local whose upper half stayed stack garbage, so no
// station ever recognised its own address.
extern "C++" {  // helpers returning C++ types: C++ language linkage inside the extern "C" block
namespace {
bool wide_value(const npk::Packet& p, const char* field_name, std::uint64_t bits) {
    for (const npk::FieldDef& fd : p.format()->fields())
        if (fd.name == field_name && fd.int64_type) return true;
    if (p.format()->integer_types_stated()) return false;
    return bits > 32 && bits <= 64;
}
// A structure field's value as the reference's setters hand it over (finding K6): the block, its
// copy and deallocation procedures, and the size the copy procedure is called with.
npk::StructRef struct_ref(void* value, ::SimT_Pk_Fd_Struct_Copy_Proc copy, ::SimT_Pk_Fd_Struct_Dealloc_Proc dealloc,
                          int alloc_size) {
    npk::StructRef r;
    r.copy = reinterpret_cast<npk::StructRef::CopyProc>(copy);
    r.dealloc = reinterpret_cast<npk::StructRef::DeallocProc>(dealloc);
    r.alloc_size = alloc_size > 0 ? static_cast<std::size_t>(alloc_size) : 0;
    r.block = npk::StructRef::adopt(value, r.dealloc);
    return r;
}
// A numbered structure field's size, from a setter's `field_size`: OPC_FIELD_SIZE_UNCHANGED keeps
// what the field had (0 for a new one).
unsigned struct_bits(const npk::Packet& p, std::size_t index, ::OpT_Packet_Size size, const char* who) {
    return sized_bits(p, index, size, who);
}
// The struct forms of op_pk_fd_set and op_pk_fd_set_ptr. A size other than
// OPC_FIELD_SIZE_UNCHANGED is the field's size in this packet from now on, a declared field's as
// well: `ams_aal_sscop.pr.c` sets `PDU Parameters` to each PDU type's size this way ("fd_set is used
// to set the correct size of the field", ref/src/ams_aal_sscop.pr.c:1399-1400), and
// `ams_atm_support_v3.ex.c:3956` sets `DTL Structure`, declared 0 bits, to the DTL's.
bool set_struct_sized(npk::Packet& p, std::size_t index, npk::StructRef v, ::OpT_Packet_Size size, const char* who) {
    const bool declared = p.format() && index < p.format()->fields().size();
    if (!declared) return kp::op_pk_fd_set_struct(p, index, std::move(v), struct_bits(p, index, size, who)).has_value();
    if (!kp::op_pk_fd_set_struct(p, index, std::move(v), 0)) return false;
    if (size == OPC_FIELD_SIZE_UNCHANGED || size == static_cast<int>(OPC_FIELD_SIZE_UNCHANGED)) return true;
    return kp::op_pk_fd_size_set(p, index, field_bits(size, who)).has_value();
}
}  // namespace
}  // extern "C++"

::Compcode op_pk_nfd_set(::Packet* p, const char* field_name, ...) {
    if (!p) return OPC_COMPCODE_FAILURE;
    // A materialised structure field first, as op_pk_nfd_access does: it is not declared in the
    // format (struct_fields.hpp). The store takes the block apart into the packet's own fields and
    // keeps nothing of it, so the block is freed here with the model's own procedure -- what the
    // packet would have done with it when destroyed. On failure the block stays the caller's.
    if (netlab::refport::has_pk_struct(*pk(p), sv(field_name))) {
        if (!netlab::refport::has_pk_struct_store(*pk(p), sv(field_name)))
            unimplemented("op_pk_nfd_set (struct form, on a materialised structure field with no set direction)");
        std::va_list sap;
        va_start(sap, field_name);
        void* v = va_arg(sap, void*);
        (void) va_arg(sap, ::SimT_Pk_Fd_Struct_Copy_Proc);
        auto dealloc = va_arg(sap, ::SimT_Pk_Fd_Struct_Dealloc_Proc);
        va_end(sap);
        if (!netlab::refport::store_pk_struct(*pk(p), sv(field_name), v)) return OPC_COMPCODE_FAILURE;
        if (dealloc != nullptr) dealloc(v);
        return OPC_COMPCODE_SUCCESS;
    }
    auto kind = kp::op_pk_nfd_type(*pk(p), sv(field_name));
    if (!kind) return OPC_COMPCODE_FAILURE;
    const auto bits = kp::op_pk_nfd_size(*pk(p), sv(field_name)).value_or(32);
    std::va_list ap;
    va_start(ap, field_name);
    ::Compcode rc = OPC_COMPCODE_FAILURE;
    switch (*kind) {
        case npk::FieldKind::UInt:
        case npk::FieldKind::Int:
            rc = wide_value(*pk(p), field_name, bits) ? ok_fail(kp::op_pk_nfd_set_int64(*pk(p), sv(field_name),
                                                             va_arg(ap, long long)).has_value())
                           : ok_fail(kp::op_pk_nfd_set_int32(*pk(p), sv(field_name),
                                                             va_arg(ap, int)).has_value());
            break;
        case npk::FieldKind::Double:
            rc = ok_fail(kp::op_pk_nfd_set_dbl(*pk(p), sv(field_name), va_arg(ap, double)).has_value());
            break;
        case npk::FieldKind::Packet: {
            auto* inner = va_arg(ap, ::Packet*);
            if (inner) {
                std::unique_ptr<npk::Packet> owned(take(inner));
                rc = ok_fail(kp::op_pk_nfd_set_pkt(*pk(p), sv(field_name), std::move(*owned)).has_value());
            }
            break;
        }
        case npk::FieldKind::Struct: {
            // The struct form: value, copy proc, destroy proc, size (finding K6).
            void* v = va_arg(ap, void*);
            auto copy = va_arg(ap, ::SimT_Pk_Fd_Struct_Copy_Proc);
            auto dealloc = va_arg(ap, ::SimT_Pk_Fd_Struct_Dealloc_Proc);
            const int size = va_arg(ap, int);
            rc = ok_fail(kp::op_pk_nfd_set_struct(*pk(p), sv(field_name), struct_ref(v, copy, dealloc, size)).has_value());
            break;
        }
        case npk::FieldKind::String:
        case npk::FieldKind::Bytes:
            va_end(ap);
            // A field this product declares as bytes where the reference's is a structure
            // (tr_formats.cpp, fddi_formats.cpp): it has no block to hold.
            unimplemented("op_pk_nfd_set (struct form, on a field declared as bytes)");
    }
    va_end(ap);
    return rc;
}

::Compcode op_pk_nfd_get(const ::Packet* p, const char* field_name, ...) {
    if (!p) return OPC_COMPCODE_FAILURE;
    // A materialised structure field: the caller gets a block it owns and the field leaves the
    // packet, as the get form of a stored structure does (struct_fields.hpp, take_pk_struct).
    if (netlab::refport::has_pk_struct(*pk(p), sv(field_name))) {
        if (!netlab::refport::has_pk_struct_take(*pk(p), sv(field_name)))
            unimplemented("op_pk_nfd_get (on a materialised structure field with no get direction)");
        std::va_list sap;
        va_start(sap, field_name);
        auto** sout = va_arg(sap, void**);
        va_end(sap);
        if (sout == nullptr) return OPC_COMPCODE_FAILURE;
        void* mine = netlab::refport::take_pk_struct(*const_cast<npk::Packet*>(pk(p)), sv(field_name));
        if (mine == nullptr) return OPC_COMPCODE_FAILURE;
        *sout = mine;
        return OPC_COMPCODE_SUCCESS;
    }
    auto kind = kp::op_pk_nfd_type(*pk(p), sv(field_name));
    if (!kind) return OPC_COMPCODE_FAILURE;
    const auto bits = kp::op_pk_nfd_size(*pk(p), sv(field_name)).value_or(32);
    std::va_list ap;
    va_start(ap, field_name);
    ::Compcode rc = OPC_COMPCODE_FAILURE;
    switch (*kind) {
        case npk::FieldKind::UInt:
        case npk::FieldKind::Int:
            if (wide_value(*pk(p), field_name, bits)) {
                auto r = kp::op_pk_nfd_get_int64(*pk(p), sv(field_name));
                auto* out = va_arg(ap, long long*);
                if (r && out) { *out = *r; rc = OPC_COMPCODE_SUCCESS; }
            } else {
                auto r = kp::op_pk_nfd_get_int32(*pk(p), sv(field_name));
                auto* out = va_arg(ap, int*);
                if (r && out) { *out = *r; rc = OPC_COMPCODE_SUCCESS; }
            }
            break;
        case npk::FieldKind::Double: {
            auto r = kp::op_pk_nfd_get_dbl(*pk(p), sv(field_name));
            auto* out = va_arg(ap, double*);
            if (r && out) { *out = *r; rc = OPC_COMPCODE_SUCCESS; }
            break;
        }
        case npk::FieldKind::Packet: {
            auto r = kp::op_pk_nfd_get_pkt(*const_cast<npk::Packet*>(pk(p)), sv(field_name));
            auto** out = va_arg(ap, ::Packet**);
            if (r && out) { *out = cpk(new npk::Packet(std::move(*r))); rc = OPC_COMPCODE_SUCCESS; }
            break;
        }
        case npk::FieldKind::Struct: {
            auto r = kp::op_pk_nfd_get_struct(*const_cast<npk::Packet*>(pk(p)), sv(field_name));
            auto** out = va_arg(ap, void**);
            if (r && out) { *out = *r; rc = OPC_COMPCODE_SUCCESS; }
            break;
        }
        case npk::FieldKind::String:
        case npk::FieldKind::Bytes:
            va_end(ap);
            unimplemented("op_pk_nfd_get (struct form, on a field declared as bytes)");
    }
    va_end(ap);
    return rc;
}

::Compcode op_pk_nfd_access(const ::Packet* p, const char* field_name, ...) {
    // The reference's access form differs from the get form only for packet and struct fields,
    // where the field stays in the packet. For the scalar kinds it is the same read.
    if (!p) return OPC_COMPCODE_FAILURE;
    // A materialised structure field first: it is not declared in the format (struct_fields.hpp).
    if (netlab::refport::has_pk_struct(*pk(p), sv(field_name))) {
        void* built = netlab::refport::materialise_pk_struct(*pk(p), sv(field_name));
        if (built == nullptr) return OPC_COMPCODE_FAILURE;
        std::va_list sap;
        va_start(sap, field_name);
        auto** sout = va_arg(sap, void**);
        va_end(sap);
        if (sout == nullptr) return OPC_COMPCODE_FAILURE;
        *sout = built;
        return OPC_COMPCODE_SUCCESS;
    }
    auto kind = kp::op_pk_nfd_type(*pk(p), sv(field_name));
    if (!kind) return OPC_COMPCODE_FAILURE;
    if (*kind == npk::FieldKind::Packet) {
        auto r = kp::op_pk_nfd_access_pkt(*pk(p), sv(field_name));
        if (!r) return OPC_COMPCODE_FAILURE;
        std::va_list ap;
        va_start(ap, field_name);
        auto** out = va_arg(ap, ::Packet**);
        va_end(ap);
        if (!out) return OPC_COMPCODE_FAILURE;
        *out = cpk(new npk::Packet(std::move(*r)));
        return OPC_COMPCODE_SUCCESS;
    }
    if (*kind == npk::FieldKind::Struct) {
        auto r = kp::op_pk_nfd_access_struct(*const_cast<npk::Packet*>(pk(p)), sv(field_name), true);
        if (!r) return OPC_COMPCODE_FAILURE;
        std::va_list ap;
        va_start(ap, field_name);
        auto** out = va_arg(ap, void**);
        va_end(ap);
        if (!out) return OPC_COMPCODE_FAILURE;
        *out = *r;
        return OPC_COMPCODE_SUCCESS;
    }
    if (*kind == npk::FieldKind::String || *kind == npk::FieldKind::Bytes)
        unimplemented("op_pk_nfd_access (struct form, no materialiser for this field)");
    const auto bits = kp::op_pk_nfd_size(*pk(p), sv(field_name)).value_or(32);
    std::va_list ap;
    va_start(ap, field_name);
    ::Compcode rc = OPC_COMPCODE_FAILURE;
    if (*kind == npk::FieldKind::Double) {
        auto r = kp::op_pk_nfd_get_dbl(*pk(p), sv(field_name));
        auto* out = va_arg(ap, double*);
        if (r && out) { *out = *r; rc = OPC_COMPCODE_SUCCESS; }
    } else if (wide_value(*pk(p), field_name, bits)) {  // as the get form decides (finding K69)
        auto r = kp::op_pk_nfd_get_int64(*pk(p), sv(field_name));
        auto* out = va_arg(ap, long long*);
        if (r && out) { *out = *r; rc = OPC_COMPCODE_SUCCESS; }
    } else {
        auto r = kp::op_pk_nfd_get_int32(*pk(p), sv(field_name));
        auto* out = va_arg(ap, int*);
        if (r && out) { *out = *r; rc = OPC_COMPCODE_SUCCESS; }
    }
    va_end(ap);
    return rc;
}

::Compcode op_pk_fd_set(::Packet* p, int index, ...) {
    // (pkptr, index, field_type, value, size_bits [, copy_proc, destroy_proc, size_bytes]).
    // Unlike the named form the TYPE is an explicit argument here, because an indexed field need
    // not be one the format declares (finding K7).
    if (!p || index < 0) return OPC_COMPCODE_FAILURE;
    std::va_list ap;
    va_start(ap, index);
    const int field_type = va_arg(ap, int);
    const auto i = static_cast<size_t>(index);
    ::Compcode rc = OPC_COMPCODE_FAILURE;
    switch (field_type) {
        case OPC_FIELD_TYPE_INTEGER: {
            const int v = va_arg(ap, int);
            const int bits = va_arg(ap, int);
            rc = ok_fail(kp::op_pk_fd_set_int32(*pk(p), i, v, field_bits(bits, "op_pk_fd_set")).has_value());
            break;
        }
        case OPC_FIELD_TYPE_INT64: {
            const long long v = va_arg(ap, long long);
            const int bits = va_arg(ap, int);
            rc = ok_fail(kp::op_pk_fd_set_int64(*pk(p), i, v, field_bits(bits, "op_pk_fd_set")).has_value());
            break;
        }
        case OPC_FIELD_TYPE_DOUBLE: {
            const double v = va_arg(ap, double);
            const int bits = va_arg(ap, int);
            rc = ok_fail(kp::op_pk_fd_set_dbl(*pk(p), i, v, field_bits(bits, "op_pk_fd_set")).has_value());
            break;
        }
        case OPC_FIELD_TYPE_OBJECT_ID: {
            const ::Objid v = va_arg(ap, ::Objid);
            const int bits = va_arg(ap, int);
            rc = ok_fail(
                kp::op_pk_fd_set_objid(*pk(p), i, oid(v), field_bits(bits, "op_pk_fd_set"))
                    .has_value());
            break;
        }
        case OPC_FIELD_TYPE_PACKET: {
            auto* inner = va_arg(ap, ::Packet*);
            const int bits = va_arg(ap, int);
            if (inner) {
                std::unique_ptr<npk::Packet> owned(take(inner));
                rc = ok_fail(kp::op_pk_fd_set_pkt(*pk(p), i, std::move(*owned),
                                                  field_bits(bits, "op_pk_fd_set")).has_value());
            }
            break;
        }
        case OPC_FIELD_TYPE_STRUCT: {
            // (value, size_bits, copy_proc, destroy_proc, size_bytes), finding K6.
            void* v = va_arg(ap, void*);
            const int bits = va_arg(ap, int);  // an int, as the other forms of this call read it
            auto copy = va_arg(ap, ::SimT_Pk_Fd_Struct_Copy_Proc);
            auto dealloc = va_arg(ap, ::SimT_Pk_Fd_Struct_Dealloc_Proc);
            const int size = va_arg(ap, int);
            rc = ok_fail(set_struct_sized(*pk(p), i, struct_ref(v, copy, dealloc, size), bits, "op_pk_fd_set"));
            break;
        }
        default:
            va_end(ap);
            unimplemented("op_pk_fd_set (a field type this product has no kind for)");
    }
    va_end(ap);
    return rc;
}

// The reference's op_pk_fd_get is (pkptr, fd_index, value_ptr): untyped, the field's own type
// says what value_ptr points to (op_kp_cover.h:1161-1163), as op_pk_nfd_get's does. A packet or
// structure field is handed over and stripped. Until 2026-12-24 this read a field type first, a
// signature no reference source uses: `ams_traf_sink_v3.pr.c` gets the three structure fields the
// generator set (ref/src/ams_traf_sink_v3.pr.c:238-240) and the call processes the port value
// signalling appended (ams_atm_call_src_v3.pr.c:2817).
::Compcode op_pk_fd_get(const ::Packet* p, int index, ...) {
    if (!p || index < 0) return OPC_COMPCODE_FAILURE;
    const auto i = static_cast<size_t>(index);
    auto kind = kp::op_pk_fd_type(*pk(p), i);
    if (!kind) return OPC_COMPCODE_FAILURE;
    std::va_list ap;
    va_start(ap, index);
    void* out = va_arg(ap, void*);
    va_end(ap);
    if (out == nullptr) return OPC_COMPCODE_FAILURE;
    switch (*kind) {
        case npk::FieldKind::UInt:
        case npk::FieldKind::Int: {
            bool wide = false;
            const auto& fmt = pk(p)->format();
            if (fmt && i < fmt->fields().size()) {
                wide = wide_value(*pk(p), fmt->fields()[i].name.c_str(), kp::op_pk_fd_size(*pk(p), i).value_or(32));
            } else if (const auto* sp = pk(p)->rec().find_sparse(i)) {
                wide = sp->def.int64_type || (sp->def.bits > 32 && sp->def.bits <= 64);
            }
            if (wide) {
                auto r = kp::op_pk_fd_get_int64(*pk(p), i);
                if (!r) return OPC_COMPCODE_FAILURE;
                *static_cast<long long*>(out) = *r;
            } else {
                auto r = kp::op_pk_fd_get_int32(*pk(p), i);
                if (!r) return OPC_COMPCODE_FAILURE;
                *static_cast<int*>(out) = *r;
            }
            return OPC_COMPCODE_SUCCESS;
        }
        case npk::FieldKind::Double: {
            auto r = kp::op_pk_fd_get_dbl(*pk(p), i);
            if (!r) return OPC_COMPCODE_FAILURE;
            *static_cast<double*>(out) = *r;
            return OPC_COMPCODE_SUCCESS;
        }
        case npk::FieldKind::Packet: {
            auto r = kp::op_pk_fd_get_pkt(*const_cast<npk::Packet*>(pk(p)), i);
            if (!r) return OPC_COMPCODE_FAILURE;
            *static_cast<::Packet**>(out) = cpk(new npk::Packet(std::move(*r)));
            return OPC_COMPCODE_SUCCESS;
        }
        case npk::FieldKind::Struct: {
            auto r = kp::op_pk_fd_get_struct(*const_cast<npk::Packet*>(pk(p)), i);
            if (!r) return OPC_COMPCODE_FAILURE;
            *static_cast<void**>(out) = *r;
            return OPC_COMPCODE_SUCCESS;
        }
        case npk::FieldKind::String:
        case npk::FieldKind::Bytes:
            break;
    }
    unimplemented("op_pk_fd_get (a field this product declares as a string or bytes)");
}

// Whether the untyped op_ici_attr_set / op_ici_attr_get pass EIGHT bytes for this integer
// attribute -- the interface-control analogue of finding K69 (finding K74). The reference is a
// 32-bit product (sys/pc_intel_win32), where an int, a pointer and the argument slot of either are
// the same four bytes, so its sources pass pointers through these two procedures freely:
// ip_encap_v4.pr.c:485 and :494 (`RSVP Packet Route Info`, a structure pointer),
// ams_support_v2.ex.c:503 and :670 (`data ptr`), oms_resource_support.ex.c:748 (`job data`). Here a
// pointer is eight, and until K74 both procedures moved four for every integer attribute: a pointer
// set was cut to its low half, and a pointer got had only its low half written, the rest staying
// whatever the caller's variable held. The ICI format's declared width decides, exactly as a packet
// format's does for op_pk_nfd_get: `integer (64 bit)` or 33 to 64 bits is eight bytes.
namespace {
bool ici_wide_value(const npk::Ici& ic, std::string_view attr) {
    const auto& fmt = ic.format();
    if (!fmt) return false;
    const auto idx = fmt->index_of(attr);
    if (!idx) return false;
    const npk::FieldDef& fd = fmt->fields()[*idx];
    return fd.int64_type || (fd.bits > 32 && fd.bits <= 64);
}
}  // namespace

::Compcode op_ici_attr_set(::Ici* i, const char* attr_name, ...) {
    // An ICI attribute carries a DECLARED type and a declared default (finding K1), so reading it
    // back is what says which argument the caller pushed.
    if (!i) return OPC_COMPCODE_FAILURE;
    refuse_severed(ici(i), "op_ici_attr_set");
    // A structure attribute FIRST, before the declared type decides: ip_rte_ind_v4 declares
    // `rte_info_fields` as a 64-bit integer handle (ip/formats.cpp), so the integer branch below
    // would match it and would read the caller's IpT_Rte_Ind_Ici_Fields* as an int.
    if (netlab::refport::has_ici_struct(*ici(i), sv(attr_name))) {
        std::va_list sap;
        va_start(sap, attr_name);
        const void* fd = va_arg(sap, const void*);
        va_end(sap);
        return ici_written(i, ok_fail(netlab::refport::store_ici_struct(*ici(i), sv(attr_name), fd)));
    }
    const auto kind = ici_attr_kind(*ici(i), sv(attr_name));
    if (!kind) return OPC_COMPCODE_FAILURE;
    std::va_list ap;
    va_start(ap, attr_name);
    ::Compcode rc = OPC_COMPCODE_FAILURE;
    if (*kind == npk::FieldKind::Double) {
        rc = ok_fail(kp::op_ici_attr_set_dbl(*ici(i), sv(attr_name), va_arg(ap, double)).has_value());
    } else if (*kind == npk::FieldKind::String) {
        // A structure to the caller (see structure_get): what was pushed is a pointer to one,
        // not a C string. Nil is the empty text; anything else only a registered store could
        // print, and reading the caller's struct as characters -- what this did until
        // 2026-12-25 -- stored whatever bytes preceded its first zero (finding K144).
        const void* p = va_arg(ap, const void*);
        if (p != nullptr) {
            va_end(ap);
            unimplemented("op_ici_attr_set (a structure attribute carried as text, with no store registered for it; "
                          "finding K144)");
        }
        rc = ok_fail(kp::op_ici_attr_set_str(*ici(i), sv(attr_name), "").has_value());
    } else if (*kind == npk::FieldKind::UInt || *kind == npk::FieldKind::Int) {
        rc = ici_wide_value(*ici(i), sv(attr_name))
                 ? ok_fail(kp::op_ici_attr_set_int64(*ici(i), sv(attr_name), va_arg(ap, long long)).has_value())
                 : ok_fail(kp::op_ici_attr_set_int32(*ici(i), sv(attr_name), va_arg(ap, int)).has_value());
    } else if (*kind == npk::FieldKind::Packet) {
        // A `structure` attribute the product declares as a packet: ip/ip_rte_slot.ex.c:44 hands a
        // Packet* from one slot process to another this way (the installation's ip_rte_slot.ic.m
        // declares `packet` as structure, default OPC_NIL). The ICI takes a COPY of the packet
        // and the caller's handle stays the caller's: in the reference the receiver gets the
        // very pointer and destroys it, so here the sender's PACKET handle is never destroyed.
        // That is not K58 (the ICI itself is the sender's object now) but the same kind of
        // thing one level down, and it is recorded as finding K77.
        const ::Packet* p = va_arg(ap, const ::Packet*);
        rc = p ? ok_fail(ici(i)->set_packet(sv(attr_name), *pk(p)).has_value()) : OPC_COMPCODE_FAILURE;
    } else {
        va_end(ap);
        unimplemented("op_ici_attr_set (structure attribute)");
    }
    va_end(ap);
    return ici_written(i, rc);
}

::Compcode op_ici_attr_get(const ::Ici* i, const char* attr_name, ...) {
    if (!i) return OPC_COMPCODE_FAILURE;
    // As op_ici_attr_set: a structure attribute before the declared type decides. A structure
    // nobody set is nil and the get succeeds (finding K2).
    if (netlab::refport::has_ici_struct(*ici(i), sv(attr_name)) ||
        ici_attr_kind(*ici(i), sv(attr_name)) == npk::FieldKind::String) {
        std::va_list sap;
        va_start(sap, attr_name);
        auto** sout = va_arg(sap, void**);
        va_end(sap);
        return structure_get(*ici(i), sv(attr_name), sout, "op_ici_attr_get").value_or(OPC_COMPCODE_FAILURE);
    }
    auto current = kp::op_ici_attr_get(*ici(i), sv(attr_name));
    if (!current) return OPC_COMPCODE_FAILURE;
    std::va_list ap;
    va_start(ap, attr_name);
    ::Compcode rc = OPC_COMPCODE_FAILURE;
    if (const auto* d = std::get_if<double>(&*current)) {
        auto* out = va_arg(ap, double*);
        if (out) { *out = *d; rc = OPC_COMPCODE_SUCCESS; }
    } else if (const auto* v = std::get_if<std::int64_t>(&*current)) {
        if (ici_wide_value(*ici(i), sv(attr_name))) {  // finding K74
            auto* out = va_arg(ap, long long*);
            if (out) { *out = static_cast<long long>(*v); rc = OPC_COMPCODE_SUCCESS; }
        } else {
            auto* out = va_arg(ap, int*);
            if (out) { *out = static_cast<int>(*v); rc = OPC_COMPCODE_SUCCESS; }
        }
    } else if (const auto* u = std::get_if<std::uint64_t>(&*current)) {
        if (ici_wide_value(*ici(i), sv(attr_name))) {  // finding K74
            auto* out = va_arg(ap, unsigned long long*);
            if (out) { *out = static_cast<unsigned long long>(*u); rc = OPC_COMPCODE_SUCCESS; }
        } else {
            auto* out = va_arg(ap, int*);
            if (out) { *out = static_cast<int>(*u); rc = OPC_COMPCODE_SUCCESS; }
        }
    } else if (const auto* nested = std::get_if<npk::NestedPacket>(&*current)) {
        // The receiving side of the packet attribute above: a handle of the receiver's own.
        // An attribute that holds no packet is nil, and the get succeeds (finding K2):
        // ip/ip_rte_slot.ic.m declares `packet@structure@OPC_NIL@`.
        auto** out = va_arg(ap, ::Packet**);
        if (out) {
            *out = (*nested && (*nested)->valid()) ? cpk(new npk::Packet(**nested)) : nullptr;
            rc = OPC_COMPCODE_SUCCESS;
        }
    } else {
        va_end(ap);
        unimplemented("op_ici_attr_get (structure attribute)");
    }
    va_end(ap);
    return rc;
}

::Compcode op_ima_obj_attr_get(::Objid objid, const char* attr_name, void* value_ptr) {
    refuse_read_of_written(objid);
    auto v = kp::op_ima_obj_attr_get(oid(objid), sv(attr_name));
    if (!v || !value_ptr) return OPC_COMPCODE_FAILURE;
    if (const auto* d = std::get_if<double>(&*v)) {
        *static_cast<double*>(value_ptr) = *d;
    } else if (const auto* s = std::get_if<std::string>(&*v)) {
        std::memcpy(value_ptr, s->c_str(), s->size() + 1);
    } else if (const auto* n = std::get_if<std::int64_t>(&*v)) {
        *static_cast<int*>(value_ptr) = static_cast<int>(*n);
    } else if (const auto* o = std::get_if<np::ObjId>(&*v)) {
        *static_cast<::Objid*>(value_ptr) = cid(*o);
    } else {
        return OPC_COMPCODE_FAILURE;
    }
    return OPC_COMPCODE_SUCCESS;
}

::Compcode op_ima_obj_attr_set(::Objid objid, const char* attr_name, ...) {
    if (attr_name != nullptr && std::string_view(attr_name) == "condition") {
        // An integer in the reference (OPC_BOOLINT_ENABLED / _DISABLED), as oms_failrec writes it.
        std::va_list cap;
        va_start(cap, attr_name);
        const int value = va_arg(cap, int);
        va_end(cap);
        if (condition_write_agrees(objid, attr_name, value)) return OPC_COMPCODE_SUCCESS;
    }
    refuse_foreign_write(objid);
    auto current = kp::op_ima_obj_attr_get(oid(objid), sv(attr_name));
    if (!current) return OPC_COMPCODE_FAILURE;
    std::va_list ap;
    va_start(ap, attr_name);
    // A module's failure and recovery interrupt modes are integers in the reference, written with
    // OPC_INTRPT_DISABLED, _LOCAL_ONLY or _NETWORK_WIDE (p_irpt_const.h:70-74), and the mode's
    // name here (process/src/network.cpp, add_module); reading the integer as a string pointer
    // was a fault at address 2 (ams_atm_dr_v3.pr.c:1846). Refused by name where the kernel cannot
    // honour it (kp::own_fail_mode_set).
    if (const std::string_view n = sv(attr_name); n == "failure intrpts" || n == "recovery intrpts") {
        const int v = va_arg(ap, int);
        va_end(ap);
        if (v < 0 || v > OPC_INTRPT_NETWORK_WIDE) return OPC_COMPCODE_FAILURE;
        const auto mode = v == 0 ? np::FailMode::Disabled : v == OPC_INTRPT_LOCAL_ONLY ? np::FailMode::LocalOnly
                                                                                        : np::FailMode::NetworkWide;
        const auto r = kp::own_fail_mode_set(oid(objid), n == "recovery intrpts", mode);
        if (!r && r.error() == np::KpError::Unimplemented)
            unimplemented("op_ima_obj_attr_set (\"failure intrpts\" or \"recovery intrpts\" of another module, or once "
                          "a failure has been posted: which modules hear a failure is decided when it is posted)");
        return ok_fail(r.has_value());
    }
    ::Compcode rc = OPC_COMPCODE_FAILURE;
    if (std::holds_alternative<double>(*current)) {
        rc = ok_fail(kp::op_ima_obj_attr_set_dbl(oid(objid), sv(attr_name), va_arg(ap, double)).has_value());
    } else if (std::holds_alternative<std::string>(*current)) {
        const char* s = va_arg(ap, const char*);
        rc = ok_fail(kp::op_ima_obj_attr_set_str(oid(objid), sv(attr_name), sv(s)).has_value());
    } else if (std::holds_alternative<std::int64_t>(*current)) {
        rc = ok_fail(kp::op_ima_obj_attr_set(oid(objid), sv(attr_name),
                                             np::AttrValue{static_cast<std::int64_t>(va_arg(ap, int))})
                         .has_value());
    } else if (std::holds_alternative<np::ObjId>(*current)) {
        rc = ok_fail(kp::op_ima_obj_attr_set(oid(objid), sv(attr_name),
                                             np::AttrValue{static_cast<np::ObjId>(va_arg(ap, unsigned))})
                         .has_value());
    }
    va_end(ap);
    return rc;
}

::Compcode op_ima_sim_attr_get(int value_type, const char* attr_name, void* value_ptr) {
    if (!value_ptr) return OPC_COMPCODE_FAILURE;
    switch (value_type) {
        case OPC_IMA_DOUBLE: return store(kp::op_ima_sim_attr_get_dbl(sv(attr_name)), static_cast<double*>(value_ptr));
        case OPC_IMA_INTEGER:
        case OPC_IMA_TOGGLE: {
            auto r = kp::op_ima_sim_attr_get_int32(sv(attr_name));
            if (!r) return OPC_COMPCODE_FAILURE;
            *static_cast<int*>(value_ptr) = *r;
            return OPC_COMPCODE_SUCCESS;
        }
        case OPC_IMA_STRING: {
            auto r = kp::op_ima_sim_attr_get_str(sv(attr_name));
            if (!r) return OPC_COMPCODE_FAILURE;
            std::memcpy(value_ptr, r->c_str(), r->size() + 1);
            return OPC_COMPCODE_SUCCESS;
        }
        default: return OPC_COMPCODE_FAILURE;
    }
}

// ---- procedures with no analogue in this product ------------------------------------------------
// Each aborts naming itself; see rule 2 at the top of this file.
#define NETLAB_NO_ANALOGUE(_ret, _name, _params) \
    _ret _name _params { unimplemented(#_name); }


// ---- finding K52: the 52 names this list refused while kp.cpp had a body for each ----------------
// Read one by one on 2026-12-22 against the kernel's own prototype (kernel_include/*_prim_prototypes.h)
// and the reference's call sites. Thirty-three are wired below. Seventeen stay refused, each with
// the reason in the message it aborts with, because the KP of that name does NOT do what the
// reference's prototype requires -- a body existing was never the question. Two were never the
// reference's procedures at all and are gone from opnet.h. Finding K52 in
// sim/docs/reference-findings.md has the table.
#define NETLAB_REFUSED(_ret, _name, _params, _why) \
    _ret _name _params { unimplemented(#_name " -- " _why); }

// -- interrupts routed to a child process. void in the kernel (irpt_prim_prototypes.h:83-87,
// :116-117). The process module refuses a handle that is not a live process of this module; the
// reference's kernel has no return value to say so with, so that is an abort here rather than a
// registration that silently did not happen.
void op_intrpt_port_register(int port_type, int port_index, ::Prohandle prohandle) {
    if (port_type != OPC_PORT_TYPE_STRM)
        unimplemented("op_intrpt_port_register (OPC_PORT_TYPE_STAT: the process module routes stream ports only)");
    if (!kp::op_intrpt_port_register(np::PortType::Stream, port_index, in_ph(prohandle)))
        unimplemented("op_intrpt_port_register (refused: not a live process of this module, or a negative index)");
}
// UNVERIFIED: what the reference does when nothing was registered for the port. Ours reports
// NotFound and this drops it, since the one call site (bridges/lacp_l2.pr.c:3137) cannot look.
void op_intrpt_port_deregister(int port_type, int port_index) {
    if (port_type != OPC_PORT_TYPE_STRM)
        unimplemented("op_intrpt_port_deregister (OPC_PORT_TYPE_STAT: the process module routes stream ports only)");
    (void) kp::op_intrpt_port_deregister(np::PortType::Stream, port_index);
}
void op_intrpt_type_register(int intrpt_type, ::Prohandle prohandle) {
    const auto t = k_intrpt(intrpt_type);
    if (!t) unimplemented("op_intrpt_type_register (an interrupt type this product never raises)");
    if (!kp::op_intrpt_type_register(*t, in_ph(prohandle)))
        unimplemented("op_intrpt_type_register (refused: not a live process of this module)");
}

// -- what a pending or current event carries (ev_prim_prototypes.h:54, :69, :81). OPC_NIL and
// OPC_OBJID_INVALID for a handle that names no event, which is what the reference's macro form
// would dereference and its function form answers.
// The ICI is the scheduler's own block when the scheduler made one with op_ici_create and the
// event stayed in its partition (finding K58); otherwise it is the copy the event carries.
void* op_ev_state(::Evhandle h) { const auto e = in_ev(h); return kp::op_ev_state(e).value_or(nullptr); }
::Objid op_ev_src_id(::Evhandle h) {
    const auto e = in_ev(h);
    return cid(kp::op_ev_src_id(e).value_or(np::kInvalidObjId));
}
::Ici* op_ev_ici(::Evhandle h) {
    const auto e = in_ev(h);
    auto r = kp::op_ev_ici(e);
    return r ? reinterpret_cast<::Ici*>(c_block_of(const_cast<npk::Ici*>(*r))) : nullptr;
}

// -- encapsulation flags (pk_prim_prototypes.h:125-131). The kernel's inline form is
// `flags |= 1 << index` with no check; an index outside 0..31 is undefined there and refused here.
void op_pk_encap_flag_set(::Packet* p, int index) {
    if (p == nullptr || !kp::op_pk_encap_flag_set(*pk(p), index))
        unimplemented("op_pk_encap_flag_set (a NIL packet, or a flag index outside 0..31)");
}
::Boolean op_pk_encap_flag_is_set(const ::Packet* p, int index) {
    if (p == nullptr) return OPC_FALSE;
    return kp::op_pk_encap_flag_is_set(*pk(p), index).value_or(false) ? OPC_TRUE : OPC_FALSE;
}

// -- the model mutexes (prg_prim_prototypes.h:114-124), as the reference's kernel defines them for
// a SEQUENTIAL run: op_kp_cover.h:1488-1516, "These are NO-OP if in sequential mode" -- create
// answers `(PrgT_Mutex *)(0x1)`, "an arbitrary value, but not OPC_NIL", and lock and unlock
// expand to nothing. What a model's mutex must guarantee is that no other process touches what it
// guards while it is held. Here that holds without one: the kernel runs one module's code at a
// time within a partition, and a model that keeps state other processes reach is confined to one
// partition by the state audit (ref_state_audit.py, ref_network_wide_models.inc;
// `<model> in more than one partition` is the abort) -- so, as in the reference's sequential
// build, there is nothing for the lock to do, and doing nothing cannot depend on the thread
// count. The value handed out is the reference's own, 0x1, measured (the K6 probe's line M,
// sim/tools/opnet/probes/k6-struct-fields/run.txt); it is never dereferenced. Callers:
// wireless_lan/wlan_mac.pr.c:1622, :3819, :6951, :8889 and wlan_mac_hcf.pr.c:1834 as op_mko
// generates them.
::PrgT_Mutex* op_prg_mt_mutex_create(int /*options*/, int /*rank*/, const char* /*description*/) {
    return reinterpret_cast<::PrgT_Mutex*>(std::uintptr_t{1});
}
::Compcode op_prg_mt_mutex_lock(::PrgT_Mutex* /*mutex*/, int /*option*/) { return OPC_COMPCODE_SUCCESS; }
::Compcode op_prg_mt_mutex_unlock(::PrgT_Mutex* /*mutex*/) { return OPC_COMPCODE_SUCCESS; }

// -- a radio transmitter channel's receiver group, and a delivered packet's transmission data
// (finding K110; sim/docs/process.md 8.1b). The group is the radio medium's
// (wireless::WirelessShared); the array op_radio_txch_rxgroup_get hands out is the CALLER'S, freed
// with op_prg_mem_free (wireless_lan/wlan_support.ex.c:695 gets it, :802 frees it), and
// op_radio_txch_rxgroup_set copies what it is given (the same caller frees its array at :804
// straight after the set).
::Compcode op_radio_txch_rxgroup_get(::Objid txch, unsigned int* count, ::Objid** objids) {
    auto g = kp::op_radio_txch_rxgroup_get(static_cast<np::ObjId>(txch));
    if (!g) unimplemented("op_radio_txch_rxgroup_get (an object that is not a radio transmitter channel of this product's radio medium)");
    if (count) *count = static_cast<unsigned int>(g->size());
    if (objids) {
        *objids = nullptr;
        if (!g->empty()) {
            auto* a = static_cast<::Objid*>(kp::op_prg_mem_alloc(g->size() * sizeof(::Objid)));
            for (std::size_t i = 0; i < g->size(); ++i) a[i] = static_cast<::Objid>((*g)[i]);
            *objids = a;
        }
    }
    return OPC_COMPCODE_SUCCESS;
}
::Compcode op_radio_txch_rxgroup_set(::Objid txch, unsigned int count, const ::Objid* objids) {
    std::vector<np::ObjId> g;
    for (unsigned int i = 0; i < count && objids != nullptr; ++i) g.push_back(static_cast<np::ObjId>(objids[i]));
    if (!kp::op_radio_txch_rxgroup_set(static_cast<np::ObjId>(txch), g))
        unimplemented("op_radio_txch_rxgroup_set (an object that is not a radio transmitter channel, or a list naming one that is not a receiver channel, of this product's radio medium)");
    return OPC_COMPCODE_SUCCESS;
}
// An attribute the radio medium leaves unset (WirelessShared::write_tda names them) aborts naming
// its index: the reference's kernel would hand back a value this product does not have.
double op_td_get_dbl(const ::Packet* p, int attr) {
    if (p == nullptr) unimplemented("op_td_get_dbl (a NIL packet)");
    auto v = kp::op_td_get_dbl(*pk(p), attr);
    if (!v)
        unimplemented(("op_td_get_dbl (transmission data attribute " + std::to_string(attr) +
                       ", which this packet's transmission did not set)").c_str());
    return *v;
}
int op_td_get_int(const ::Packet* p, int attr) { return static_cast<int>(op_td_get_dbl(p, attr)); }
void op_td_set_dbl(::Packet* p, int attr, double v) {
    if (p == nullptr || !kp::op_td_set_dbl(*pk(p), attr, v))
        unimplemented("op_td_set_dbl (a NIL packet, or an index outside 0..OPC_TDA_RA_MAX_INDEX)");
}
void op_td_set_int(::Packet* p, int attr, int v) {
    if (p == nullptr || !kp::op_td_set_int(*pk(p), attr, v))
        unimplemented("op_td_set_int (a NIL packet, or an index outside 0..OPC_TDA_RA_MAX_INDEX)");
}

// -- three questions about the run (sim_prim_prototypes.h:51, :55, :89; PrgT_Date is a double,
// prg_date.h:22). Without OPD_SUPPORT_ANIMATION the kernel's op_sim_anim is the constant OPC_FALSE
// (op_kp_cover.h:1808-1812); ours reads a simulation attribute that defaults to it.
::Boolean op_sim_anim(void) { return kp::op_sim_anim() ? OPC_TRUE : OPC_FALSE; }
::Boolean op_sim_at_end(void) { return kp::op_sim_at_end() ? OPC_TRUE : OPC_FALSE; }
double op_sim_base_time_get(void) { return kp::op_sim_base_time_get(); }

// -- op_prg_list_map (prg_prim_prototypes.h:77-79; prg.h:61 for the procedure type). The C List
// IS PrgT_List (see op_prg_list_create), so kp::op_prg_list_map, which walks a kp::List, is NOT
// what a C caller may reach: this walks the prg list. Over a snapshot, so the procedure may
// remove the element it is handed -- the one call site's does
// (ip/ip_cmn_rte_table.ex.c:4447-4448, `..._dest_src_table_entry_remove`).
// UNVERIFIED: whether the reference stops the walk on a particular return value; the procedure
// returns int and no header says what for. Every element is visited here.
void op_prg_list_map(::List* l, ::PrgT_List_Map_Proc mapfun, void* state) {
    if (l == nullptr || mapfun == nullptr) return;
    const int n = prg_list_size(l);
    std::vector<void*> snapshot;
    snapshot.reserve(static_cast<size_t>(n > 0 ? n : 0));
    for (int i = 0; i < n; ++i) snapshot.push_back(prg_list_access(l, i));
    for (void* e : snapshot) (void) mapfun(state, e);
}

// -- log entries (prg_prim_prototypes.h:197-207). The kernel's option bits are not the process
// layer's: p_prg_const.h:52-55 is NO_SEVERITY 1, NO_TIME 2, NO_EVENT 4, NO_NODE 8, and
// kp.hpp has NO_EVENT 1, NO_TIME 2, NO_NODE 4 and no NO_SEVERITY, so they are translated by name.
::Compcode op_prg_log_entry_write_t(::Log_Handle handle, double tval, const char* format, ...) {
    if (handle.id == 0 || handle.id > log_table().size()) return OPC_COMPCODE_FAILURE;
    std::va_list ap;
    va_start(ap, format);
    const std::string text = vformat(format, ap);
    va_end(ap);
    return ok_fail(kp::op_prg_log_entry_write_t(log_table()[handle.id - 1], netlab::SimTime::from_seconds(tval), text)
                       .has_value());
}
::Compcode op_prg_log_entry_write_options(::Log_Handle handle, int options, const char* format, ...) {
    if (handle.id == 0 || handle.id > log_table().size()) return OPC_COMPCODE_FAILURE;
    std::va_list ap;
    va_start(ap, format);
    const std::string text = vformat(format, ap);
    va_end(ap);
    // The KP layer's three bits are the kernel's (asserted at the top of this file); the fourth,
    // NO_SEVERITY, the KP layer does not have and it is dropped here as it was before.
    const unsigned o = static_cast<unsigned>(options) &
                       (netlab_kp_number::log_no_event | netlab_kp_number::log_no_time | netlab_kp_number::log_no_node);
    return ok_fail(kp::op_prg_log_entry_write_options(log_table()[handle.id - 1], o, text).has_value());
}
// The reference's handle carries its severity BY VALUE (p_prg_type.h:55-61), so this changes the
// one handle whose address it is given. Ours is an index into a table, so every copy of the
// handle made before the call changes with it. All seventeen call sites set the severity of a
// file-scope handle straight after creating it, where the two cannot be told apart.
::Compcode op_prg_log_handle_severity_set(::Log_Handle* handle_ptr, int severity) {
    if (handle_ptr == nullptr || handle_ptr->id == 0 || handle_ptr->id > log_table().size())
        return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_prg_log_handle_severity_set(log_table()[handle_ptr->id - 1], severity).has_value());
}

// -- a debugger command (prg_prim_prototypes.h:135-139). The process layer keeps a command, a
// label and one line of help; `usage` and `long_desc` have nowhere to go and are dropped, which
// loses help text and nothing else. A state-destroy procedure is refused: nothing here would
// ever call it. Both reference call sites pass OPC_NIL for it.
::Compcode op_prg_odb_command_register(const char* command_name, const char* /*usage*/, const char* category,
                                       const char* short_desc, const char* /*long_desc*/,
                                       ::SimT_Prg_Odb_Command_Callback callback, void* state_ptr,
                                       ::SimT_Prg_Odb_State_Destroy destroy_callback) {
    if (destroy_callback != nullptr) unimplemented("op_prg_odb_command_register (with a state-destroy procedure)");
    if (callback == nullptr) return OPC_COMPCODE_FAILURE;
    auto proc = [callback](std::string_view arguments, void* state) {
        return callback(std::string(arguments).c_str(), state);
    };
    return ok_fail(
        kp::op_prg_odb_command_register(sv(category), sv(command_name), sv(short_desc), proc, state_ptr).has_value());
}

// -- pooled and categorised memory. op_prg_pmo_alloc and op_prg_cmo_alloc are the prg shim's
// (src/prg_c_shim.cpp), so the two frees are too. kp::op_prg_cmo_dealloc is NOT reachable from C
// and must not become so: it steps back over a header that kp::op_prg_cmo_alloc writes in front
// of the block, and a block from prg_cmo_alloc has none -- wiring "the KP of the same name" here
// would have freed eight bytes before every block. op_prg_pmo_dealloc is not one of K52's 52 (the
// KP layer answers Unimplemented for it) and is wired with its twin because it was refused for
// the same non-reason.
void op_prg_pmo_dealloc(void* ptr) { prg_pmo_dealloc(ptr); }
void op_prg_cmo_dealloc(void* ptr) { prg_mem_free(ptr); }    // prg_mem_funcs.h:92-93: the same procedure

// -- a generic data file as a list of its lines (prg_prim_prototypes.h:44-45). Each element is a
// string the caller owns; the reference's callers free the list with op_prg_list_free.
// The reference resolves `file_name` against its model directories (its own failure message says
// so, oms_dist_support.ex.c:446-450). This product's stand-in for them is two directories, in this
// order (2026-12-25): ref/data, where the reference's own data files are kept with their provenance
// (ref/data/PROVENANCE.tsv), and then the working directory, where a user's own file goes. The
// shipped tables therefore cannot be shadowed by a file of the same name in the working directory.
// A name with a directory part is opened as given; a bare name without a suffix is tried as .gdf
// and then as .csv (kp.hpp says why, and that the preference is ours) -- igrp asks for
// "igrp_metric_compute_support" (ref/src/igrp.pr.c:647). A file found nowhere is OPC_NIL -- the
// reference's own answer for a file it cannot find. '#' lines and blank lines are dropped by the
// KP; that is measured against one shipped .gdf (process-kp-coverage.md) and UNVERIFIED as a rule.
// gdf_read_lines is the same search for this product's own callers (src/refport_igrp_models.cpp).
extern "C++" {
namespace netlab::refport {
std::optional<std::vector<std::string>> gdf_read_lines(std::string_view file_name) {
    std::vector<std::string> dirs{NETLAB_REFPORT_DATA_DIR};
    std::error_code ec;
    const std::filesystem::path cwd = std::filesystem::current_path(ec);
    if (!ec) dirs.push_back(cwd.string());
    auto r = kp::op_prg_gdf_read(file_name, dirs);
    if (!r) return std::nullopt;
    return std::move(*r);
}
}  // namespace netlab::refport
}  // extern "C++"

::List* op_prg_gdf_read(const char* file_name) {
    auto r = netlab::refport::gdf_read_lines(sv(file_name));
    if (!r) return nullptr;
    ::List* out = prg_list_create();
    for (const std::string& line : *r) {
        char* copy = static_cast<char*>(kp::op_prg_mem_alloc(line.size() + 1));
        std::memcpy(copy, line.c_str(), line.size() + 1);
        (void) prg_list_insert(out, copy, PRGC_LISTPOS_TAIL);
    }
    return out;
}

// -- the global lock (prg_prim_prototypes.h:126-130). One recursive mutex for the process, which
// is what two reference files guard a first-call initialisation with (ospf/ospf_pkt_sup.ex.c:44-75,
// wimax/wimax_phy_support.ex.c:2127-2135).
::Compcode op_prg_mt_global_lock(void) { return ok_fail(kp::op_prg_mt_global_lock().has_value()); }
::Compcode op_prg_mt_global_unlock(void) { return ok_fail(kp::op_prg_mt_global_unlock().has_value()); }

// -- a state variable of another process, by name (pro_prim_prototypes.h:68-69,
// ima_prim_prototypes.h:109-110). For a ported model the name is resolved by the model's own
// generated `_svar` procedure, so it is the reference's table that answers. OPC_NIL for a name
// the model does not have, and for a process in another partition, which the KP refuses.
void* op_pro_svar_get(::Prohandle prohandle, const char* svar_name) {
    return kp::op_pro_svar_get(in_ph(prohandle), sv(svar_name)).value_or(nullptr);
}
void* op_ima_obj_svar_get(::Objid objid, const char* svar_name) {
    return kp::op_ima_obj_svar_get(oid(objid), sv(svar_name)).value_or(nullptr);
}

// -- the G/G/1 waiting-time estimator (dist_prim_prototypes.h:44-64; op_kp_cover.h:312-315 makes
// op_dist_qwait_est the seven-argument procedure with OPC_TRUE and 0.0). The kernel's own body
// is not in the installation; kp.cpp's is the reference's `oms_bgutil_qwait_estimate`
// (oms_bgutil.ex.c:9340-9719) with the bgutil extras taken out, so it is the reference's
// arithmetic by inference and UNVERIFIED against the kernel procedure itself.
// A refused estimate answers OPC_DBL_INVALID and leaves the handle as it was.
::Qwhandle op_dist_qwait_gg1_handle_create(double est_start_time, ::SimT_Qwait_Job_Work_Proc est_job_work_proc,
                                           ::SimT_Qwait_Job_Inter_Arrvl_Proc est_job_inter_arrvl_proc,
                                           ::SimT_Qwait_Long_Interval_Work_Proc long_interval_work_proc,
                                           double pre_existing_work, int long_interval_ia_num,
                                           int long_interval_single_job_num) {
    auto r = kp::op_dist_qwait_gg1_handle_create(est_start_time, est_job_work_proc, est_job_inter_arrvl_proc,
                                                 long_interval_work_proc, pre_existing_work, long_interval_ia_num,
                                                 long_interval_single_job_num);
    return out_qw(r ? *r : np::kp::Qwhandle{});
}
double op_dist_qwait_estimate(double est_end_time, double est_job_arrival_rate, void* est_job_work_proc_state,
                              double new_work, ::Boolean outgoing_traffic, double processed_work,
                              ::Qwhandle* qwait_handle_ptr) {
    if (qwait_handle_ptr == nullptr) return OPC_DBL_INVALID;
    np::kp::Qwhandle h = in_qw(*qwait_handle_ptr);
    auto r = kp::op_dist_qwait_estimate(est_end_time, est_job_arrival_rate, est_job_work_proc_state, new_work,
                                        outgoing_traffic != OPC_FALSE, processed_work, h);
    if (!r) return OPC_DBL_INVALID;
    *qwait_handle_ptr = out_qw(h);
    return *r;
}
double op_dist_qwait_est(double est_end_time, double est_job_arrival_rate, void* est_job_work_proc_state,
                         double new_work, ::Qwhandle* qwait_handle_ptr) {
    return op_dist_qwait_estimate(est_end_time, est_job_arrival_rate, est_job_work_proc_state, new_work, OPC_TRUE,
                                  0.0, qwait_handle_ptr);
}

// -- segmentation and reassembly buffers (sar_prim_prototypes.h, the lines opnet.h gives).
// The module that created a buffer keeps it alive (op_sar_buf_create), so a destroyed handle
// still points at an object and every procedure below refuses it rather than reading freed
// memory. 55 call sites in 22 files destroy one.
void op_sar_buf_destroy(::Sbhandle buf) {
    if (buf != nullptr) (void) kp::op_sar_buf_destroy(sb(buf));
}
// The four option bits are the kernel's on both sides (p_sr_const.h:32-35; asserted at the top of
// this file), so the integer passes through. Until finding K57 the two flush bits were exchanged
// in sar.hpp and translated here.
void op_sar_buf_options_set(::Sbhandle buf, int options, double flush_time) {
    if (buf == nullptr) return;
    const unsigned o = static_cast<unsigned>(options) & (netlab_kp_number::sar_pk_bndry | netlab_kp_number::sar_seg_pad |
                                                         netlab_kp_number::sar_flush_auto | netlab_kp_number::sar_flush_timed);
    (void) kp::op_sar_buf_options_set(sb(buf), o, flush_time);
}
OpT_Sar_Size op_sar_buf_size(::Sbhandle buf) {
    if (buf == nullptr) return 0;
    auto r = kp::op_sar_buf_size(sb(buf));
    return r ? static_cast<OpT_Sar_Size>(*r) : 0;
}
// The buffer takes the packet. `label` is what op_sar_rsgbuf_lbl_seg_range_get later looks a
// segmented packet up by; 27 of the 28 call sites pass 0 and one passes the packet's id.
void op_sar_segbuf_pk_insert(::Sbhandle buf, ::Packet* pkptr, VosT_Int64 label) {
    if (buf == nullptr || pkptr == nullptr) return;
    if (label < 0) unimplemented("op_sar_segbuf_pk_insert (a negative label)");
    std::unique_ptr<npk::Packet> owned(take(pkptr));
    (void) kp::op_sar_segbuf_pk_insert(sb(buf), std::move(*owned), static_cast<npk::PacketId>(label));
}
::Packet* op_sar_srcbuf_seg_remove(::Sbhandle buf, SimT_Sar_Size num_bits) {
    if (buf == nullptr || num_bits < 0) return nullptr;
    auto r = kp::op_sar_srcbuf_seg_remove(sb(buf), static_cast<std::uint64_t>(num_bits));
    return r ? cpk(new npk::Packet(std::move(*r))) : nullptr;
}
::Packet* op_sar_srcbuf_seg_access(::Sbhandle buf, SimT_Sar_Size num_bits) {
    if (buf == nullptr || num_bits < 0) return nullptr;
    auto r = kp::op_sar_srcbuf_seg_access(sb(buf), static_cast<std::uint64_t>(num_bits));
    return r ? cpk(new npk::Packet(std::move(*r))) : nullptr;
}
::Compcode op_sar_srcbuf_bits_flush(::Sbhandle buf, SimT_Sar_Size first_bit, SimT_Sar_Size num_bits) {
    if (buf == nullptr || first_bit < 0 || num_bits < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_sar_srcbuf_bits_flush(sb(buf), static_cast<std::uint64_t>(first_bit),
                                                static_cast<std::uint64_t>(num_bits))
                       .has_value());
}
// UNVERIFIED: that `flush_time` is an AGE in seconds and not an absolute time. The header names
// it as it names op_sar_buf_options_set's timeout, and the one call site passes 0.0 while tearing
// a connection down (atm/ams_aal34_conn_v3.pr.c:673), which empties the buffer under the first
// reading and does nothing under the second.
void op_sar_rsmbuf_pk_flush(::Sbhandle buf, double flush_time) {
    if (buf != nullptr) (void) kp::op_sar_rsmbuf_pk_flush(sb(buf), flush_time);
}

// ---- op_ima_obj_pos_get ------------------------------------------------------------------------
// PROVENANCE: ours, from a measurement of the reference (2026-12-23, one run of
// sim/tools/opnet/probes/geo-pdf/NLGQmk.em.c; output in that directory's run.txt).
//
// What the reference answers, measured:
//   * a NODE or a SUBNET: latitude, longitude and altitude, then the geocentric x, y, z of that
//     point (ima_prim_prototypes.h:26-28 names the last three geo_xptr, geo_yptr, geo_zptr). The
//     three are prg_geo_lat_long_alt_to_geoxyz of the first three, to every printed digit, and that
//     is a SPHERE of radius 6378137 m (VOSC_EARTH_RADIUS_METERS, vos.h:339) plus the altitude:
//     (R + alt) cos(lat) cos(lon), (R + alt) cos(lat) sin(lon), (R + alt) sin(lat), within 5e-6 m
//     of all eight nodes' figures.
//   * anything else, a module for one: "Object (N) has incorrect type (processor); node objects
//     are expected", a recoverable error, OPC_COMPCODE_FAILURE, and nothing written through the
//     six pointers.
//   * in a subnet whose grid unit is DEGREES, the latitude is the object's `y position` and the
//     longitude its `x position`.
//   * in a subnet whose grid unit is METRES, placed in a degree subnet: the subnet's `x position`,
//     `y position` are its CENTRE and its `x span`, `y span` are in the PARENT's units; a child's
//     x and y are metres east and SOUTH of the subnet's upper-left corner. The latitude is the
//     corner's less y / (R pi / 180), and the longitude the corner's plus
//     x / (R pi / 180 cos(latitude)) -- the cosine of the point's own latitude, which is how
//     (100, 100) m from a corner at the pole comes out at longitude 37.2957795157.
// What this product does with that. Our network document has no grid unit and no span: its x and
// y are metres (sim/docs/netmodel.md 2.3), its y grows downward as the reference's metre grid
// does, and a node's position is the document's (registry::instantiate copies `x position`,
// `y position` and `altitude` onto the node, and its trajectory as the compound `trajectory`).
// So the top of our network is read as a metre grid. Its upper-left corner is the one the network
// declares on its top object (`corner latitude`, `corner longitude`, netmodel/geometry.hpp; the
// document's `extensions`, which registry::instantiate copies there) -- the same attributes the
// radio medium measures its distances with (finding W63). A network that declares none is THE ONE
// CHOICE HERE THAT IS OURS AND NOT THE REFERENCE'S: its corner is latitude 0, longitude 0, where
// two nodes 100 m apart on the grid are 100 m apart in geocentric x, y, z to the curvature of the
// earth. Away from the equator the mapping is not a rigid motion (the cosine of each point's own
// latitude): points that differ in latitude are further apart on the earth than on the grid.
// An object whose parent carries a `grid unit` of 5 (OPC_GRID_UNIT_DEG, opnet_constants.h:35) or
// "degrees" is read the reference's other way. The mapping and the geocentric point are
// netmodel::metre_grid_lat_long and netmodel::geocentric, the one implementation of both.
// A node that moves is where its trajectory puts it at the current time, by the rule
// netmodel::Trajectory states (linear between waypoints, at its own position before the first).
// Not reproduced: a point AT a pole, where the reference's longitude is whatever its libm makes
// of a division by cos(90 degrees) (m1 in run.txt); ours is the same formula on this machine's.
// C++ linkage: these return C++ types, and this file's definitions are inside extern "C".
extern "C++" {
namespace {
double pos_attr(np::ObjId o, const char* name) { return kp::op_ima_obj_attr_get_dbl(o, name).value_or(0.0); }
bool grid_is_degrees(np::ObjId subnet) {
    if (auto s = kp::op_ima_obj_attr_get_str(subnet, "grid unit")) return *s == "degrees" || *s == "5";
    if (auto i = kp::op_ima_obj_attr_get_int32(subnet, "grid unit")) return *i == 5;  // OPC_GRID_UNIT_DEG
    return false;
}
bool is_position_object(np::ObjType t) {
    return t == np::ObjType::Node || t == np::ObjType::NodeMobile || t == np::ObjType::NodeSat ||
           t == np::ObjType::SubnetFix || t == np::ObjType::SubnetMobile || t == np::ObjType::SubnetSat;
}
// x, y, altitude of `o` in its parent's grid, at the current time.
netlab::netmodel::Position local_position(np::ObjId o) {
    netlab::netmodel::Position p{pos_attr(o, "x position"), pos_attr(o, "y position"), pos_attr(o, "altitude")};
    auto traj = kp::op_ima_obj_attr_get_objid(o, "trajectory");
    if (!traj) return p;
    std::vector<netlab::netmodel::Waypoint> wps;
    const int n = kp::op_topo_child_count(*traj, np::ObjType::Generic).value_or(0);
    for (int i = 0; i < n; ++i) {
        auto row = kp::op_topo_child(*traj, np::ObjType::Generic, i);
        if (!row) continue;
        wps.push_back(netlab::netmodel::Waypoint{netlab::SimTime::from_seconds(pos_attr(*row, "time")),
                                         netlab::netmodel::Position{pos_attr(*row, "x"), pos_attr(*row, "y"),
                                                            pos_attr(*row, "altitude")}});
    }
    auto t = netlab::netmodel::Trajectory::make(std::move(wps));
    if (!t) unimplemented("op_ima_obj_pos_get (a trajectory netmodel::Trajectory refuses)");
    return t->at(kp::op_sim_time().value_or(netlab::SimTime{}), p);
}
// Latitude and longitude of `o`: see above.
void lat_long(np::ObjId o, double& lat, double& lon) {
    const netlab::netmodel::Position p = local_position(o);
    const np::ObjId parent = kp::op_topo_parent(o).value_or(np::kInvalidObjId);
    if (parent != np::kInvalidObjId && grid_is_degrees(parent)) {
        lat = p.y;
        lon = p.x;
        return;
    }
    // A metre grid. Its upper-left corner: the reference's rule for a subnet that has a degree
    // parent and spans; for the top object, the corner the network declares (finding W63, the
    // same attributes the radio medium measures its distances with, wireless::earth_anchor_of);
    // else ours (0, 0).
    double corner_lat = 0.0, corner_lon = 0.0;
    if (parent != np::kInvalidObjId) {
        const np::ObjId grand = kp::op_topo_parent(parent).value_or(np::kInvalidObjId);
        if (grand != np::kInvalidObjId && grid_is_degrees(grand) &&
            kp::op_ima_obj_attr_exists(parent, "x span").value_or(false)) {
            double c_lat = 0.0, c_lon = 0.0;
            lat_long(parent, c_lat, c_lon);
            corner_lat = c_lat + pos_attr(parent, "y span") / 2.0;
            corner_lon = c_lon - pos_attr(parent, "x span") / 2.0;
        } else if (grand == np::kInvalidObjId) {
            if (const np::Network* net = kp::op_kp_network()) {
                if (const auto a = netlab::wireless::earth_anchor_of(*net); a && !a->degrees) {
                    corner_lat = a->corner_lat_deg;
                    corner_lon = a->corner_lon_deg;
                }
            }
        }
    }
    // The one implementation of the mapping, shared with the medium (netmodel/geometry.hpp).
    const netlab::netmodel::LatLong ll = netlab::netmodel::metre_grid_lat_long(corner_lat, corner_lon, p.x, p.y);
    lat = ll.lat_deg;
    lon = ll.lon_deg;
}
}  // namespace
}  // extern "C++"

// op_apptrack_rx_processing_disable: the reference's documentation of the procedure that calls it
// (applications/apptrack_support.ex.c:571-578): "disable the automatic tagging of packets at the
// receiver channel", for a receiver or one of its channels. This kernel tags no packet at any
// receiver -- it has no application tracking at all, and every other op_apptrack_* refuses by name
// -- so the state the call asks for is the state every receiver is already in, and the call is
// answered rather than refused: SUCCESS for a receiver or a receiver channel, FAILURE for anything
// else (what the reference does then is not measured). wlan_mac.pr.c:1539 calls it at the MAC's
// initialisation on its radio receiver, unguarded by any apptrack handle.
::Compcode op_apptrack_rx_processing_disable(::Objid rx_objid) {
    const auto type = kp::op_id_to_type(oid(rx_objid));
    if (!type) return OPC_COMPCODE_FAILURE;
    switch (*type) {
        case np::ObjType::PtRx: case np::ObjType::PtRxCh: case np::ObjType::RaRx: case np::ObjType::RaRxCh:
        case np::ObjType::BusRx: case np::ObjType::BusRxCh:
            return OPC_COMPCODE_SUCCESS;
        default:
            return OPC_COMPCODE_FAILURE;
    }
}

::Compcode op_ima_obj_pos_get(::Objid objid, double* lat_ptr, double* long_ptr, double* alt_ptr, double* geo_xptr,
                              double* geo_yptr, double* geo_zptr) {
    const np::ObjId o = oid(objid);
    auto type = kp::op_id_to_type(o);
    if (!type || !is_position_object(*type)) {
        // The reference names the object's type in the parenthesis; "processor" is the one word
        // measured, so another type is reported without one.
        char line[128];
        if (type && *type == np::ObjType::Processor)
            std::snprintf(line, sizeof line,
                          "Object (%d) has incorrect type (processor); node objects are expected.",
                          static_cast<int>(objid));
        else
            std::snprintf(line, sizeof line, "Object (%d) has incorrect type; node objects are expected.",
                          static_cast<int>(objid));
        (void)kp::op_sim_error(np::SimErrorKind::Recover, line, "KP (op_ima_obj_pos_get)");
        return OPC_COMPCODE_FAILURE;
    }
    double lat = 0.0, lon = 0.0;
    lat_long(o, lat, lon);
    const double alt = local_position(o).altitude;
    const netlab::netmodel::Geocentric g = netlab::netmodel::geocentric(lat, lon, alt);
    if (lat_ptr) *lat_ptr = lat;
    if (long_ptr) *long_ptr = lon;
    if (alt_ptr) *alt_ptr = alt;
    if (geo_xptr) *geo_xptr = g.x;
    if (geo_yptr) *geo_yptr = g.y;
    if (geo_zptr) *geo_zptr = g.z;
    return OPC_COMPCODE_SUCCESS;
}

// -- the five that stay refused (fifteen until 2026-12-23: the three mutex names were given the reference's sequential definition and the seven pointer-field names were implemented, finding K6). The KP of each name has a body; it is the wrong body for
// the reference's prototype, and the reason is what the abort prints.
// The seven pointer-field names (finding K6, closed 2026-12-23): a structure field is a
// packet::StructRef, which owns the block through the model's deallocation procedure and is
// deep-copied through its copy procedure by op_pk_copy (kp::op_pk_*_struct).
::Compcode op_pk_nfd_set_ptr(::Packet* p, const char* f, void* value, ::SimT_Pk_Fd_Struct_Copy_Proc copy,
                             ::SimT_Pk_Fd_Struct_Dealloc_Proc dealloc, int alloc_size) {
    if (!p) return OPC_COMPCODE_FAILURE;
    if (netlab::refport::has_pk_struct(*pk(p), sv(f))) return op_pk_nfd_set(p, f, value, copy, dealloc, alloc_size);
    return ok_fail(kp::op_pk_nfd_set_struct(*pk(p), sv(f), struct_ref(value, copy, dealloc, alloc_size)).has_value());
}
::Compcode op_pk_nfd_get_ptr(const ::Packet* p, const char* f, void** out) {
    if (!p || !out) return OPC_COMPCODE_FAILURE;
    if (netlab::refport::has_pk_struct(*pk(p), sv(f))) return op_pk_nfd_get(p, f, out);
    auto r = kp::op_pk_nfd_get_struct(*const_cast<npk::Packet*>(pk(p)), sv(f));
    if (!r) return OPC_COMPCODE_FAILURE;
    *out = *r;
    return OPC_COMPCODE_SUCCESS;
}
::Compcode op_pk_nfd_access_read_only_ptr(const ::Packet* p, const char* f, const void** out) {
    if (!p || !out) return OPC_COMPCODE_FAILURE;
    // A materialised structure (struct_fields.hpp) first, as op_pk_nfd_access does: `fields` of
    // ip_dgram_v4 is one (wireless_lan/wlan_mac_hcf.pr.c:2392 as op_mko generates it reads it).
    if (netlab::refport::has_pk_struct(*pk(p), sv(f))) {
        void* built = netlab::refport::materialise_pk_struct(*pk(p), sv(f));
        if (built == nullptr) return OPC_COMPCODE_FAILURE;
        *out = built;
        return OPC_COMPCODE_SUCCESS;
    }
    auto r = kp::op_pk_nfd_access_struct(*const_cast<npk::Packet*>(pk(p)), sv(f), false);
    if (!r) return OPC_COMPCODE_FAILURE;
    *out = *r;
    return OPC_COMPCODE_SUCCESS;
}
::Compcode op_pk_nfd_size_set(::Packet* p, const char* field_name, int size_bits) {
    if (!p) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_nfd_size_set(*pk(p), sv(field_name), field_bits(size_bits, "op_pk_nfd_size_set"))
                       .has_value());
}
::Compcode op_pk_fd_set_ptr(::Packet* p, int index, void* value, ::OpT_Packet_Size field_size,
                            ::SimT_Pk_Fd_Struct_Copy_Proc copy, ::SimT_Pk_Fd_Struct_Dealloc_Proc dealloc, int alloc_size) {
    if (!p || index < 0) return OPC_COMPCODE_FAILURE;
    const auto i = static_cast<std::size_t>(index);
    return ok_fail(set_struct_sized(*pk(p), i, struct_ref(value, copy, dealloc, alloc_size), field_size,
                                    "op_pk_fd_set_ptr"));
}
::Compcode op_pk_fd_get_ptr(const ::Packet* p, int index, void** out) {
    if (!p || index < 0 || !out) return OPC_COMPCODE_FAILURE;
    auto r = kp::op_pk_fd_get_struct(*const_cast<npk::Packet*>(pk(p)), static_cast<std::size_t>(index));
    if (!r) return OPC_COMPCODE_FAILURE;
    *out = *r;
    return OPC_COMPCODE_SUCCESS;
}
::Compcode op_pk_fd_access_ptr(const ::Packet* p, int index, void** out) {
    if (!p || index < 0 || !out) return OPC_COMPCODE_FAILURE;
    auto r = kp::op_pk_fd_access_struct(*const_cast<npk::Packet*>(pk(p)), static_cast<std::size_t>(index), true);
    if (!r) return OPC_COMPCODE_FAILURE;
    *out = *r;
    return OPC_COMPCODE_SUCCESS;
}
::Compcode op_pk_fd_access_read_only_ptr(const ::Packet* p, int index, const void** out) {
    if (!p || index < 0 || !out) return OPC_COMPCODE_FAILURE;
    auto r = kp::op_pk_fd_access_struct(*const_cast<npk::Packet*>(pk(p)), static_cast<std::size_t>(index), false);
    if (!r) return OPC_COMPCODE_FAILURE;
    *out = *r;
    return OPC_COMPCODE_SUCCESS;
}
NETLAB_REFUSED(::Compcode, op_pk_fd_set_info, (::Packet*, int, OpT_Packet_Size),
               "the reference's third argument is a field SIZE (pk_prim_prototypes.h:180-181); the KP of this name takes a pointer and stores it as the field's value")
// op_pk_format_print_proc_set is NOT in this list any more, though K52 refused it for a true
// reason (the KP of that name wants a procedure of another shape). The token-ring LLC's tag helper
// registers a print procedure the first time a tag is created (ref/src/oms_vlan_support.ex.c:43);
// the registration is recorded above and the procedure is never called, because nothing in this
// product prints a structure field.
NETLAB_REFUSED(void, op_subq_sort, (int),
               "the reference sorts by the subqueue's own configured order and takes no comparison (q_prim_prototypes.h:68-69); the KP of this name needs one, and no reference source calls it")
NETLAB_REFUSED(void*, op_prg_random_gen_create, (int),
               "the one call site seeds it from the wall clock (h323/h323_mgr.pr.c:568, `time (OPC_NIL)`), which this product's determinism contract cannot honour; and the KP's generator is drawn through a `limit` the reference's op_prg_random_integer_gen has no parameter for")
NETLAB_REFUSED(int, op_prg_random_integer_gen, (void*),
               "see op_prg_random_gen_create: the reference returns a raw integer from the generator alone (prg_prim_prototypes.h:178-179); the KP of this name returns one below a limit it must be given")

// pk_prim_prototypes.h:26-27: (packet, node), returning nothing. It names the one node that is to
// receive a packet the whole bus or cell would otherwise receive (jammers/comm_station.pr.c:265,
// docsis/docsis_cm_mac.pr.c:1845), and the kernel honours it in the transmission itself, which is
// the link and pipeline layer's and has no such restriction here.
NETLAB_REFUSED(void, op_pk_bcast_unique, (::Packet*, ::Objid),
               "the bus and radio transmission here deliver to every receiver and cannot be restricted to one node")
NETLAB_NO_ANALOGUE(int, op_strm_pksize, (int))
NETLAB_NO_ANALOGUE(OpT_uInt64, op_ici_id, (const ::Ici*))
NETLAB_NO_ANALOGUE(void, op_prg_log_handle_destroy, (::Log_Handle))
NETLAB_NO_ANALOGUE(double, op_prg_random_double_gen, (void*))
NETLAB_NO_ANALOGUE(::List*, op_prg_tfile_name_list_get, (int))
NETLAB_NO_ANALOGUE(::Compcode, op_ima_obj_attr_get_color, (::Objid, const char*, int*))
NETLAB_NO_ANALOGUE(::Compcode, op_ima_obj_pos_notification_register, (::Objid, ::OpT_Int32, int))
// op_ima_obj_command: a command the transmitter's process model declares (FsmDef::commands) is
// delivered; any other has nothing to act on it here and aborts naming itself, because the
// reference's callers only warn on a failure (ethcoax/eth_mac_v2.pr.m, TX_ABORT) and a collided
// frame left on the wire would then read as a working abort.
::Compcode op_ima_obj_command(::Objid objid, const char* command_name) {
    if (command_name == nullptr) unimplemented("op_ima_obj_command (nil command)");
    if (!kp::op_ima_obj_command(oid(objid), command_name).has_value())
        unimplemented((std::string("op_ima_obj_command (\"") + command_name +
                       "\") on an object whose model declares no such command").c_str());
    return OPC_COMPCODE_SUCCESS;
}
NETLAB_NO_ANALOGUE(::Compcode, op_ima_obj_event_notify, (::Objid, int, double, double, double, double))
// op_ima_obj_state_get / _set: one opaque pointer a model hangs off a topology object. These two
// stood in this list as "no analogue" until 2026-12-22 while kp.cpp implemented both
// (Network::object_state / set_object_state, written for exactly the call sites
// utilities/oms/oms_bgutil.ex.c:736 and :775 that now reach them). The same shape as finding K35;
// finding K52 records it and the other 57 names in this list that the KP layer also implements.
// A failed get answers OPC_NIL, which is what the reference's kernel hands back for an object
// with no state installed and what every one of oms_bgutil's call sites tests for.
::VosT_Address op_ima_obj_state_get(::Objid objid) {
    return kp::op_ima_obj_state_get(oid(objid)).value_or(nullptr);
}
::Compcode op_ima_obj_state_set(::Objid objid, ::VosT_Address state) {
    return ok_fail(kp::op_ima_obj_state_set(oid(objid), state).has_value());
}
NETLAB_NO_ANALOGUE(::Qwhandle, op_dist_qwait_mg1_handle_create,
                  (double, SimT_Qwait_Job_Work_Proc, SimT_Qwait_Long_Interval_Work_Proc, double,
                   int, int))
NETLAB_NO_ANALOGUE(::Apptrackhandle, op_apptrack_create, (const char*, const char*))
NETLAB_NO_ANALOGUE(::Compcode, op_apptrack_destroy, (::Apptrackhandle))
NETLAB_NO_ANALOGUE(void, op_rte_topo_print, (::Topology*))
NETLAB_NO_ANALOGUE(::Topology*, op_rte_topo_from_objids_mask, (const char*, const char*))
NETLAB_NO_ANALOGUE(void, op_sar_buf_print, (::Sbhandle))
/* Vos_Define_Object_Prstate / Vos_Alloc_Object / Vos_Poolmem_Dealloc were aborts here until a
 * generated .pr.c needed them to allocate its state block; src/refport_fsm.cpp defines them. */
NETLAB_NO_ANALOGUE(void*, op_tbl_modulation_get, (const char*))
NETLAB_NO_ANALOGUE(double, op_tbl_pat_gain, (void*, double, double))
// The External System Interface, refused by name (issue #249): no caller and no esys module in the
// studied installation. opnet.h says where the signatures came from; kp:: declares the same seven
// as KpError::Unimplemented, and these do not forward to them because a C caller that ignores a
// failure code would carry on with an invalid Evhandle or an unwritten value.
NETLAB_NO_ANALOGUE(::Esys_Compcode, op_esys_interface_array_get, (::Esys_Interface, void*, int))
NETLAB_NO_ANALOGUE(::Evhandle, op_esys_interface_array_set, (::Esys_Interface, double, void*, int))
NETLAB_NO_ANALOGUE(::Esys_Compcode, op_esys_interface_value_get, (::Esys_Interface, void*, int))
NETLAB_NO_ANALOGUE(::Evhandle, op_esys_interface_value_set, (::Esys_Interface, double, ...))
NETLAB_NO_ANALOGUE(::Esys_Compcode, op_esys_interface_vector_get, (::Esys_Interface, ::SimT_Vvec_Vector, int))
NETLAB_NO_ANALOGUE(::Evhandle, op_esys_interface_vector_set, (::Esys_Interface, double, ::SimT_Vvec_Vector, int))
NETLAB_NO_ANALOGUE(::Esys_Interface, op_intrpt_esys_interface, (void))

// Animation: the reference's own kernel built WITHOUT animation support. op_kp_cover.h:172-226 is
// the `#else /* !defined (SUPPORT_ANIMATION) */` arm of the kernel's cover header, and in it every
// op_anim_* is a macro that does nothing: a viewer or probe is OPC_ANIM_ANVID_NONE (:175-176, :185),
// a macro and every igp drawing OPC_ANIM_ID_NIL (:182, :187-202), and the rest expand to nothing
// (:179-184, :204-224) -- op_anim_ime_gen_pos included, which therefore leaves the two positions
// it is handed UNWRITTEN (:223). Each function below is that macro, as a function so that a call
// through opnet.h's prototype links. Approved 2026-12-23 over refusing them by name: fifteen
// reference sources call these, and Failure Recovery (oms_failrec_support.ex.c:90, :163) was
// blocked by nothing else. Two are not macros there: op_anim_igp_macro_draw and
// op_anim_igp_macro_redraw are the kernel's prim_anim_dummy_vararg_proc_andid / _void
// (anim_prim_prototypes.h:166-170), whose bodies are not in the headers. _void is a no-op by its
// type; _andid's value is NOT KNOWN, and OPC_ANIM_ID_NIL is taken from every other drawing of the
// same arm. Its one caller (frelay/frms_frad_conn_v2.pr.c:717-726) only hands the value back to
// op_anim_igp_macro_redraw (:2337-2363), which ignores it, so no caller can tell. op_sim_anim is
// not this arm's constant OPC_FALSE (:1808-1812) when a run sets its `animation` attribute; these
// answer the same either way, as a kernel without animation would.
::Anvid op_anim_lprobe_anvid(const char*) { return OPC_ANIM_ANVID_NONE; }
int op_anim_macro_create(const char*) { return OPC_ANIM_ID_NIL; }
void op_anim_macro_close(int) {}
void op_anim_ime_nobj_update(int, ...) {}
::Andid op_anim_igp_circle_draw(::Anvid, int, int, int, int) { return OPC_ANIM_ID_NIL; }
void op_anim_igp_drawing_erase(::Anvid, ::Andid, int) {}
::Andid op_anim_igp_line_draw(::Anvid, int, int, int, int, int) { return OPC_ANIM_ID_NIL; }
::Andid op_anim_igp_rect_draw(::Anvid, int, int, int, int, int) { return OPC_ANIM_ID_NIL; }
::Andid op_anim_igp_text_draw(::Anvid, int, int, int, const char*) { return OPC_ANIM_ID_NIL; }
::Andid op_anim_igp_macro_draw(int, ...) { return OPC_ANIM_ID_NIL; }
void op_anim_igp_macro_redraw(int, int, int, ...) {}
void op_anim_ime_gen_pos(::Anvid, double, double, int*, int*) {}
void op_anim_ime_nmod_draw(::Anvid, ::OpT_Anim_Modtype, const char*, const char*, int, int) {}
void op_anim_mgp_text_draw(::Anmid, int, int, int, const char*) {}
void op_anim_mgp_reg_set(int, ...) {}
void op_anim_mme_nobj_pos(::Anmid, int, const char*, int, int, int) {}  // :224, the same arm
void op_anim_mgp_line_draw(::Anmid, int, int, int, int, int) {}         // :208
void op_anim_mgp_setup_end(::Anmid) {}                                 // :217
// The kernel's string-register alias array, which opnet.h's OPC_ANIM_REG_*_STR take addresses in.
// Its contents are the kernel's and are not in the headers; nothing here reads them, as nothing in
// a kernel without animation would: every op_anim_* above ignores the register it is handed.
// ADPC_REGID_COUNT, adp_pub.h:479.
char AdpS_String_Reg_Alias[27] = {};

// Apptrack, segmentation-and-reassembly, antenna pattern: declared in opnet.h from the
// reference's own *_prim_prototypes.h so that reference sources compile. None has an analogue.
NETLAB_NO_ANALOGUE(::OpT_uInt32, op_apptrack_type_register, (::Apptrackhandle, const char*))
NETLAB_NO_ANALOGUE(char*, op_apptrack_type_name_get, (::Apptrackhandle, ::OpT_uInt32))
NETLAB_NO_ANALOGUE(::OpT_uInt32, op_apptrack_instance_create,
                   (::Apptrackhandle, ::Objid, ::OpT_uInt32, const char*))
NETLAB_NO_ANALOGUE(::Compcode, op_apptrack_instance_complete, (::Apptrackhandle, ::OpT_uInt32))
NETLAB_NO_ANALOGUE(::Compcode, op_apptrack_pk_tag, (::Apptrackhandle, ::Packet*, ::OpT_uInt32))
NETLAB_NO_ANALOGUE(::Compcode, op_apptrack_pk_type_info_get,
                   (::Apptrackhandle, ::Packet*, int*, ::OpT_uInt32**))
NETLAB_NO_ANALOGUE(::Compcode, op_apptrack_pk_reception_record, (::Apptrackhandle, ::Packet*))
NETLAB_NO_ANALOGUE(::Compcode, op_apptrack_rx_record, (::Apptrackhandle, ::Packet*))
NETLAB_NO_ANALOGUE(::Compcode, op_apptrack_tx_enqueue_flag, (::Packet*))
NETLAB_NO_ANALOGUE(::Compcode, op_sar_rsgbuf_bits_flush_abs,
                   (::Sbhandle, ::SimT_Sar_Size, ::SimT_Sar_Size))
NETLAB_NO_ANALOGUE(::Compcode, op_sar_rsgbuf_lbl_seg_range_get,
                   (::Sbhandle, ::VosT_Int64, ::SimT_Sar_Size*, ::SimT_Sar_Size*))
NETLAB_NO_ANALOGUE(void, op_sar_rsgbuf_seg_insert,
                   (::Sbhandle, ::Packet*, ::VosT_Int64, ::SimT_Sar_Size))
NETLAB_NO_ANALOGUE(::List*, op_sar_seg_parent_packets_access, (::Packet*))
NETLAB_NO_ANALOGUE(::Compcode, op_radio_antenna_point_info_get, (::Objid, double*, double*))
NETLAB_NO_ANALOGUE(::Pattern_Handle, op_tbl_pattern_get, (::Objid))
#undef NETLAB_NO_ANALOGUE

}  // extern "C"

// How many ICI blocks the C side has created and not destroyed. For tests: the tables keep every
// block reachable, so a leak checker cannot report one that a receiver should have destroyed.
extern "C" std::size_t netlab_refport_live_ici_blocks(void) {
    const std::lock_guard lk(c_owned_ici_mutex());
    return c_owned_icis().size();
}
