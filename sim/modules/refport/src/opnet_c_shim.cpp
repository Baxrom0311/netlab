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

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <memory>
#include <new>
#include <optional>
#include <unordered_set>
#include <string>
#include <tuple>
#include <type_traits>
#include <variant>
#include <vector>

#include "netlab/process/kp.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/refport/unimplemented.hpp"
#include "struct_fields.hpp"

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
// Every object type and meta type the reference's sources name is passed to the KP layer by a
// cast, so the two numberings are one or the cast is wrong. Finding K48 is what happened when
// eleven of these were not checked.
#define NETLAB_SAME_OBJTYPE(c, e) static_assert(static_cast<np::ObjType>(c) == np::ObjType::e)
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_INVALID, Invalid);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_NDFIX, Node);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_PROC, Processor);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_QUEUE, Queue);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_STRM, Stream);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_STATWIRE, Statwire);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_SUBQ, Subqueue);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_GENERIC, Generic);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_NDMOB, NodeMobile);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_NDSAT, NodeSat);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_SUBNET_FIX, SubnetFix);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_SUBNET_MOB, SubnetMobile);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_SUBNET_SAT, SubnetSat);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_LKSIMP, LinkSimplex);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_LKDUP, LinkDuplex);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_LKBUS, LinkBus);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_LKTAP, LinkTap);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_PTTX, PtTx);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_PTRX, PtRx);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_PTTXCH, PtTxCh);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_PTRXCH, PtRxCh);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_RATX, RaTx);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_RARX, RaRx);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_RATXCH, RaTxCh);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_RARXCH, RaRxCh);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_BUTX, BusTx);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_BURX, BusRx);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_BUTXCH, BusTxCh);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_BURXCH, BusRxCh);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_ANT, Antenna);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_COMP, Compound);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_PATH, Path);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_DEMAND_FLOW, DemandFlow);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_DEMAND_CONN, DemandConn);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_WDOMAIN, WDomain);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_CGEN, CGen);
NETLAB_SAME_OBJTYPE(OPC_OBJTYPE_IGEN, IGen);
NETLAB_SAME_OBJTYPE(OPC_OBJMTYPE_SITE, MetaSite);
NETLAB_SAME_OBJTYPE(OPC_OBJMTYPE_NODE, MetaNode);
NETLAB_SAME_OBJTYPE(OPC_OBJMTYPE_LINK, MetaLink);
NETLAB_SAME_OBJTYPE(OPC_OBJMTYPE_MODULE, MetaModule);
NETLAB_SAME_OBJTYPE(OPC_OBJMTYPE_QPS, MetaQps);
NETLAB_SAME_OBJTYPE(OPC_OBJMTYPE_XMIT, MetaXmit);
NETLAB_SAME_OBJTYPE(OPC_OBJMTYPE_RECV, MetaRecv);
NETLAB_SAME_OBJTYPE(OPC_OBJMTYPE_CONN, MetaConn);
NETLAB_SAME_OBJTYPE(OPC_OBJMTYPE_SUBNET, MetaSubnet);
NETLAB_SAME_OBJTYPE(OPC_OBJMTYPE_DEMAND, MetaDemand);
NETLAB_SAME_OBJTYPE(OPC_OBJMTYPE_ALL, MetaAll);
#undef NETLAB_SAME_OBJTYPE
static_assert(OPC_DBL_INFINITY == np::kInfiniteDouble);
static_assert(OPC_DBL_INVALID == np::kDisabledDouble);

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

// Which ICI handles this translation unit allocated. Membership only: nothing iterates it and no
// result depends on a pointer value.
std::mutex& c_owned_ici_mutex() {
    static std::mutex m;
    return m;
}
std::unordered_set<const void*>& c_owned_icis() {
    static std::unordered_set<const void*> s;
    return s;
}
void note_c_owned_ici(const void* p) {
    const std::lock_guard lk(c_owned_ici_mutex());
    c_owned_icis().insert(p);
}
bool forget_c_owned_ici(const void* p) {
    const std::lock_guard lk(c_owned_ici_mutex());
    return c_owned_icis().erase(p) != 0;
}


// One definition, shared with the prg shim; see netlab/refport/unimplemented.hpp.
using netlab::refport::unimplemented;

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
::Compcode op_sim_info_get(int info_value_type, int info_type, void* value_ptr) {
    if (value_ptr == nullptr) return OPC_COMPCODE_FAILURE;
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
::Objid op_id_self(void) { return cid(kp::op_id_self().value_or(np::kInvalidObjId)); }
::Objid op_id_parent(::Objid objid) { return cid(kp::op_id_parent(oid(objid)).value_or(np::kInvalidObjId)); }
int op_id_to_type(::Objid objid) {
    auto r = kp::op_id_to_type(oid(objid));
    return r ? static_cast<int>(*r) : OPC_OBJTYPE_INVALID;
}
::Objid op_id_from_name(::Objid parent_objid, int objtype, const char* name) {
    return cid(kp::op_id_from_name(oid(parent_objid), static_cast<np::ObjType>(objtype), sv(name))
        .value_or(np::kInvalidObjId));
}
::Boolean op_id_check(::Objid objid) { return kp::op_id_check(oid(objid)).value_or(false); }
::Objid op_topo_parent(::Objid objid) { return cid(kp::op_topo_parent(oid(objid)).value_or(np::kInvalidObjId)); }
::Objid op_topo_child(::Objid parent_objid, int objtype, int index) {
    return cid(kp::op_topo_child(oid(parent_objid), static_cast<np::ObjType>(objtype), index).value_or(np::kInvalidObjId));
}
int op_topo_child_count(::Objid parent_objid, int objtype) {
    return kp::op_topo_child_count(oid(parent_objid), static_cast<np::ObjType>(objtype)).value_or(0);
}
::Objid op_topo_assoc(::Objid objid, int assoc, int objtype, int index) {
    return cid(kp::op_topo_assoc(oid(objid), static_cast<np::TopoAssoc>(assoc), static_cast<np::ObjType>(objtype), index)
        .value_or(np::kInvalidObjId));
}
int op_topo_assoc_count(::Objid objid, int assoc, int objtype) {
    return kp::op_topo_assoc_count(oid(objid), static_cast<np::TopoAssoc>(assoc), static_cast<np::ObjType>(objtype))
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
    const auto found = kp::topo_connecting(oid(objid), oid(module_objid), static_cast<np::ObjType>(objtype));
    if (!found || index < 0 || static_cast<std::size_t>(index) >= found->size()) return OPC_OBJID_INVALID;
    return cid((*found)[static_cast<std::size_t>(index)]);
}
int op_topo_connect_count(::Objid objid, ::Objid module_objid, int objtype) {
    const auto found = kp::topo_connecting(oid(objid), oid(module_objid), static_cast<np::ObjType>(objtype));
    return found ? static_cast<int>(found->size()) : 0;
}
::Objid op_topo_object(int objtype, int index) {
    return cid(kp::op_topo_object(static_cast<np::ObjType>(objtype), index).value_or(np::kInvalidObjId));
}
int op_topo_object_count(int objtype) {
    return kp::op_topo_object_count(static_cast<np::ObjType>(objtype)).value_or(0);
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
}  // namespace
::Compcode op_ima_obj_attr_set_dbl(::Objid objid, const char* attr_name, double value) {
    refuse_foreign_write(objid);
    return ok_fail(kp::op_ima_obj_attr_set_dbl(oid(objid), sv(attr_name), value).has_value());
}
::Compcode op_ima_obj_attr_set_int32(::Objid objid, const char* attr_name, OpT_Int32 value) {
    refuse_foreign_write(objid);
    return ok_fail(kp::op_ima_obj_attr_set(oid(objid), sv(attr_name), np::AttrValue{static_cast<std::int64_t>(value)})
                       .has_value());
}
::Compcode op_ima_obj_attr_set_str(::Objid objid, const char* attr_name, const char* value) {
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

// ---- op_intrpt_* ------------------------------------------------------------------------------
int op_intrpt_type(void) {
    auto r = kp::op_intrpt_type();
    return r ? static_cast<int>(*r) : OPC_INTRPT_INVALID;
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
    auto r = kp::op_intrpt_ici_mut();
    if (r) return reinterpret_cast<::Ici*>(*r);
    auto ro = kp::op_intrpt_ici();
    return ro ? reinterpret_cast<::Ici*>(const_cast<npk::Ici*>(*ro)) : nullptr;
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
::Evhandle op_intrpt_schedule_call(double time, int code, OpT_Sched_Call_Proc proc, void* state_ptr) {
    // The end-of-simulation marker is not a time (finding K54). No event exists for it until the
    // run ends, so the handle returned is the invalid one; none of the reference's 52 sites keeps
    // it. A refusal is NOT swallowed: the procedure would silently never run.
    if (time == static_cast<double>(OPC_INTRPT_SCHED_CALL_ENDSIM)) {
        if (!kp::schedule_call_at_endsim(code, [proc, code](void* a) { if (proc) proc(a, code); }, state_ptr))
            unimplemented("op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM outside a running simulation)");
        return out_ev(np::Evhandle{});
    }
    auto r = kp::op_intrpt_schedule_call(time, code,
                                         [proc, code](void* a) { if (proc) proc(a, code); },
                                         state_ptr);
    return r ? out_ev(*r) : out_ev(np::Evhandle{});
}
::Compcode op_intrpt_force_remote(int code, ::Objid module_objid) {
    return ok_fail(kp::op_intrpt_force_remote(code, oid(module_objid)).has_value());
}
::Compcode op_intrpt_disable(int intrpt_type, int index, ::Boolean discard_pending) {
    return ok_fail(
        kp::op_intrpt_disable(static_cast<np::IntrptType>(intrpt_type), index, discard_pending != 0).has_value());
}
::Compcode op_intrpt_enable(int intrpt_type, int index) {
    return ok_fail(kp::op_intrpt_enable(static_cast<np::IntrptType>(intrpt_type), index).has_value());
}
::Compcode op_intrpt_enable_all(void) { return ok_fail(kp::op_intrpt_enable_all().has_value()); }
int op_intrpt_clear_self(void) { return static_cast<int>(kp::op_intrpt_clear_self().value_or(0)); }

// ---- op_ev_* ----------------------------------------------------------------------------------
// op_ev_valid is FALSE for an event that has already executed or been cancelled, and for the one
// executing now. kp::op_ev_valid answers "was this handle ever issued", which stays true for
// ever, and until 2026-12-22 this procedure passed that through. The reference's own source
// settles which it is: utilities/oms/oms_resource_support.ex.c keeps the handle of a CPU's next
// completion and never clears it, and on the next job it runs (:390-394)
//     if (op_ev_valid (next_due_evhandle)) { op_ev_cancel (...); op_prg_mem_free (..._infoptr); }
// where `_infoptr` is the block utilities/oms/oms_simple_cpu.pr.c:426 ALREADY freed when that
// completion executed. Were the handle of an executed event still valid, every server in the
// reference would free that block twice on its second job; here it did, under ASan, the first
// time a job followed a completed one (finding K56). So: issued AND still pending.
::Boolean op_ev_valid(::Evhandle h) {
    const auto e = in_ev(h);
    return kp::op_ev_valid(e) && kp::op_ev_pending(e).value_or(false);
}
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
double op_ev_time(::Evhandle h) { const auto e = in_ev(h); return kp::op_ev_time(e).seconds(); }
int op_ev_code(::Evhandle h) { const auto e = in_ev(h); return kp::op_ev_code(e); }
int op_ev_type(::Evhandle h) { const auto e = in_ev(h); return static_cast<int>(kp::op_ev_type(e)); }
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
    std::unique_ptr<npk::Packet> owned(pk(pkptr));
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
double op_subq_stat(int subq_index, int stat) {
    return kp::op_subq_stat(subq_index, static_cast<np::QStat>(stat)).value_or(OPC_DBL_INVALID);
}
::Boolean op_q_empty(void) { return kp::op_q_empty().value_or(true); }
::Compcode op_q_flush(void) { return ok_fail(kp::op_q_flush().has_value()); }
double op_q_stat(int stat) { return kp::op_q_stat(static_cast<np::QStat>(stat)).value_or(OPC_DBL_INVALID); }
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
    auto r = kp::op_dist_load(sv(name), arg0, arg1);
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
    std::unique_ptr<npk::Packet> owned(pk(pkptr));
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
    std::unique_ptr<npk::Packet> owned(pk(inner));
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
int op_pk_nfd_size(const ::Packet* p, const char* f) {
    if (!p) return OPC_FIELD_SIZE_INVALID;
    auto r = kp::op_pk_nfd_size(*pk(p), sv(f));
    return r ? static_cast<int>(*r) : OPC_FIELD_SIZE_INVALID;
}
int op_pk_nfd_name_to_index(const ::Packet* p, const char* f) {
    if (!p) return OPC_FIELD_INDEX_INVALID;
    auto r = kp::op_pk_nfd_name_to_index(*pk(p), sv(f));
    return r ? static_cast<int>(*r) : OPC_FIELD_INDEX_INVALID;
}
int op_pk_nfd_type(const ::Packet* p, const char* f) {
    if (!p) return OPC_FIELD_TYPE_UNSPEC;
    auto r = kp::op_pk_nfd_type(*pk(p), sv(f));
    if (!r) return OPC_FIELD_TYPE_UNSPEC;
    switch (*r) {
        case npk::FieldKind::UInt:
        case npk::FieldKind::Int: return OPC_FIELD_TYPE_INTEGER;
        case npk::FieldKind::Double: return OPC_FIELD_TYPE_DOUBLE;
        case npk::FieldKind::Packet: return OPC_FIELD_TYPE_PACKET;
        case npk::FieldKind::String:
        case npk::FieldKind::Bytes: return OPC_FIELD_TYPE_STRUCT;
    }
    return OPC_FIELD_TYPE_UNSPEC;
}
int op_pk_name_to_index(const char* format_name, const char* field_name) {
    auto r = kp::op_pk_name_to_index(sv(format_name), sv(field_name));
    return r ? static_cast<int>(*r) : OPC_FIELD_INDEX_INVALID;
}

::Compcode op_pk_fd_set_int32(::Packet* p, int i, OpT_Int32 v, int size_bits) {
    if (!p || i < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_fd_set_int32(*pk(p), static_cast<size_t>(i), v,
                                          static_cast<unsigned>(size_bits < 0 ? 0 : size_bits))
                       .has_value());
}
::Compcode op_pk_fd_set_int64(::Packet* p, int i, OpT_Int64 v, int size_bits) {
    if (!p || i < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_fd_set_int64(*pk(p), static_cast<size_t>(i), v,
                                          static_cast<unsigned>(size_bits < 0 ? 0 : size_bits))
                       .has_value());
}
::Compcode op_pk_fd_set_dbl(::Packet* p, int i, double v, int size_bits) {
    if (!p || i < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_fd_set_dbl(*pk(p), static_cast<size_t>(i), v,
                                        static_cast<unsigned>(size_bits < 0 ? 0 : size_bits))
                       .has_value());
}
::Compcode op_pk_fd_set_objid(::Packet* p, int i, ::Objid v, int size_bits) {
    if (!p || i < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_fd_set_objid(*pk(p), static_cast<size_t>(i), oid(v),
                                          static_cast<unsigned>(size_bits < 0 ? 0 : size_bits))
                       .has_value());
}
::Compcode op_pk_fd_set_pkid(::Packet* p, int i, OpT_Packet_Id v, int size_bits) {
    if (!p || i < 0) return OPC_COMPCODE_FAILURE;
    return ok_fail(kp::op_pk_fd_set_pkid(*pk(p), static_cast<size_t>(i), static_cast<npk::PacketId>(v),
                                         static_cast<unsigned>(size_bits < 0 ? 0 : size_bits))
                       .has_value());
}
::Compcode op_pk_fd_set_pkt(::Packet* p, int i, ::Packet* inner, int size_bits) {
    if (!p || !inner || i < 0) return OPC_COMPCODE_FAILURE;
    std::unique_ptr<npk::Packet> owned(pk(inner));
    return ok_fail(kp::op_pk_fd_set_pkt(*pk(p), static_cast<size_t>(i), std::move(*owned),
                                        static_cast<unsigned>(size_bits < 0 ? 0 : size_bits))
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
int op_pk_fd_size(const ::Packet* p, int i) {
    if (!p || i < 0) return OPC_FIELD_SIZE_INVALID;
    auto r = kp::op_pk_fd_size(*pk(p), static_cast<size_t>(i));
    return r ? static_cast<int>(*r) : OPC_FIELD_SIZE_INVALID;
}
::Compcode op_pk_fd_strip(::Packet* p, int i) {
    return (p && i >= 0) ? ok_fail(kp::op_pk_fd_strip(*pk(p), static_cast<size_t>(i)).has_value())
                         : OPC_COMPCODE_FAILURE;
}

::Compcode op_pk_encap_pk_get(::Packet* p, const char* f, ::Packet** out) {
    if (!p) return OPC_COMPCODE_FAILURE;
    auto r = (f && *f) ? kp::op_pk_nfd_get_pkt(*pk(p), f) : kp::op_pk_encap_pk_get(*pk(p));
    if (!r) return OPC_COMPCODE_FAILURE;
    if (out) *out = cpk(new npk::Packet(std::move(*r)));
    return OPC_COMPCODE_SUCCESS;
}
::Compcode op_pk_encap_pk_access(const ::Packet* p, const char* f, ::Packet** out) {
    if (!p) return OPC_COMPCODE_FAILURE;
    if (f && *f) {
        auto r = kp::op_pk_nfd_access_pkt(*pk(p), f);
        if (!r) return OPC_COMPCODE_FAILURE;
        if (out) *out = cpk(new npk::Packet(std::move(*r)));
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
    return (r && *r) ? reinterpret_cast<::Ici*>(const_cast<npk::Ici*>(*r)) : nullptr;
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
    std::unique_ptr<npk::Packet> owned(pk(pkptr));             \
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
    if (m == nullptr || buf_type < OPC_SAR_BUF_TYPE_SEGMENT || buf_type > OPC_SAR_BUF_TYPE_RESEGMENT) return nullptr;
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
// The buffer takes the segment: tr/tr_mac_op_v2.pr.c:1222 never touches data_pkptr again.
::Compcode op_sar_rsmbuf_seg_insert(::Sbhandle buf, ::Packet* pkptr) {
    if (buf == nullptr || pkptr == nullptr) return OPC_COMPCODE_FAILURE;
    std::unique_ptr<npk::Packet> owned(pk(pkptr));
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
::Ici* op_ici_create(const char* format_name) {
    auto r = kp::op_ici_create(sv(format_name));
    if (!r) return nullptr;
    auto* made = new npk::Ici(std::move(*r));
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
    if (!forget_c_owned_ici(ici(i))) return;
    std::unique_ptr<npk::Ici> owned(ici(i));
    (void) kp::op_ici_destroy(*owned);
}
// The reference's kernel takes the installed ICI by pointer and the RECEIVER destroys it;
// kp::op_ici_install copies the value in instead (Ici is copy-on-write, so it is cheap), which
// leaves the C handle with no owner. It is kept here rather than freed at once, because a model
// may still write through the pointer after installing it -- that is how a command ICI returns a
// status (see netlab/packet/ici.hpp on rec_shared_mut) -- and released at the next install on the
// same thread, which is the first moment nothing can be reading it. thread_local, so no two
// partitions share the slot and the release order cannot depend on the thread count.
::Compcode op_ici_install(::Ici* i) {
    static thread_local std::unique_ptr<npk::Ici> installed;
    const ::Compcode rc = i ? ok_fail(kp::op_ici_install(*ici(i)).has_value())
                            : ok_fail(kp::op_ici_install(std::nullopt).has_value());
    installed.reset(i ? ici(i) : nullptr);
    return rc;
}
::Compcode op_ici_attr_set_int32(::Ici* i, const char* a, OpT_Int32 v) {
    return i ? ok_fail(kp::op_ici_attr_set_int32(*ici(i), sv(a), v).has_value()) : OPC_COMPCODE_FAILURE;
}
::Compcode op_ici_attr_set_int64(::Ici* i, const char* a, OpT_Int64 v) {
    return i ? ok_fail(kp::op_ici_attr_set_int64(*ici(i), sv(a), v).has_value()) : OPC_COMPCODE_FAILURE;
}
::Compcode op_ici_attr_set_dbl(::Ici* i, const char* a, double v) {
    return i ? ok_fail(kp::op_ici_attr_set_dbl(*ici(i), sv(a), v).has_value()) : OPC_COMPCODE_FAILURE;
}
::Compcode op_ici_attr_set_ptr(::Ici* i, const char* a, void* v) {
    return i ? ok_fail(kp::op_ici_attr_set_ptr(*ici(i), sv(a), v).has_value()) : OPC_COMPCODE_FAILURE;
}
::Compcode op_ici_attr_set_str(::Ici* i, const char* a, const char* v) {
    return i ? ok_fail(kp::op_ici_attr_set_str(*ici(i), sv(a), sv(v)).has_value()) : OPC_COMPCODE_FAILURE;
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
    return i ? store(kp::op_ici_attr_get_ptr(*ici(i), sv(a)), out) : OPC_COMPCODE_FAILURE;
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
::Prohandle op_pro_create(const char* model_name, void* parmem) {
    auto r = kp::op_pro_create(sv(model_name), parmem);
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
namespace {
bool wide_value(const npk::Packet& p, const char* field_name, std::uint64_t bits) {
    for (const npk::FieldDef& fd : p.format()->fields())
        if (fd.name == field_name && fd.int64_type) return true;
    return bits > 32 && bits <= 64;
}
}  // namespace
::Compcode op_pk_nfd_set(::Packet* p, const char* field_name, ...) {
    if (!p) return OPC_COMPCODE_FAILURE;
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
                std::unique_ptr<npk::Packet> owned(pk(inner));
                rc = ok_fail(kp::op_pk_nfd_set_pkt(*pk(p), sv(field_name), std::move(*owned)).has_value());
            }
            break;
        }
        case npk::FieldKind::String:
        case npk::FieldKind::Bytes:
            va_end(ap);
            // The struct form: value, copy proc, destroy proc, size. Those procs are what makes a
            // copied packet deep-copy the field, and this product's Packet has no hook for them.
            unimplemented("op_pk_nfd_set (struct form)");
    }
    va_end(ap);
    return rc;
}

::Compcode op_pk_nfd_get(const ::Packet* p, const char* field_name, ...) {
    if (!p) return OPC_COMPCODE_FAILURE;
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
        case npk::FieldKind::String:
        case npk::FieldKind::Bytes:
            va_end(ap);
            unimplemented("op_pk_nfd_get (struct form)");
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
    } else if (bits > 32) {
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
            rc = ok_fail(kp::op_pk_fd_set_int32(*pk(p), i, v, static_cast<unsigned>(bits < 0 ? 0 : bits)).has_value());
            break;
        }
        case OPC_FIELD_TYPE_INTEGER64: {
            const long long v = va_arg(ap, long long);
            const int bits = va_arg(ap, int);
            rc = ok_fail(kp::op_pk_fd_set_int64(*pk(p), i, v, static_cast<unsigned>(bits < 0 ? 0 : bits)).has_value());
            break;
        }
        case OPC_FIELD_TYPE_DOUBLE: {
            const double v = va_arg(ap, double);
            const int bits = va_arg(ap, int);
            rc = ok_fail(kp::op_pk_fd_set_dbl(*pk(p), i, v, static_cast<unsigned>(bits < 0 ? 0 : bits)).has_value());
            break;
        }
        case OPC_FIELD_TYPE_OBJID: {
            const ::Objid v = va_arg(ap, ::Objid);
            const int bits = va_arg(ap, int);
            rc = ok_fail(
                kp::op_pk_fd_set_objid(*pk(p), i, oid(v), static_cast<unsigned>(bits < 0 ? 0 : bits))
                    .has_value());
            break;
        }
        case OPC_FIELD_TYPE_PACKET: {
            auto* inner = va_arg(ap, ::Packet*);
            const int bits = va_arg(ap, int);
            if (inner) {
                std::unique_ptr<npk::Packet> owned(pk(inner));
                rc = ok_fail(kp::op_pk_fd_set_pkt(*pk(p), i, std::move(*owned),
                                                  static_cast<unsigned>(bits < 0 ? 0 : bits)).has_value());
            }
            break;
        }
        default:
            va_end(ap);
            unimplemented("op_pk_fd_set (struct form)");
    }
    va_end(ap);
    return rc;
}

::Compcode op_pk_fd_get(const ::Packet* p, int index, ...) {
    if (!p || index < 0) return OPC_COMPCODE_FAILURE;
    std::va_list ap;
    va_start(ap, index);
    const int field_type = va_arg(ap, int);
    const auto i = static_cast<size_t>(index);
    ::Compcode rc = OPC_COMPCODE_FAILURE;
    switch (field_type) {
        case OPC_FIELD_TYPE_INTEGER: {
            auto r = kp::op_pk_fd_get_int32(*pk(p), i);
            auto* out = va_arg(ap, int*);
            if (r && out) { *out = *r; rc = OPC_COMPCODE_SUCCESS; }
            break;
        }
        case OPC_FIELD_TYPE_INTEGER64: {
            auto r = kp::op_pk_fd_get_int64(*pk(p), i);
            auto* out = va_arg(ap, long long*);
            if (r && out) { *out = *r; rc = OPC_COMPCODE_SUCCESS; }
            break;
        }
        case OPC_FIELD_TYPE_DOUBLE: {
            auto r = kp::op_pk_fd_get_dbl(*pk(p), i);
            auto* out = va_arg(ap, double*);
            if (r && out) { *out = *r; rc = OPC_COMPCODE_SUCCESS; }
            break;
        }
        case OPC_FIELD_TYPE_OBJID: {
            auto r = kp::op_pk_fd_get_objid(*pk(p), i);
            auto* out = va_arg(ap, ::Objid*);
            if (r && out) { *out = cid(*r); rc = OPC_COMPCODE_SUCCESS; }
            break;
        }
        case OPC_FIELD_TYPE_PACKET: {
            auto r = kp::op_pk_fd_get_pkt(*const_cast<npk::Packet*>(pk(p)), i);
            auto** out = va_arg(ap, ::Packet**);
            if (r && out) { *out = cpk(new npk::Packet(std::move(*r))); rc = OPC_COMPCODE_SUCCESS; }
            break;
        }
        default:
            va_end(ap);
            unimplemented("op_pk_fd_get (struct form)");
    }
    va_end(ap);
    return rc;
}

::Compcode op_ici_attr_set(::Ici* i, const char* attr_name, ...) {
    // An ICI attribute carries a DECLARED type and a declared default (finding K1), so reading it
    // back is what says which argument the caller pushed.
    if (!i) return OPC_COMPCODE_FAILURE;
    // A structure attribute FIRST, before the declared type decides: ip_rte_ind_v4 declares
    // `rte_info_fields` as a 64-bit integer handle (ip/formats.cpp), so the integer branch below
    // would match it and would read the caller's IpT_Rte_Ind_Ici_Fields* as an int.
    if (netlab::refport::has_ici_struct(*ici(i), sv(attr_name))) {
        std::va_list sap;
        va_start(sap, attr_name);
        const void* fd = va_arg(sap, const void*);
        va_end(sap);
        return ok_fail(netlab::refport::store_ici_struct(*ici(i), sv(attr_name), fd));
    }
    const auto kind = ici_attr_kind(*ici(i), sv(attr_name));
    if (!kind) return OPC_COMPCODE_FAILURE;
    std::va_list ap;
    va_start(ap, attr_name);
    ::Compcode rc = OPC_COMPCODE_FAILURE;
    if (*kind == npk::FieldKind::Double) {
        rc = ok_fail(kp::op_ici_attr_set_dbl(*ici(i), sv(attr_name), va_arg(ap, double)).has_value());
    } else if (*kind == npk::FieldKind::String) {
        const char* s = va_arg(ap, const char*);
        rc = ok_fail(kp::op_ici_attr_set_str(*ici(i), sv(attr_name), sv(s)).has_value());
    } else if (*kind == npk::FieldKind::UInt || *kind == npk::FieldKind::Int) {
        rc = ok_fail(kp::op_ici_attr_set_int32(*ici(i), sv(attr_name), va_arg(ap, int)).has_value());
    } else {
        va_end(ap);
        unimplemented("op_ici_attr_set (structure attribute)");
    }
    va_end(ap);
    return rc;
}

::Compcode op_ici_attr_get(const ::Ici* i, const char* attr_name, ...) {
    if (!i) return OPC_COMPCODE_FAILURE;
    // As op_ici_attr_set: a structure attribute before the declared type decides.
    if (netlab::refport::has_ici_struct(*ici(i), sv(attr_name))) {
        void* built = netlab::refport::materialise_ici_struct(*ici(i), sv(attr_name));
        std::va_list sap;
        va_start(sap, attr_name);
        auto** sout = va_arg(sap, void**);
        va_end(sap);
        if (built == nullptr || sout == nullptr) return OPC_COMPCODE_FAILURE;
        *sout = built;
        return OPC_COMPCODE_SUCCESS;
    }
    auto current = kp::op_ici_attr_get(*ici(i), sv(attr_name));
    if (!current) return OPC_COMPCODE_FAILURE;
    std::va_list ap;
    va_start(ap, attr_name);
    ::Compcode rc = OPC_COMPCODE_FAILURE;
    if (const auto* d = std::get_if<double>(&*current)) {
        auto* out = va_arg(ap, double*);
        if (out) { *out = *d; rc = OPC_COMPCODE_SUCCESS; }
    } else if (const auto* s = std::get_if<std::string>(&*current)) {
        auto* out = va_arg(ap, char*);
        if (out) { std::memcpy(out, s->c_str(), s->size() + 1); rc = OPC_COMPCODE_SUCCESS; }
    } else if (const auto* v = std::get_if<std::int64_t>(&*current)) {
        auto* out = va_arg(ap, int*);
        if (out) { *out = static_cast<int>(*v); rc = OPC_COMPCODE_SUCCESS; }
    } else if (const auto* u = std::get_if<std::uint64_t>(&*current)) {
        auto* out = va_arg(ap, int*);
        if (out) { *out = static_cast<int>(*u); rc = OPC_COMPCODE_SUCCESS; }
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
    refuse_foreign_write(objid);
    auto current = kp::op_ima_obj_attr_get(oid(objid), sv(attr_name));
    if (!current) return OPC_COMPCODE_FAILURE;
    std::va_list ap;
    va_start(ap, attr_name);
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

// Taken as it stands on sim/tier-components-4 (finding K52), so that the two merge to one body:
// interrupts on a stream port routed to a child process. void in the kernel
// (irpt_prim_prototypes.h:83-87). The process module refuses a handle that is not a live process of
// this module; the reference's kernel has no return value to say so with, so that is an abort here
// rather than a registration that silently did not happen. tr_mac_op_v2 needs it to hand the
// higher layer's stream to its LLC child (ref/src/tr_mac_op_v2.pr.c:447).
void op_intrpt_port_register(int port_type, int port_index, ::Prohandle prohandle) {
    if (port_type != OPC_PORT_TYPE_STRM)
        unimplemented("op_intrpt_port_register (OPC_PORT_TYPE_STAT: the process module routes stream ports only)");
    if (!kp::op_intrpt_port_register(np::PortType::Stream, port_index, in_ph(prohandle)))
        unimplemented("op_intrpt_port_register (refused: not a live process of this module, or a negative index)");
}
NETLAB_NO_ANALOGUE(::Compcode, op_intrpt_port_deregister, (int, int))
NETLAB_NO_ANALOGUE(::Compcode, op_intrpt_type_register, (int, ::Prohandle))
NETLAB_NO_ANALOGUE(void*, op_ev_state, (::Evhandle))
NETLAB_NO_ANALOGUE(::Objid, op_ev_src_id, (::Evhandle))
NETLAB_NO_ANALOGUE(::Ici*, op_ev_ici, (::Evhandle))
NETLAB_NO_ANALOGUE(::Compcode, op_pk_nfd_size_set, (::Packet*, const char*, int))
NETLAB_NO_ANALOGUE(::Compcode, op_pk_nfd_set_ptr, (::Packet*, const char*, void*, void*, void*, unsigned))
NETLAB_NO_ANALOGUE(::Compcode, op_pk_nfd_get_ptr, (const ::Packet*, const char*, void**))
NETLAB_NO_ANALOGUE(::Compcode, op_pk_nfd_access_read_only_ptr, (const ::Packet*, const char*, const void**))
NETLAB_NO_ANALOGUE(::Compcode, op_pk_fd_set_ptr, (::Packet*, int, void*, int, void*, void*, unsigned))
NETLAB_NO_ANALOGUE(::Compcode, op_pk_fd_set_info, (::Packet*, int, void*))
NETLAB_NO_ANALOGUE(::Compcode, op_pk_fd_get_ptr, (const ::Packet*, int, void**))
NETLAB_NO_ANALOGUE(::Compcode, op_pk_fd_access_ptr, (const ::Packet*, int, void**))
NETLAB_NO_ANALOGUE(::Compcode, op_pk_fd_access_read_only_ptr, (const ::Packet*, int, const void**))
NETLAB_NO_ANALOGUE(::Compcode, op_pk_encap_flag_set, (::Packet*, int))
NETLAB_NO_ANALOGUE(::Boolean, op_pk_encap_flag_is_set, (const ::Packet*, int))
NETLAB_NO_ANALOGUE(::Compcode, op_pk_bcast_unique, (::Packet*))
NETLAB_NO_ANALOGUE(int, op_strm_pksize, (int))
NETLAB_NO_ANALOGUE(OpT_uInt64, op_ici_id, (const ::Ici*))
NETLAB_NO_ANALOGUE(::Boolean, op_sim_anim, (void))
NETLAB_NO_ANALOGUE(::Boolean, op_sim_at_end, (void))
NETLAB_NO_ANALOGUE(double, op_sim_base_time_get, (void))
NETLAB_NO_ANALOGUE(::Compcode, op_prg_list_map, (::List*, void*, void*))
NETLAB_NO_ANALOGUE(void, op_prg_log_entry_write_t, (::Log_Handle, double, const char*))
NETLAB_NO_ANALOGUE(void, op_prg_log_entry_write_options, (::Log_Handle, int, const char*, ...))
NETLAB_NO_ANALOGUE(void, op_prg_log_handle_severity_set, (::Log_Handle*, int))
NETLAB_NO_ANALOGUE(void, op_prg_log_handle_destroy, (::Log_Handle))
NETLAB_NO_ANALOGUE(::Compcode, op_prg_odb_command_register,
                  (const char*, const char*, void*, void*, void*, void*, void*, void*))
NETLAB_NO_ANALOGUE(void, op_prg_pmo_dealloc, (void*))
NETLAB_NO_ANALOGUE(void, op_prg_cmo_dealloc, (void*))
NETLAB_NO_ANALOGUE(::List*, op_prg_gdf_read, (const char*))
NETLAB_NO_ANALOGUE(::Compcode, op_prg_insert_sorted, (::List*, void*, OpT_Compare_Proc))
NETLAB_NO_ANALOGUE(void, op_prg_mt_global_lock, (void))
NETLAB_NO_ANALOGUE(void, op_prg_mt_global_unlock, (void))
NETLAB_NO_ANALOGUE(void*, op_prg_mt_mutex_create, (void))
NETLAB_NO_ANALOGUE(void, op_prg_mt_mutex_lock, (void*))
NETLAB_NO_ANALOGUE(void, op_prg_mt_mutex_unlock, (void*))
NETLAB_NO_ANALOGUE(void*, op_prg_random_gen_create, (OpT_Int32))
NETLAB_NO_ANALOGUE(OpT_Int32, op_prg_random_integer_gen, (void*))
NETLAB_NO_ANALOGUE(double, op_prg_random_double_gen, (void*))
NETLAB_NO_ANALOGUE(::List*, op_prg_tfile_name_list_get, (int))
NETLAB_NO_ANALOGUE(::Compcode, op_ima_obj_attr_get_color, (::Objid, int*))
NETLAB_NO_ANALOGUE(::Compcode, op_ima_obj_pos_get,
                  (::Objid, double*, double*, double*, double*, double*, double*))
NETLAB_NO_ANALOGUE(::Compcode, op_ima_obj_pos_notification_register, (::Objid, ::OpT_Int32, int))
NETLAB_NO_ANALOGUE(::Compcode, op_ima_obj_command, (::Objid, const char*))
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
NETLAB_NO_ANALOGUE(void*, op_ima_obj_svar_get, (::Objid, const char*))
NETLAB_NO_ANALOGUE(::Compcode, op_ima_obj_selfdesc_characteristic_get,
                  (::Objid, const char*, int, char*, OpT_Sim_Selfdesc_Characteristic_Type*))
NETLAB_NO_ANALOGUE(void*, op_pro_svar_get, (::Prohandle, const char*))
NETLAB_NO_ANALOGUE(double, op_dist_qwait_est, (double, double, void*, double, ::Qwhandle*))
NETLAB_NO_ANALOGUE(double, op_dist_qwait_estimate,
                  (double, double, void*, double, ::Boolean, double, ::Qwhandle*))
NETLAB_NO_ANALOGUE(::Qwhandle, op_dist_qwait_gg1_handle_create,
                  (double, SimT_Qwait_Job_Work_Proc, SimT_Qwait_Job_Inter_Arrvl_Proc,
                   SimT_Qwait_Long_Interval_Work_Proc, double, int, int))
NETLAB_NO_ANALOGUE(::Qwhandle, op_dist_qwait_mg1_handle_create,
                  (double, SimT_Qwait_Job_Work_Proc, SimT_Qwait_Long_Interval_Work_Proc, double,
                   int, int))
NETLAB_NO_ANALOGUE(void, op_anim_ime_nobj_update, (int, ...))
NETLAB_NO_ANALOGUE(::Compcode, op_subq_priority_set, (int, double))
NETLAB_NO_ANALOGUE(::Compcode, op_subq_sort, (int, OpT_Compare_Proc))
NETLAB_NO_ANALOGUE(void, op_sar_buf_destroy, (::Sbhandle))
NETLAB_NO_ANALOGUE(::Compcode, op_sar_buf_options_set, (::Sbhandle, int, double))
NETLAB_NO_ANALOGUE(OpT_Sar_Size, op_sar_buf_size, (::Sbhandle))
NETLAB_NO_ANALOGUE(::Compcode, op_sar_segbuf_pk_insert, (::Sbhandle, ::Packet*, int))
NETLAB_NO_ANALOGUE(::Packet*, op_sar_srcbuf_seg_remove, (::Sbhandle, int))
NETLAB_NO_ANALOGUE(::Packet*, op_sar_srcbuf_seg_access, (::Sbhandle, int))
NETLAB_NO_ANALOGUE(::Compcode, op_sar_srcbuf_bits_flush, (::Sbhandle, double, double))
NETLAB_NO_ANALOGUE(::Compcode, op_sar_rsmbuf_pk_flush, (::Sbhandle, double))
NETLAB_NO_ANALOGUE(int, op_anim_macro_create, (const char*))
NETLAB_NO_ANALOGUE(::Anvid, op_anim_lprobe_anvid, (const char*))
NETLAB_NO_ANALOGUE(void, op_anim_macro_close, (int))
NETLAB_NO_ANALOGUE(::Apptrackhandle, op_apptrack_create, (const char*, const char*))
NETLAB_NO_ANALOGUE(::Compcode, op_apptrack_destroy, (::Apptrackhandle))
NETLAB_NO_ANALOGUE(::Compcode, op_radio_txch_rxgroup_get, (::Objid, int*, ::Objid**))
NETLAB_NO_ANALOGUE(::Compcode, op_radio_txch_rxgroup_set, (::Objid, int, ::Objid*))
NETLAB_NO_ANALOGUE(void, op_rte_topo_print, (::Topology*))
NETLAB_NO_ANALOGUE(::Topology*, op_rte_topo_from_objids_mask, (const char*, const char*))
NETLAB_NO_ANALOGUE(void, op_sar_buf_print, (::Sbhandle))
/* Vos_Define_Object_Prstate / Vos_Alloc_Object / Vos_Poolmem_Dealloc were aborts here until a
 * generated .pr.c needed them to allocate its state block; src/refport_fsm.cpp defines them. */
NETLAB_NO_ANALOGUE(void*, op_tbl_modulation_get, (const char*))
NETLAB_NO_ANALOGUE(double, op_tbl_pat_gain, (void*, double, double))
NETLAB_NO_ANALOGUE(double, op_td_get_dbl, (const ::Packet*, int))
NETLAB_NO_ANALOGUE(int, op_td_get_int, (const ::Packet*, int))
NETLAB_NO_ANALOGUE(void, op_td_set_dbl, (::Packet*, int, double))
NETLAB_NO_ANALOGUE(void, op_td_set_int, (::Packet*, int, int))

// Animation, apptrack, segmentation-and-reassembly, antenna pattern: declared in opnet.h from the
// reference's own *_prim_prototypes.h so that reference sources compile. None has an analogue.
NETLAB_NO_ANALOGUE(::Andid, op_anim_igp_circle_draw, (::Anvid, int, int, int, int))
NETLAB_NO_ANALOGUE(void, op_anim_igp_drawing_erase, (::Anvid, ::Andid, int))
NETLAB_NO_ANALOGUE(::Andid, op_anim_igp_line_draw, (::Anvid, int, int, int, int, int))
NETLAB_NO_ANALOGUE(::Andid, op_anim_igp_rect_draw, (::Anvid, int, int, int, int, int))
NETLAB_NO_ANALOGUE(::Andid, op_anim_igp_text_draw, (::Anvid, int, int, int, const char*))
NETLAB_NO_ANALOGUE(::Andid, op_anim_igp_macro_draw, (int, ...))
NETLAB_NO_ANALOGUE(void, op_anim_igp_macro_redraw, (int, int, int, ...))
NETLAB_NO_ANALOGUE(void, op_anim_ime_gen_pos, (::Anvid, double, double, int*, int*))
NETLAB_NO_ANALOGUE(void, op_anim_ime_nmod_draw,
                   (::Anvid, ::OpT_Anim_Modtype, const char*, const char*, int, int))
NETLAB_NO_ANALOGUE(void, op_anim_mgp_text_draw, (::Anmid, int, int, int, const char*))
NETLAB_NO_ANALOGUE(void, op_anim_mgp_reg_set, (int, ...))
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
NETLAB_NO_ANALOGUE(::Compcode, op_apptrack_rx_processing_disable, (::Objid))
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
