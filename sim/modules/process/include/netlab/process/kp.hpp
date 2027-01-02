#pragma once
// Kernel Procedure (KP) compatibility layer: the OPNET-style op_* procedure families with the
// same names and observable semantics, implemented from scratch on top of ProcessorModule /
// Network. Every procedure operates on the *current process context*: the process whose
// executive is running on this thread (set by the module handler for the duration of an
// invocation). Outside an invocation they return KpError::NoContext.
//
// Procedures that cannot be implemented yet are declared and return KpError::Unimplemented;
// sim/docs/process-kp-coverage.md (generated from coverage.cpp) lists the status of every name.
//
// Times: SimTime overloads are canonical; `double` overloads take seconds (OPNET style).
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/packet/ici.hpp"
#include "netlab/packet/packet.hpp"
#include "netlab/process/module.hpp"
#include "netlab/process/sar.hpp"
#include "netlab/process/types.hpp"
#include "netlab/rng/generator.hpp"
#include "netlab/rng/pdf_spec.hpp"

namespace netlab::process::kp {

// ---- constants (OPNET vocabulary mapped onto our enums) -------------------------------------
inline constexpr int OPC_STAT_INDEX_NONE = kStatIndexNone;
inline constexpr StatScope OPC_STAT_LOCAL = StatScope::Local;
inline constexpr StatScope OPC_STAT_GLOBAL = StatScope::Global;
inline constexpr std::int32_t OPC_QPOS_HEAD = static_cast<std::int32_t>(QPos::Head);
inline constexpr std::int32_t OPC_QPOS_TAIL = static_cast<std::int32_t>(QPos::Tail);
inline constexpr std::int32_t OPC_QPOS_PRIO = static_cast<std::int32_t>(QPos::Prio);
inline constexpr QIns OPC_QINS_OK = QIns::Ok;
inline constexpr QIns OPC_QINS_FAIL = QIns::Fail;
// Only PKSIZE, BITSIZE and DELAY are evidenced in the studied installation (46/11/12 call
// sites); the names below them are plausible but UNVERIFIED -- neither the kernel's own name
// list nor the model library mentions them, so they may be spelled differently.
inline constexpr QStat OPC_QSTAT_PKSIZE = QStat::PkSize;
inline constexpr QStat OPC_QSTAT_BITSIZE = QStat::BitSize;
inline constexpr QStat OPC_QSTAT_PKSIZE_MAX = QStat::PkSizeMax;
inline constexpr QStat OPC_QSTAT_BITSIZE_MAX = QStat::BitSizeMax;
inline constexpr QStat OPC_QSTAT_PKSIZE_AVG = QStat::PkSizeAvg;
inline constexpr QStat OPC_QSTAT_BITSIZE_AVG = QStat::BitSizeAvg;
inline constexpr QStat OPC_QSTAT_OVERFLOWS = QStat::Overflows;
inline constexpr QStat OPC_QSTAT_UNDERFLOWS = QStat::Underflows;
inline constexpr QStat OPC_QSTAT_DELAY = QStat::Delay;  // verified
inline constexpr QStat OPC_QSTAT_DELAY_MAX = QStat::DelayMax;
inline constexpr QStat OPC_QSTAT_FREE_PKSIZE = QStat::FreePkSize;
inline constexpr QStat OPC_QSTAT_FREE_BITSIZE = QStat::FreeBitSize;
inline constexpr QStat OPC_QSTAT_UTIL = QStat::Util;
inline constexpr IntrptType OPC_INTRPT_BEGSIM = IntrptType::BeginSim;
inline constexpr IntrptType OPC_INTRPT_ENDSIM = IntrptType::EndSim;
inline constexpr IntrptType OPC_INTRPT_STRM = IntrptType::Stream;
inline constexpr IntrptType OPC_INTRPT_SELF = IntrptType::Self;
inline constexpr IntrptType OPC_INTRPT_REMOTE = IntrptType::Remote;
inline constexpr IntrptType OPC_INTRPT_PROCESS = IntrptType::Process;
inline constexpr IntrptType OPC_INTRPT_STAT = IntrptType::Stat;
inline constexpr IntrptType OPC_INTRPT_ACCESS = IntrptType::Access;
inline constexpr IntrptType OPC_INTRPT_FAIL = IntrptType::Fail;
inline constexpr IntrptType OPC_INTRPT_RECOVER = IntrptType::Recover;
inline constexpr IntrptType OPC_INTRPT_REGULAR = IntrptType::Regular;
inline constexpr IntrptType OPC_INTRPT_PROCEDURE = IntrptType::Procedure;
inline constexpr IntrptType OPC_INTRPT_MCAST = IntrptType::Mcast;
inline constexpr IntrptType OPC_INTRPT_INVALID = IntrptType::Invalid;
inline constexpr PortType OPC_PORT_TYPE_STRM = PortType::Stream;
inline constexpr InvokeMode OPC_PROINV_DIRECT = InvokeMode::Direct;
inline constexpr InvokeMode OPC_PROINV_INDIRECT = InvokeMode::Indirect;
inline constexpr InvokeMode OPC_PROINV_ERROR = InvokeMode::Error;
inline constexpr TopoAssoc OPC_TOPO_ASSOC_IN = TopoAssoc::In;
inline constexpr TopoAssoc OPC_TOPO_ASSOC_OUT = TopoAssoc::Out;
inline constexpr TopoAssoc OPC_TOPO_ASSOC_THROUGH = TopoAssoc::Through;
inline constexpr ObjType OPC_OBJTYPE_GENERIC = ObjType::Generic;
inline constexpr ObjType OPC_OBJTYPE_PROC = ObjType::Processor;
inline constexpr ObjType OPC_OBJTYPE_QUEUE = ObjType::Queue;
inline constexpr ObjType OPC_OBJTYPE_STRM = ObjType::Stream;
inline constexpr ObjType OPC_OBJTYPE_STATWIRE = ObjType::Statwire;
inline constexpr ObjType OPC_OBJTYPE_SUBQ = ObjType::Subqueue;
// Node spellings: the model library writes NDFIX (197 call sites), the kernel's own name list
// has NODE_FIX; both mean a fixed node here.
inline constexpr ObjType OPC_OBJTYPE_NDFIX = ObjType::Node;
inline constexpr ObjType OPC_OBJTYPE_NODE_FIX = ObjType::Node;
inline constexpr ObjType OPC_OBJTYPE_NDMOB = ObjType::NodeMobile;
inline constexpr ObjType OPC_OBJTYPE_NODE_MOB = ObjType::NodeMobile;
inline constexpr ObjType OPC_OBJTYPE_NDSAT = ObjType::NodeSat;
inline constexpr ObjType OPC_OBJTYPE_NODE_SAT = ObjType::NodeSat;
inline constexpr ObjType OPC_OBJTYPE_SUBNET_FIX = ObjType::SubnetFix;
inline constexpr ObjType OPC_OBJTYPE_SUBNET_MOB = ObjType::SubnetMobile;
inline constexpr ObjType OPC_OBJTYPE_SUBNET_SAT = ObjType::SubnetSat;
inline constexpr ObjType OPC_OBJTYPE_LKSIMP = ObjType::LinkSimplex;
inline constexpr ObjType OPC_OBJTYPE_LKDUP = ObjType::LinkDuplex;
inline constexpr ObjType OPC_OBJTYPE_LKBUS = ObjType::LinkBus;
inline constexpr ObjType OPC_OBJTYPE_LKTAP = ObjType::LinkTap;
inline constexpr ObjType OPC_OBJTYPE_PTTX = ObjType::PtTx;
inline constexpr ObjType OPC_OBJTYPE_PTRX = ObjType::PtRx;
inline constexpr ObjType OPC_OBJTYPE_PTTXCH = ObjType::PtTxCh;
inline constexpr ObjType OPC_OBJTYPE_PTRXCH = ObjType::PtRxCh;
inline constexpr ObjType OPC_OBJTYPE_RATX = ObjType::RaTx;
inline constexpr ObjType OPC_OBJTYPE_RARX = ObjType::RaRx;
inline constexpr ObjType OPC_OBJTYPE_RATXCH = ObjType::RaTxCh;
inline constexpr ObjType OPC_OBJTYPE_RARXCH = ObjType::RaRxCh;
inline constexpr ObjType OPC_OBJTYPE_BUTX = ObjType::BusTx;
inline constexpr ObjType OPC_OBJTYPE_BURX = ObjType::BusRx;
inline constexpr ObjType OPC_OBJTYPE_BUTXCH = ObjType::BusTxCh;
inline constexpr ObjType OPC_OBJTYPE_BURXCH = ObjType::BusRxCh;
inline constexpr ObjType OPC_OBJTYPE_ANT = ObjType::Antenna;
inline constexpr ObjType OPC_OBJTYPE_COMP = ObjType::Compound;
inline constexpr ObjType OPC_OBJTYPE_PATH = ObjType::Path;
inline constexpr ObjType OPC_OBJTYPE_DEMAND_FLOW = ObjType::DemandFlow;
inline constexpr ObjType OPC_OBJTYPE_DEMAND_CONN = ObjType::DemandConn;
inline constexpr ObjType OPC_OBJTYPE_WDOMAIN = ObjType::WDomain;
inline constexpr ObjType OPC_OBJTYPE_CGEN = ObjType::CGen;
inline constexpr ObjType OPC_OBJTYPE_IGEN = ObjType::IGen;
// Object meta types (kernel_include/p_obj_mtype_const.h:29-39).
inline constexpr ObjType OPC_OBJMTYPE_SITE = ObjType::MetaSite;
inline constexpr ObjType OPC_OBJMTYPE_NODE = ObjType::MetaNode;
inline constexpr ObjType OPC_OBJMTYPE_LINK = ObjType::MetaLink;
inline constexpr ObjType OPC_OBJMTYPE_MODULE = ObjType::MetaModule;
inline constexpr ObjType OPC_OBJMTYPE_QPS = ObjType::MetaQps;
inline constexpr ObjType OPC_OBJMTYPE_XMIT = ObjType::MetaXmit;
inline constexpr ObjType OPC_OBJMTYPE_RECV = ObjType::MetaRecv;
inline constexpr ObjType OPC_OBJMTYPE_CONN = ObjType::MetaConn;
inline constexpr ObjType OPC_OBJMTYPE_SUBNET = ObjType::MetaSubnet;
inline constexpr ObjType OPC_OBJMTYPE_DEMAND = ObjType::MetaDemand;
inline constexpr ObjType OPC_OBJMTYPE_ALL = ObjType::MetaAll;
inline constexpr ObjType OPC_OBJTYPE_INVALID = ObjType::Invalid;
inline constexpr SimErrorKind OPC_SIM_ERROR_ABORT = SimErrorKind::Abort;
inline constexpr SimErrorKind OPC_SIM_ERROR_WARNING = SimErrorKind::Warning;
inline constexpr SimErrorKind OPC_SIM_ERROR_RECOVER = SimErrorKind::Recover;
inline constexpr SimErrorKind OPC_SIM_ERROR_DIAGNOSTIC = SimErrorKind::Diagnostic;
inline constexpr Compcode OPC_COMPCODE_SUCCESS = Compcode::Success;
inline constexpr Compcode OPC_COMPCODE_FAILURE = Compcode::Failure;
inline constexpr ObjId OPC_OBJID_INVALID = kInvalidObjId;
// Doubles: OPNET's sentinels are the exact values +-1e100 (see types.hpp). OPC_DBL_INFINITY is
// the spelling the standard library uses (235 call sites); OPC_INFINITY occurs once, in a
// comment, and is kept only as an alias.
inline constexpr double OPC_DBL_INFINITY = kInfiniteDouble;
// The kernel's three other sentinels are three DIFFERENT numbers (p_kp_const.h:35-38 through
// vos.h's VOSC_NA_DBL_*): until finding K57 all three were -1e100 here, so a model that tested
// for one could not tell it from the others, nor from an attribute that is merely "disabled"
// (kDisabledDouble, which is -1e100 because the shipped attribute files say so and is not a
// kernel constant at all).
// Written as the kernel writes them (vos.h:261-264): 3 * 1.0E100 is not the double 3e100.
inline constexpr double OPC_DBL_NEG_INFINITY = -2.0E100;
inline constexpr double OPC_DBL_INVALID = 3 * 1.0E100;
inline constexpr double OPC_DBL_UNDEF = 2 * 1.0E100;
inline constexpr double OPC_INFINITY = OPC_DBL_INFINITY;  // deprecated spelling
inline constexpr int OPC_LISTPOS_HEAD = -2;  // p_prg_const.h:27; exchanged with TAIL until K57
inline constexpr int OPC_LISTPOS_TAIL = -1;  // p_prg_const.h:26
inline constexpr std::nullptr_t OPC_NIL = nullptr;

// ---- context (our additions) -----------------------------------------------------------------
bool op_kp_in_context();                     // true inside a process invocation on this thread
ProcessorModule* op_kp_module();             // current module or nullptr
Network* op_kp_network();                    // current network or nullptr
KpResult<ProcessorModule*> op_kp_module_of(ObjId module);  // any module of the current network

// ---- op_intrpt_* -----------------------------------------------------------------------------
KpResult<IntrptType> op_intrpt_type();
KpResult<int> op_intrpt_code();
KpResult<int> op_intrpt_strm();    // WrongInterrupt unless Stream/Access
KpResult<int> op_intrpt_stat();    // WrongInterrupt unless Stat
KpResult<double> op_intrpt_stat_value();  // our addition: value carried by a Stat interrupt
KpResult<ObjId> op_intrpt_source();
KpResult<const packet::Ici*> op_intrpt_ici();  // nullptr when none
// The current interrupt's ICI, writable, for the synchronous request/status idiom: a receiver of
// op_intrpt_force_remote (or of a forced send / op_pk_deliver_forced / op_strm_access) writes
// its answer into the very ICI the caller installed, and the caller reads it back when the call
// returns. KpError::NotFound for a scheduled interrupt, whose ICI is only a snapshot, and for an
// interrupt that carries no ICI. Reads of the answer must also go through this pointer: the
// snapshot op_intrpt_ici() returns keeps the values the ICI had when the call started.
KpResult<packet::Ici*> op_intrpt_ici_mut();
KpResult<void*> op_intrpt_state_ptr_get();
KpResult<Evhandle> op_intrpt_schedule_self(SimTime at, int code);
KpResult<Evhandle> op_intrpt_schedule_self(double at_seconds, int code);
KpResult<Evhandle> op_intrpt_schedule_remote(SimTime at, int code, ObjId module);
KpResult<Evhandle> op_intrpt_schedule_remote(double at_seconds, int code, ObjId module);
KpResult<Evhandle> op_intrpt_schedule_process(ProHandle h, SimTime at, int code);
KpResult<Evhandle> op_intrpt_schedule_process(ProHandle h, double at_seconds, int code);
KpResult<Evhandle> op_intrpt_schedule_call(SimTime at, int code, std::function<void(void*)> fn, void* arg);
KpResult<Evhandle> op_intrpt_schedule_call(double at_seconds, int code, std::function<void(void*)> fn, void* arg);
// `op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, code, proc, state)`. The reference
// spells it as a TIME ARGUMENT of -1 (kernel_include/p_irpt_const.h:52); here it is its own
// procedure, so that a time and the marker cannot be mistaken for each other. Not an op_* name
// because the reference has none for it. Network::run_until says what the ordering is and how
// it was measured on the reference.
KpStatus schedule_call_at_endsim(int code, std::function<void(void*)> fn, void* arg);
KpStatus op_intrpt_force_remote(int code, ObjId module);
KpStatus op_intrpt_disable(IntrptType type, int index, bool discard_pending = false);
KpStatus op_intrpt_enable(IntrptType type, int index);
KpStatus op_intrpt_enable_all();
// The priority of a self interrupt of the current module by code; higher runs first among the
// module's events of one instant, after node and module priority (measured, finding K72). Any
// other interrupt type is refused: ProcessorModule::set_intrpt_priority says why.
KpStatus op_intrpt_priority_set(IntrptType type, int code, std::int32_t priority);
// Cancels the pending self interrupts of the current process (every one of the module when the
// handle is invalid); returns how many were cancelled.
KpResult<std::size_t> op_intrpt_clear_self();
// Interrupt routing: an interrupt that names no target process is delivered to the process
// registered for its port (a stream index) or, failing that, for its type, instead of to the root.
// `ip/ip_rte_distrib_cpu.pr.c:322` registers one input stream per member interface;
// `ip/ip_dispatch.pr.c:2755-2756` routes fail and recover to an observer process.
KpStatus op_intrpt_port_register(PortType type, int index, ProHandle p);
KpStatus op_intrpt_port_deregister(PortType type, int index);
KpStatus op_intrpt_type_register(IntrptType type, ProHandle p);

// ---- op_ev_* ---------------------------------------------------------------------------------
bool op_ev_valid(const Evhandle& h);
KpResult<bool> op_ev_pending(const Evhandle& h);
KpStatus op_ev_cancel(const Evhandle& h);
KpStatus op_ev_cancel_if_pending(const Evhandle& h);
KpStatus op_ev_cancel_if_valid(const Evhandle& h);
SimTime op_ev_time(const Evhandle& h);
int op_ev_code(const Evhandle& h);
IntrptType op_ev_type(const Evhandle& h);
std::uint64_t op_ev_id(const Evhandle& h);
bool op_ev_equal(const Evhandle& a, const Evhandle& b);
KpResult<Evhandle> op_ev_current();
// The state pointer and ICI installed here are attached to every interrupt scheduled afterwards
// by this module (until replaced / cleared with nullptr). Returns the pointer that WAS installed,
// as ev_prim_prototypes.h:58 does, because save-and-restore is how the idiom is used: a model
// overrides the module's state for one scheduled interrupt and puts the old one back
// (dhcp/dhcp_client.pr.c:877 with :883, and again at :988 with :991).
KpResult<void*> op_ev_state_install(void* state, void* print_proc = nullptr);
// The three below read the event's OWN record rather than the handle: the envelope the kernel is
// still carrying while the event is pending, and the current interrupt once it has fired (the
// reference's `op_ev_state (op_ev_current ())` idiom). KpError::NotFound for an event that has
// already been delivered or cancelled, and for one handed to another partition, whose record the
// kernel owns.
KpResult<void*> op_ev_state(const Evhandle& h);
KpResult<ObjId> op_ev_src_id(const Evhandle& h);     // module that scheduled it
KpResult<const packet::Ici*> op_ev_ici(const Evhandle& h);  // nullptr when none was installed
KpResult<std::string> op_ev_id_str_get(const Evhandle& h);
std::uint64_t op_ev_count();  // events executed by the kernel so far

// ---- op_pk_* ---------------------------------------------------------------------------------
KpResult<packet::Packet> op_pk_create(std::uint64_t size_bits);
KpResult<packet::Packet> op_pk_create_fmt(std::string_view format);
KpStatus op_pk_destroy(packet::Packet& pk);
KpResult<packet::Packet> op_pk_copy(const packet::Packet& pk);
KpResult<packet::PacketId> op_pk_id(const packet::Packet& pk);
KpResult<packet::PacketId> op_pk_tree_id(const packet::Packet& pk);  // parent id when cloned, else own id
KpResult<std::string> op_pk_id_str_get(const packet::Packet& pk);
KpResult<SimTime> op_pk_creation_time_get(const packet::Packet& pk);
KpResult<ObjId> op_pk_creation_mod_get(const packet::Packet& pk);
KpResult<std::uint64_t> op_pk_total_size_get(const packet::Packet& pk);
KpStatus op_pk_total_size_set(packet::Packet& pk, std::uint64_t bits);
KpResult<std::uint64_t> op_pk_bulk_size_get(const packet::Packet& pk);
KpStatus op_pk_bulk_size_set(packet::Packet& pk, std::uint64_t bits);
KpResult<std::string> op_pk_format(const packet::Packet& pk);  // "" for unformatted
// Registers how one field of a packet format is rendered by op_pk_print; an empty function
// removes the registration. `rip/udp_dgram_sup.ex.c:45` registers one for `udp_dgram_v2`'s
// `fields` pointer so that the structure behind it prints rather than the pointer value.
KpStatus op_pk_format_print_proc_set(std::string_view format, std::string_view field,
                                     Network::FieldPrintProc proc);
KpStatus op_pk_print(const packet::Packet& pk);  // writes a one-line summary to the network log
// named fields
KpStatus op_pk_nfd_set(packet::Packet& pk, std::string_view field, packet::Value v);
KpStatus op_pk_nfd_set_int32(packet::Packet& pk, std::string_view field, std::int32_t v);
KpStatus op_pk_nfd_set_int64(packet::Packet& pk, std::string_view field, std::int64_t v);
KpStatus op_pk_nfd_set_dbl(packet::Packet& pk, std::string_view field, double v);
KpStatus op_pk_nfd_set_objid(packet::Packet& pk, std::string_view field, ObjId v);
KpStatus op_pk_nfd_set_pkt(packet::Packet& pk, std::string_view field, packet::Packet inner);
KpStatus op_pk_nfd_set_ptr(packet::Packet& pk, std::string_view field, void* p);  // stored as uint
KpResult<packet::Value> op_pk_nfd_get(const packet::Packet& pk, std::string_view field);
KpResult<std::int32_t> op_pk_nfd_get_int32(const packet::Packet& pk, std::string_view field);
KpResult<std::int64_t> op_pk_nfd_get_int64(const packet::Packet& pk, std::string_view field);
KpResult<double> op_pk_nfd_get_dbl(const packet::Packet& pk, std::string_view field);
KpResult<ObjId> op_pk_nfd_get_objid(const packet::Packet& pk, std::string_view field);
KpResult<packet::Packet> op_pk_nfd_get_pkt(packet::Packet& pk, std::string_view field);  // removes it
KpResult<void*> op_pk_nfd_get_ptr(const packet::Packet& pk, std::string_view field);
KpResult<packet::Packet> op_pk_nfd_access_pkt(const packet::Packet& pk, std::string_view field);  // copy, stays
KpResult<packet::Value> op_pk_nfd_access(const packet::Packet& pk, std::string_view field);
KpResult<bool> op_pk_nfd_is_set(const packet::Packet& pk, std::string_view field);
KpResult<bool> op_pk_nfd_exists(const packet::Packet& pk, std::string_view field);
KpStatus op_pk_nfd_strip(packet::Packet& pk, std::string_view field);  // resets to the default value
KpResult<std::uint64_t> op_pk_nfd_size(const packet::Packet& pk, std::string_view field);
// The size this packet gives a field its format declares, in bits, from now on: charged whatever
// the field holds, set or got, and copied with the packet (packet::Record::resize_at).
KpStatus op_pk_nfd_size_set(packet::Packet& pk, std::string_view field, unsigned bits);
KpResult<std::size_t> op_pk_nfd_name_to_index(const packet::Packet& pk, std::string_view field);
KpResult<packet::FieldKind> op_pk_nfd_type(const packet::Packet& pk, std::string_view field);
// The kind of field `index` holds: the format's declaration, or a numbered field's own.
KpResult<packet::FieldKind> op_pk_fd_type(const packet::Packet& pk, std::size_t index);
KpResult<void*> op_pk_nfd_access_read_only_ptr(const packet::Packet& pk, std::string_view field);
// Field index of `field` in the registered format `format` (no packet needed).
KpResult<std::size_t> op_pk_name_to_index(std::string_view format, std::string_view field);
// indexed fields. OPNET's untyped op_pk_fd_set/get carry a field-type argument; ours take a
// packet::Value, which is the same information in C++ form (status "adapted"). The typed
// op_pk_fd_*_<type> family below is the one the standard models use.
//
// An index addresses one of two things, and exactly one: a field the packet's format declares, or
// a NUMBERED FIELD outside it. The reference's indexed-field API is a sparse map, not the format's
// array -- `include/ip_dgram_sup.h:35-38` reserves indices 1000, 500 and 501 as "Numbered fields of
// zero length used for special purposes", `include/oms_rr.h:51` pins 500 again for the route
// recorder -- so a setter creates a field at any index, a strip deletes it, and `is_set` reports
// presence. Every setter below therefore has a second form carrying the field's SIZE IN BITS, which
// is the reference's own signature; `0` is its "pseudo-field, no size", a field the packet carries
// and is charged nothing for. For an index the format declares, these setters keep the field's
// size and ignore the argument; op_pk_fd_size_set sets it, as op_pk_nfd_size_set does by name. The
// refport shim's struct form of `op_pk_fd_set` does both, as the reference's does. Finding K7.
KpStatus op_pk_fd_set(packet::Packet& pk, std::size_t index, packet::Value v);
KpStatus op_pk_fd_set(packet::Packet& pk, std::size_t index, packet::Value v, unsigned bits);
KpResult<packet::Value> op_pk_fd_get(const packet::Packet& pk, std::size_t index);
KpResult<std::size_t> op_pk_fd_max_index(const packet::Packet& pk);
KpResult<std::uint64_t> op_pk_fd_size(const packet::Packet& pk, std::size_t index);
// A declared index: what op_pk_nfd_size_set does. A numbered one: its size, as its setter's would.
KpStatus op_pk_fd_size_set(packet::Packet& pk, std::size_t index, unsigned bits);
KpStatus op_pk_fd_strip(packet::Packet& pk, std::size_t index);
KpResult<bool> op_pk_fd_is_set(const packet::Packet& pk, std::size_t index);
KpStatus op_pk_fd_set_int32(packet::Packet& pk, std::size_t index, std::int32_t v);
KpStatus op_pk_fd_set_int32(packet::Packet& pk, std::size_t index, std::int32_t v, unsigned bits);
KpStatus op_pk_fd_set_int64(packet::Packet& pk, std::size_t index, std::int64_t v);
KpStatus op_pk_fd_set_int64(packet::Packet& pk, std::size_t index, std::int64_t v, unsigned bits);
KpStatus op_pk_fd_set_dbl(packet::Packet& pk, std::size_t index, double v);
KpStatus op_pk_fd_set_dbl(packet::Packet& pk, std::size_t index, double v, unsigned bits);
KpStatus op_pk_fd_set_objid(packet::Packet& pk, std::size_t index, ObjId v);
KpStatus op_pk_fd_set_objid(packet::Packet& pk, std::size_t index, ObjId v, unsigned bits);
KpStatus op_pk_fd_set_pkid(packet::Packet& pk, std::size_t index, packet::PacketId v);
KpStatus op_pk_fd_set_pkid(packet::Packet& pk, std::size_t index, packet::PacketId v, unsigned bits);
KpStatus op_pk_fd_set_ptr(packet::Packet& pk, std::size_t index, void* p);   // stored as a uint
KpStatus op_pk_fd_set_ptr(packet::Packet& pk, std::size_t index, void* p, unsigned bits);
KpStatus op_pk_fd_set_info(packet::Packet& pk, std::size_t index, void* p);  // same, OPNET's name
KpStatus op_pk_fd_set_info(packet::Packet& pk, std::size_t index, void* p, unsigned bits);
KpStatus op_pk_fd_set_pkt(packet::Packet& pk, std::size_t index, packet::Packet inner);
KpStatus op_pk_fd_set_pkt(packet::Packet& pk, std::size_t index, packet::Packet inner, unsigned bits);
KpResult<std::int32_t> op_pk_fd_get_int32(const packet::Packet& pk, std::size_t index);
KpResult<std::int64_t> op_pk_fd_get_int64(const packet::Packet& pk, std::size_t index);
KpResult<double> op_pk_fd_get_dbl(const packet::Packet& pk, std::size_t index);
KpResult<ObjId> op_pk_fd_get_objid(const packet::Packet& pk, std::size_t index);
KpResult<packet::PacketId> op_pk_fd_get_pkid(const packet::Packet& pk, std::size_t index);
KpResult<void*> op_pk_fd_get_ptr(const packet::Packet& pk, std::size_t index);
KpResult<packet::Packet> op_pk_fd_get_pkt(packet::Packet& pk, std::size_t index);  // removes it
KpResult<void*> op_pk_fd_access_ptr(const packet::Packet& pk, std::size_t index);
KpResult<void*> op_pk_fd_access_read_only_ptr(const packet::Packet& pk, std::size_t index);
// Structure fields (finding K6): a block the model owns through its copy and deallocation
// procedures, packet::StructRef. Set by name or index -- an index past the format makes the
// numbered field, charged `bits` -- and read three ways, as the reference reads them:
//   access_struct (pk, ..., false)  op_pk_*_access_read_only_ptr: the block, which stays the field's
//   access_struct (pk, ..., true)   op_pk_*_access_ptr: the same, for writing -- a block another
//                                   packet still shares is deep-copied into this one first, so a
//                                   write reaches this packet only, as it does in the reference,
//                                   where every packet holds its own copy
//   get_struct                      op_pk_*_get_ptr: the caller's from now on, and the field is
//                                   stripped; a block other packets share is deep-copied for it
// op_pk_copy deep-copies every structure field (packet::Packet::deep_copy_structs).
KpStatus op_pk_nfd_set_struct(packet::Packet& pk, std::string_view field, packet::StructRef v);
KpStatus op_pk_fd_set_struct(packet::Packet& pk, std::size_t index, packet::StructRef v, unsigned bits);
KpResult<void*> op_pk_nfd_access_struct(packet::Packet& pk, std::string_view field, bool for_write);
KpResult<void*> op_pk_fd_access_struct(packet::Packet& pk, std::size_t index, bool for_write);
KpResult<void*> op_pk_nfd_get_struct(packet::Packet& pk, std::string_view field);
KpResult<void*> op_pk_fd_get_struct(packet::Packet& pk, std::size_t index);
KpStatus op_pk_bcast_unique();  // Unimplemented (bus/radio broadcast marking)
// encapsulation (our names; OPNET encapsulates through a packet-type field)
KpStatus op_pk_encap(packet::Packet& outer, packet::Packet inner);
KpResult<packet::Packet> op_pk_decap(packet::Packet& outer);
KpResult<packet::Packet> op_pk_encap_pk_get(packet::Packet& outer);  // OPNET's spelling of op_pk_decap
KpResult<const packet::Packet*> op_pk_encap_pk_access(const packet::Packet& outer);  // nullptr if none
// Encapsulation flags: a bit index a model raises on a packet to ask a lower layer or a pipeline
// stage for a service. The set is per layer; the test looks THROUGH the encapsulation chain, so a
// packet that encapsulates a flagged packet answers true as well (`include/oms_rr.h:132-135`).
// Indices 0 to 31 (the library's highest is 31, `include/oms_bgutil.h:37`).
KpStatus op_pk_encap_flag_set(packet::Packet& pk, int index);
KpResult<bool> op_pk_encap_flag_is_set(const packet::Packet& pk, int index);
// ICI, priority, stamp
KpStatus op_pk_ici_set(packet::Packet& pk, packet::Ici ici);
KpResult<const packet::Ici*> op_pk_ici_get(const packet::Packet& pk);  // nullptr if none
KpStatus op_pk_priority_set(packet::Packet& pk, double priority);
KpResult<double> op_pk_priority_get(const packet::Packet& pk);
KpStatus op_pk_stamp(packet::Packet& pk);
KpResult<SimTime> op_pk_stamp_time_get(const packet::Packet& pk);
KpResult<ObjId> op_pk_stamp_mod_get(const packet::Packet& pk);
// streams
KpStatus op_pk_send(packet::Packet pk, int outstrm);
KpStatus op_pk_send_delayed(packet::Packet pk, int outstrm, SimTime delay);
KpStatus op_pk_send_delayed(packet::Packet pk, int outstrm, double delay_seconds);
KpStatus op_pk_send_forced(packet::Packet pk, int outstrm);
KpStatus op_pk_send_quiet(packet::Packet pk, int outstrm);
KpStatus op_pk_deliver(packet::Packet pk, ObjId module, int instrm);
KpStatus op_pk_deliver_delayed(packet::Packet pk, ObjId module, int instrm, SimTime delay);
KpStatus op_pk_deliver_forced(packet::Packet pk, ObjId module, int instrm);
KpStatus op_pk_deliver_quiet(packet::Packet pk, ObjId module, int instrm);
KpResult<packet::Packet> op_pk_get(int instrm);
// Time the packet was last taken into a subqueue, and how long ago that was.
KpResult<SimTime> op_q_insert_time(const packet::Packet& pk);
KpResult<SimTime> op_q_wait_time(const packet::Packet& pk);

// ---- op_strm_* -------------------------------------------------------------------------------
KpResult<bool> op_strm_empty(int instrm);
KpStatus op_strm_flush(int instrm);
KpStatus op_strm_access(int instrm);  // access interrupt at the stream's source, nested
KpResult<int> op_strm_max_index_in();   // highest connected input stream index (-1 if none)
KpResult<int> op_strm_max_index_out();

// ---- op_ici_* --------------------------------------------------------------------------------
KpResult<packet::Ici> op_ici_create(std::string_view format);
KpStatus op_ici_destroy(packet::Ici& ici);
KpStatus op_ici_install(std::optional<packet::Ici> ici);  // nullopt uninstalls
// The same, remembering which object of the caller's the installed copy was taken from.
KpStatus ici_install_from(const packet::Ici& ici, const void* origin);
// A write to the caller's object `origin` has happened: if the calling module's installed ICI was
// taken from it, the installed copy is taken again. In the reference an installed ICI is the
// caller's object itself, so what a later interrupt carries is what the object holds when the
// interrupt is SCHEDULED, not what it held when it was installed (finding K75). No effect, and no
// error, outside a process context or when something else is installed.
void ici_refresh_installed(const void* origin, const packet::Ici& now);
// The caller's object is gone: stop comparing against its address.
void ici_forget_origin(const void* origin);
KpStatus op_ici_attr_set(packet::Ici& ici, std::string_view attr, packet::Value v);
KpStatus op_ici_attr_set_int32(packet::Ici& ici, std::string_view attr, std::int32_t v);
KpStatus op_ici_attr_set_int64(packet::Ici& ici, std::string_view attr, std::int64_t v);
KpStatus op_ici_attr_set_dbl(packet::Ici& ici, std::string_view attr, double v);
KpStatus op_ici_attr_set_ptr(packet::Ici& ici, std::string_view attr, void* p);
KpStatus op_ici_attr_set_str(packet::Ici& ici, std::string_view attr, std::string v);
KpResult<packet::Value> op_ici_attr_get(const packet::Ici& ici, std::string_view attr);
KpResult<std::int32_t> op_ici_attr_get_int32(const packet::Ici& ici, std::string_view attr);
KpResult<std::int64_t> op_ici_attr_get_int64(const packet::Ici& ici, std::string_view attr);
KpResult<double> op_ici_attr_get_dbl(const packet::Ici& ici, std::string_view attr);
KpResult<void*> op_ici_attr_get_ptr(const packet::Ici& ici, std::string_view attr);
KpResult<std::string> op_ici_attr_get_str(const packet::Ici& ici, std::string_view attr);
KpResult<bool> op_ici_attr_exists(const packet::Ici& ici, std::string_view attr);
KpResult<std::string> op_ici_format(const packet::Ici& ici);
KpStatus op_ici_print(const packet::Ici& ici);
KpResult<std::uint64_t> op_ici_id(const packet::Ici& ici);  // Unimplemented
// As op_pk_format_print_proc_set, for an ICI format and op_ici_print.
KpStatus op_ici_format_print_proc_set(std::string_view format, std::string_view attr,
                                      Network::FieldPrintProc proc);

// ---- op_stat_* -------------------------------------------------------------------------------
KpResult<Stathandle> op_stat_reg(std::string_view name, int index, StatScope scope);
KpStatus op_stat_write(const Stathandle& h, double v);
KpStatus op_stat_write_t(const Stathandle& h, double v, SimTime t);
KpStatus op_stat_write_t(const Stathandle& h, double v, double t_seconds);
KpStatus op_stat_scalar_write(std::string_view name, double v);
KpStatus op_stat_annotate(const Stathandle& h, std::string_view text);
bool op_stat_valid(const Stathandle& h);
KpResult<double> op_stat_local_read(int instat_index);  // OPC_DBL_INVALID before the first delivery
KpResult<double> op_stat_read(const Stathandle& h);    // last value written to our own statistic
// Registers a statistic against a topology object (an LSP path object, a link) rather than
// against the calling module: the results carry it under that object's hierarchical name. The
// MPLS/RSVP LSP and flow statistics are all of this kind.
KpResult<Stathandle> op_stat_obj_reg(ObjId obj, std::string_view name, int index, StatScope scope);
// The DECLARED dimension of a statistic: how many indices `op_stat_reg` may use for the name, as
// the process model declares it (`FsmDef::statistics`, netlab/process/fsm.hpp). 0 means the
// statistic is undimensioned or that nothing in reach declares it, and 0 is also what the
// dimensioned-statistic layer compares its index against, so 0 admits no dimensioned registration
// at all. The reference writes the answer through an `int*` and returns a status; ours returns the
// number, like every other reading KP here.
//
// `op_stat_dim_size_get` takes the SCOPE and resolves against the calling module's declarations,
// then the network's, then -- for a global statistic -- every module's. `op_stat_obj_dim_size_get`
// takes an OBJECT instead and resolves only local declarations, which is why
// `oms_dim_stat_support.ex.c:139-142` says it "returns a 0 dim size for global statistics" and
// calls that a workaround. Finding U5.
KpResult<int> op_stat_dim_size_get(std::string_view name, StatScope scope);
KpResult<int> op_stat_obj_dim_size_get(std::string_view name, ObjId module_id);
// Gives a registered statistic a display name. The registration name stays the series key, so a
// statistic that has already been written is never orphaned; BGP registers two names with four
// indices each and renames the per-message-type indices (sim/docs/spec-bgp.md 16.1).
KpStatus op_stat_rename(const Stathandle& h, std::string_view display_name);

// ---- op_sim_* --------------------------------------------------------------------------------
KpResult<SimTime> op_sim_time();
KpResult<double> op_sim_time_sec();  // our addition
KpStatus op_sim_end(std::string_view line1, std::string_view line2 = "", std::string_view line3 = "",
                    std::string_view line4 = "");
KpStatus op_sim_message(std::string_view line1, std::string_view line2 = "");
KpStatus op_sim_error(SimErrorKind kind, std::string_view line1, std::string_view line2 = "");
bool op_sim_debug();
// True while the kernel is in the end-of-simulation phase: an endsim interrupt is being
// delivered, or the run has finished and the termination blocks are running.
bool op_sim_at_end();
// What op_sim_info_get can be asked for. OPC_SIM_INFO_OUTPUT_FILE_NAME has 8 call sites in the
// studied installation, every one of them building a report file name; ELAPSED_TIME and
// EXECUTED_EVENTS are asked for by example_networks/parallel_simulations/starburst_end_sim_info.
// Nothing else of the reference's OPC_SIM_INFO_* list is named here.
enum class SimInfo : std::uint8_t { OutputFileName, ElapsedTime, ExecutedEvents };
KpResult<std::string> op_sim_info_get(SimInfo which);
// The numeric kinds. ElapsedTime is the wall-clock time the run has taken, and no run reads the
// wall clock (sim/CONTRACT.md, "Engineering rules": no wall-clock in anything that affects
// results): it is the fixed 0.0. There is deliberately no switch that answers the real clock --
// the value goes to a model, which may write it anywhere or branch on it, so nothing here could
// keep it out of the results. ExecutedEvents is the kernel's count of executed events, the one
// executing included as the reference's is, with one partition; with more, the partitions run concurrently and the count at the moment of the call
// depends on the threads, so it is Unimplemented, as the reference's own parallel kernel does
// not support its event-count procedures (kernel_include/ev_prim_prototypes.h:109-114).
KpResult<double> op_sim_info_get_dbl(SimInfo which);
// The network's base (calendar) time in seconds, from the `base time` simulation attribute.
// Negative means undefined, which is what the reference's callers test for.
double op_sim_base_time_get();
bool op_sim_anim();  // whether this run records animation (`animation` simulation attribute)

// ---- op_prg_* --------------------------------------------------------------------------------
// Generic list of non-owning element pointers (the library's List idiom).
struct List {
    std::vector<void*> items;
};
std::unique_ptr<List> op_prg_list_create();
void op_prg_list_init(List& l);
int op_prg_list_size(const List& l);
KpStatus op_prg_list_insert(List& l, void* elem, int pos);  // OPC_LISTPOS_HEAD/TAIL or index
KpResult<void*> op_prg_list_access(const List& l, int pos);
KpResult<void*> op_prg_list_remove(List& l, int pos);
// Removes every element and frees none -- this List's elements are the caller's. The kernel's
// op_prg_list_free frees them; refport's C op_prg_list_free, which reference code calls, does too
// (finding K20).
void op_prg_list_free(List& l);
KpStatus op_prg_list_insert_sorted(List& l, void* elem, const std::function<int(const void*, const void*)>& cmp);
KpStatus op_prg_list_sort(List& l, const std::function<int(const void*, const void*)>& cmp);  // stable
KpResult<int> op_prg_list_elem_find(const List& l, const void* elem);  // index, NotFound
KpStatus op_prg_list_elems_copy(const List& from, List& to);
// Calls `fn(arg, element)` for every element, in list order, over a snapshot of the list so that
// `fn` may unlink what it is handed (`ip/ip_cmn_rte_table.ex.c:4447` removes a table entry per key).
KpStatus op_prg_list_map(const List& l, const std::function<int(void*, void*)>& fn, void* arg);
void* op_prg_mem_alloc(std::size_t bytes);  // zero-initialised
void* op_prg_mem_realloc(void* p, std::size_t bytes);
void op_prg_mem_free(void* p);
void op_prg_mem_copy(void* dst, const void* src, std::size_t bytes);
void* op_prg_mem_copy_create(const void* src, std::size_t bytes);
std::vector<std::string> op_prg_str_decomp(std::string_view s, std::string_view delims = " \t\r\n");
KpResult<rng::Rng> op_prg_random_gen_create(std::uint64_t seed);  // independent of the process stream
std::int64_t op_prg_random_integer_gen(rng::Rng& r, std::int64_t limit);  // [0, limit)
KpResult<ProcessorModule::LogHandle> op_prg_log_handle_create(int severity, std::string_view category,
                                                              std::string_view subcategory, int max_entries = 0);
KpStatus op_prg_log_entry_write(const ProcessorModule::LogHandle& h, std::string_view text);
// As op_prg_log_entry_write, but stamped at a time of the caller's choosing rather than now
// (`dhcp/dhcp_client.pr.c:1194` logs a solicit that is still in the future).
KpStatus op_prg_log_entry_write_t(const ProcessorModule::LogHandle& h, SimTime at, std::string_view text);
// What op_prg_log_entry_write_options may suppress. Our log entry keeps the time and the event
// outside the line's text, so only NO_NODE changes what is written.
inline constexpr unsigned OPC_LOG_ENTRY_OPTION_NONE = 0u;
// The kernel's bits (p_prg_const.h:52-55); NO_SEVERITY, its 1, has no effect here.
inline constexpr unsigned OPC_LOG_ENTRY_OPTION_NO_EVENT = 4u;
inline constexpr unsigned OPC_LOG_ENTRY_OPTION_NO_TIME = 2u;
inline constexpr unsigned OPC_LOG_ENTRY_OPTION_NO_NODE = 8u;
KpStatus op_prg_log_entry_write_options(const ProcessorModule::LogHandle& h, unsigned options,
                                        std::string_view text);
KpStatus op_prg_log_handle_severity_set(ProcessorModule::LogHandle& h, int severity);
KpStatus op_prg_odb_print_major(std::string_view line1, std::string_view line2 = "", std::string_view line3 = "");
KpStatus op_prg_odb_print_minor(std::string_view line1, std::string_view line2 = "", std::string_view line3 = "");
bool op_prg_odb_ltrace_active(std::string_view label);
bool op_prg_odb_trace_active();
bool op_prg_odb_pktrace_active(const packet::Packet& pk);
void op_prg_odb_bkpt(std::string_view label);
// A debugger command a model offers: `manet/manet_tora_imep.ex.c:616-618` registers "manet_tora",
// whose procedure prints the protocol's state. The reference's interactive debugger is what calls
// it; here Network::run_odb_command does, which is also how a test reaches it. The reference
// passes five description strings and two further nils at every call site; the ones that carry
// information are kept.
KpStatus op_prg_odb_command_register(std::string_view label, std::string_view command, std::string_view help,
                                     std::function<int(std::string_view, void*)> proc, void* state);
// Pooled memory: a named size class defined once and allocated from many times
// (`ospf/ospf_pkt_sup.ex.c:48` defines one of 1000 blocks for its hello-packet field structure).
// A pooled block is freed with op_prg_mem_free, as the reference's is.
struct PmoHandle {
    std::uint32_t id = 0;
    constexpr bool valid() const { return id != 0; }
    constexpr bool operator==(const PmoHandle&) const = default;
};
// Defining the same name again returns the handle already defined, whatever sizes are passed:
// every reference call site guards the definition with a static flag for exactly that reason.
KpResult<PmoHandle> op_prg_pmo_define(std::string_view name, std::size_t block_bytes, std::size_t blocks);
void* op_prg_pmo_alloc(PmoHandle h);  // zero-initialised; nullptr for an invalid handle
// Categorised memory: blocks tagged with the category they were allocated under, so that the
// category can be accounted for. op_prg_cmo_dealloc takes the block, not the handle
// (`servers/server_import.ex.c:156`), so the category travels with the block.
struct CmoHandle {
    std::uint32_t id = 0;
    constexpr bool valid() const { return id != 0; }
    constexpr bool operator==(const CmoHandle&) const = default;
};
KpResult<CmoHandle> op_prg_cmo_define(std::string_view name);
void* op_prg_cmo_alloc(CmoHandle h, std::size_t bytes);  // zero-initialised
void op_prg_cmo_dealloc(void* p);
// How many blocks of a pool or a category are live. Our addition, for the accounting the names
// imply and for the tests.
std::size_t op_prg_pmo_live(PmoHandle h);
std::size_t op_prg_cmo_live(CmoHandle h);
// `prim_prg_gdf_read (const char* file_name)` (kernel `prg_prim_prototypes.h:45`,
// `prg_file_funcs.h:39`), which returns a `PrgT_List*` of `char*` -- ONE STRING PER RECORD LINE.
// The element type is settled by every caller in the reference library: each element is handed
// straight to `op_prg_str_decomp` (eigrp_metric_support.ex.c:199, atm_spvx_conf.pr.c:962) or to
// `oms_string_to_double_unlocalize` (oms_dist_support.ex.c:470), and the list size is the row
// count. What the kernel strips was measured against the one such file the installation ships,
// `models/std/eigrp/eigrp_metric_compute_support.gdf`: it opens with 29 `#` comment lines and
// separates its records with blank lines, and `eigrp_metric_component_table_create` reads field 0
// of every element with `atoi` and divides by it -- so comment and blank lines cannot be in the
// list. Nothing in the whole library tests for '#' itself.
//
// Two deviations, both stated rather than hidden:
//  * the reference resolves `file_name` against the model directory search path (`mod_dirs`; its
//    own failure message says so, oms_dist_support.ex.c:447-450). This form has none and uses the
//    name as given; the form below takes a search path, and the reference's C reaches that one.
//  * a line is kept verbatim, including its trailing tabs and spaces, because that is what the
//    `" ,/\t"` delimiter sets of the callers expect to do the stripping.
// An unreadable file is `NotFound`, which is the reference's OPC_NIL that every caller tests.
KpResult<std::vector<std::string>> op_prg_gdf_read(std::string_view file_name);
// The same read with a search path, standing where the reference's `mod_dirs` stands (2026-12-25).
// A name with a directory part is opened as given and the path is not used. A bare name is looked
// for in each directory of `search_dirs` in order, and the first regular file found is read:
//  * with a suffix (`x.gdf`, `x.csv`), as given;
//  * without one, as `<name>.gdf`, then as `<name>.csv`. The reference passes bare names
//    (ref/src/llm_support.ex.c:484-494 "eth10T_perf_params") whose shipped files are .csv, and
//    its own comment says it parses "the GDF/CSV file" (:481), so both suffixes are its generic
//    data file. Which one it prefers when a directory holds both is NOT measured; .gdf first is
//    this product's choice, made once so the answer never depends on the directory's listing order.
// The result depends on the directories and their contents and on nothing else -- not on thread,
// partition or call order -- so the read is as deterministic as the files are. Not found anywhere
// is `NotFound`, as above.
KpResult<std::vector<std::string>> op_prg_gdf_read(std::string_view file_name,
                                                   const std::vector<std::string>& search_dirs);
KpStatus op_prg_insert_sorted(List& l, void* elem, const std::function<int(const void*, const void*)>& cmp);
// The reference's global lock, taken around the one-time setup of state shared by every copy of a
// model (`ospf/ospf_pkt_sup.ex.c:44-75` defines its pooled memory objects and registers its print
// procedures inside it). Recursive: taking it twice on one thread does not deadlock.
KpStatus op_prg_mt_global_lock();
KpStatus op_prg_mt_global_unlock();
// A mutex a model creates for itself. Recursive as well; destroyed when the last holder of the
// handle drops it.
struct Mutex;
KpResult<std::shared_ptr<Mutex>> op_prg_mt_mutex_create();
KpStatus op_prg_mt_mutex_lock(Mutex& m);
KpStatus op_prg_mt_mutex_unlock(Mutex& m);

// ---- op_ima_* --------------------------------------------------------------------------------
KpResult<AttrValue> op_ima_obj_attr_get(ObjId obj, std::string_view name);
// Whether writing `condition` = `value` on `obj` now agrees with its state at the caller's time
// (Network::condition_at: its timeline, or its starting `condition` without one). Not a reference
// KP: the C shim
// accepts such a write as the reference's Failure Recovery carrying out what was read from its
// schedules before the run, and refuses every other `condition` write on a node or link.
KpResult<bool> condition_write_agrees(ObjId obj, std::int64_t value);
KpStatus op_ima_obj_attr_get(ObjId obj, std::string_view name, int& out);
KpStatus op_ima_obj_attr_get(ObjId obj, std::string_view name, std::int64_t& out);
KpStatus op_ima_obj_attr_get(ObjId obj, std::string_view name, double& out);
KpStatus op_ima_obj_attr_get(ObjId obj, std::string_view name, std::string& out);
KpStatus op_ima_obj_attr_get(ObjId obj, std::string_view name, ObjId& out);
KpStatus op_ima_obj_attr_get(ObjId obj, std::string_view name, bool& out);
KpResult<double> op_ima_obj_attr_get_dbl(ObjId obj, std::string_view name);
KpResult<std::int32_t> op_ima_obj_attr_get_int32(ObjId obj, std::string_view name);
KpResult<std::string> op_ima_obj_attr_get_str(ObjId obj, std::string_view name);
KpResult<ObjId> op_ima_obj_attr_get_objid(ObjId obj, std::string_view name);
KpResult<bool> op_ima_obj_attr_get_toggle(ObjId obj, std::string_view name);
KpStatus op_ima_obj_attr_set(ObjId obj, std::string_view name, AttrValue v);
KpStatus op_ima_obj_attr_set_dbl(ObjId obj, std::string_view name, double v);
KpStatus op_ima_obj_attr_set_str(ObjId obj, std::string_view name, std::string v);
// `failure intrpts` / `recovery intrpts` of the caller's own module, which the reference writes
// as an integer symbol (p_irpt_const.h:70-74) and this product keeps as the mode's name
// (Network::set_fail_mode says when it is refused). Another module's is refused.
KpStatus own_fail_mode_set(ObjId module, bool recovery, FailMode mode);
KpResult<bool> op_ima_obj_attr_exists(ObjId obj, std::string_view name);
KpResult<AttrValue> op_ima_sim_attr_get(std::string_view name);
KpStatus op_ima_sim_attr_get(std::string_view name, int& out);
KpStatus op_ima_sim_attr_get(std::string_view name, double& out);
KpStatus op_ima_sim_attr_get(std::string_view name, std::string& out);
KpResult<std::int32_t> op_ima_sim_attr_get_int32(std::string_view name);
KpResult<std::string> op_ima_sim_attr_get_str(std::string_view name);
KpResult<bool> op_ima_sim_attr_exists(std::string_view name);
KpResult<double> op_ima_sim_attr_get_dbl(std::string_view name);
KpResult<std::string> op_ima_obj_hname_get(ObjId obj);
KpStatus op_ima_obj_attr_get_color();               // Unimplemented (objects carry no colour)
// Where an object is. Our topology keeps positions in the object's own attributes -- `x position`,
// `y position` and `altitude` in metres (sim/docs/netmodel.md 2.3), `latitude` and `longitude` in
// degrees -- and this reads them from the object or, failing that, from the nearest ancestor that
// declares them. There is no geocentric transform: x, y and z are the metre coordinates, which is
// what the reference's callers use them for (`manet/manet_tora.pr.c:1308` measures a distance).
// An attribute that is not declared reads 0.
struct ObjPos {
    double latitude = 0, longitude = 0, altitude = 0;
    double x = 0, y = 0, z = 0;
};
KpResult<ObjPos> op_ima_obj_pos_get(ObjId obj);
KpStatus op_ima_obj_pos_notification_register();    // Unimplemented
// `command` on a transceiver or one of its channels, delivered to the transceiver's process as a
// forced remote interrupt with the code the transceiver's process model declares for it
// (FsmDef::commands). The reference's `abort` on a transmitter channel is the one this tree
// declares. NotFound otherwise.
KpStatus op_ima_obj_command(ObjId obj, std::string_view command);
KpStatus op_ima_obj_event_notify();                 // Unimplemented
// One opaque pointer per topology object, for state a model keeps outside the module that owns the
// object (a transceiver channel's pipeline state, a receiver's). Not owned by the kernel.
KpResult<void*> op_ima_obj_state_get(ObjId obj);
KpStatus op_ima_obj_state_set(ObjId obj, void* state);
// Address of a named state variable of a module's ROOT process. The model decides what it exposes
// (Process::svar); KpError::NotFound when it exposes nothing by that name.
KpResult<void*> op_ima_obj_svar_get(ObjId module, std::string_view name);
// A characteristic of a node's self description ("Vendor", "System Object ID", "machine type"), as
// its node model stores it (Network::set_selfdesc): value and comparator. The name is matched
// exactly. NotFound when the node has no characteristic by that name; Unimplemented for an
// object that is not a node, whose self description (a link's, a demand's) is not carried.
KpResult<SelfdescCharacteristic> op_ima_obj_selfdesc_characteristic_get(ObjId obj, std::string_view characteristic);

// ---- op_id_* / op_topo_* ---------------------------------------------------------------------
KpResult<ObjId> op_id_self();
KpResult<ObjId> op_id_parent(ObjId obj);
KpResult<ObjType> op_id_to_type(ObjId obj);
KpResult<ObjId> op_id_from_name(ObjId parent, ObjType type, std::string_view name);
KpResult<bool> op_id_check(ObjId obj);  // true if the id names an object
KpResult<ObjId> op_topo_parent(ObjId obj);
KpResult<ObjId> op_topo_child(ObjId parent, ObjType type, int index);
KpResult<int> op_topo_child_count(ObjId parent, ObjType type);
// The objects of `type` (a type or a meta type) associated with `obj`: In = arriving, Out =
// leaving, Through = both. Any object -- module, stream, transceiver, link, node.
KpResult<ObjId> op_topo_assoc(ObjId obj, TopoAssoc assoc, ObjType type, int index);
KpResult<int> op_topo_assoc_count(ObjId obj, TopoAssoc assoc, ObjType type);
// Far end of a stream/statwire seen from `module`.
KpResult<ObjId> op_topo_connect(ObjId stream_or_wire, ObjId module);
KpResult<int> op_topo_connect_count(ObjId stream_or_wire);  // always 1 for streams/wires
// The reference's op_topo_connect pair under a name of our own, because the two KPs above took
// the reference's names for a different question (finding K26): the objects matching `type` that
// run from `from` to `to` -- streams between two modules, links between two nodes.
KpResult<std::vector<ObjId>> topo_connecting(ObjId from, ObjId to, ObjType type);
// Whether `obj` lives in the calling module's partition: its nearest node ancestor is a node of
// that partition. An object under no node -- a link, the network -- belongs to no partition and
// answers true; that case is not covered (sim/docs/process.md 8.2). Not a reference procedure:
// it is what the refport shim asks before it lets reference code WRITE an attribute of an object
// it does not own (finding K50).
KpResult<bool> object_in_callers_partition(ObjId obj);
// Whether the calling process may READ an attribute of `obj` (finding K50): always, for an object
// of its own partition; for another partition's, only if nothing has written the object's
// attributes during this run -- and the read is recorded, so that a later write is refused
// instead (Network::note_foreign_read). op_ima_obj_attr_set answers KpError::CrossPartition for
// that later write. Not a reference procedure: the refport shim asks it before every attribute
// read reference code makes.
KpResult<bool> attr_read_allowed(ObjId obj);
// The other side: records a write during the run and answers false when another partition has
// already read the object. op_ima_obj_attr_set asks it itself; the shim asks first to refuse by name.
KpResult<bool> attr_write_allowed(ObjId obj);
// Network::note_shared_state_use for the calling process's partition. Not a reference procedure.
KpResult<bool> shared_state_use_allowed(std::string_view name, bool write);
KpResult<ObjId> op_topo_object(ObjType type, int index);
KpResult<int> op_topo_object_count(ObjType type);

// ---- op_radio_* / op_td_* (finding K110; sim/docs/process.md 8.1b) ---------------------------
// The receiver group of a radio transmitter channel (a RATXCH object), from the medium installed
// on the network (Network::set_radio_service). KpError::NotFound when there is none.
KpResult<std::vector<ObjId>> op_radio_txch_rxgroup_get(ObjId txch);
KpStatus op_radio_txch_rxgroup_set(ObjId txch, const std::vector<ObjId>& rxchs);
// The transmission data attributes a delivered packet carries (packet::Attrs::tda), by the
// reference's OPC_TDA_* index. KpError::NotFound for an attribute the transmission did not set,
// or a packet no transmission delivered.
KpResult<double> op_td_get_dbl(const packet::Packet& pk, int attr);
KpResult<std::int64_t> op_td_get_int(const packet::Packet& pk, int attr);
KpResult<bool> op_td_is_set(const packet::Packet& pk, int attr);
KpStatus op_td_set_dbl(packet::Packet& pk, int attr, double v);
KpStatus op_td_set_int(packet::Packet& pk, int attr, std::int64_t v);
// The highest index a radio's transmission data has (OPC_TDA_RA_MAX_INDEX, p_td_const.h:155).
inline constexpr int kTdaRaMaxIndex = 70;

// ---- op_pro_* --------------------------------------------------------------------------------
KpResult<ProHandle> op_pro_create(std::string_view model, void* parmem);
KpStatus op_pro_invoke(ProHandle h, void* argmem);
KpStatus op_pro_destroy(ProHandle h);
KpStatus op_pro_destroy_options(ProHandle h, int options);  // options ignored
KpResult<ProHandle> op_pro_self();
KpResult<ProId> op_pro_id(ProHandle h);
KpResult<ProHandle> op_pro_parent(ProHandle h);
KpResult<ProHandle> op_pro_root(ProHandle h);  // root process of h's module
bool op_pro_valid(ProHandle h);
bool op_pro_equal(ProHandle a, ProHandle b);
KpResult<ProHandle> op_pro_invoker(ProHandle h, InvokeMode* mode);
KpResult<void*> op_pro_argmem_access();
KpResult<void*> op_pro_parmem_access();
KpStatus op_pro_modmem_install(void* mem);
KpResult<void*> op_pro_modmem_access();
KpResult<ObjId> op_pro_mod_objid(ProHandle h);
KpStatus op_pro_tag_set(ProHandle h, std::string_view tag);
// Address of a named state variable of a process (Process::svar); see op_ima_obj_svar_get.
KpResult<void*> op_pro_svar_get(ProHandle h, std::string_view name);
// Process registry. OPNET has no op_pro_registry_* KP: the registry is the model-support
// library `oms_pr_*` (see the oms namespace below). These four are our own shorthand, kept
// because they read like the rest of the KP layer; they are marked as our addition in the
// coverage table. op_pro_registry_discover searches the whole network.
KpStatus op_pro_registry_register(std::string_view name);  // registers the current process
KpStatus op_pro_registry_attr_set(ProHandle h, std::string_view attr, AttrValue v);
KpResult<AttrValue> op_pro_registry_attr_get(ProHandle h, std::string_view attr);
KpResult<std::vector<ProHandle>> op_pro_registry_discover(
    std::string_view name, const std::vector<std::pair<std::string, AttrValue>>& match);

// ---- op_dist_* -------------------------------------------------------------------------------
// OPNET distribution names with OPNET argument order: constant(v), uniform(min,max),
// uniform_int(min,max), exponential(mean), normal(mean,variance),
// lognormal(mean,variance) -- both OF THE OUTCOME, converted here to the underlying
// normal's parameters the way oms_dist_support.ex.c:1087-1103 does (finding N1) --
// gamma(scale,shape), erlang(scale,shape) -- the attribute string, which the reference's
// own moment helpers contradict and MEASUREMENT confirms against them (finding N8) --
// weibull(shape,scale), pareto(location,shape),
// triangular(min,max), poisson(mean), binomial(n,p), bernoulli(p), geometric(p),
// fast_normal(mean,variance), and since finding N9 chi_square(mean = dof),
// extreme(location,scale), laplace(mean,scale), logistic(mean,scale),
// `power function`(shape,scale) and rayleigh(mean) -- whose argument is the MEAN, not sigma.
// `scripted (filename)` does not arrive here at all: `op_dist_load_from_string` and
// `op_dist_scaled_load_from_string` intercept the name and read the file, as
// `oms_dist_load_from_string:298-310` routes it to `oms_dist_load_from_file`.
// An unrecognised name is NOT an error -- it loads
// `constant (arg0)` with a message, as oms_dist_load does (finding N7).
KpResult<rng::Distribution> op_dist_load(std::string_view name, double a = 0, double b = 0);
KpResult<rng::Distribution> op_dist_load_from_string(std::string_view spec);  // "exponential (1.0)"
// `oms_dist_scaled_load_from_string` (oms_dist_support.ex.c:253-378): the traffic-scaling load.
// It multiplies the FIRST argument by the factor and reloads the distribution; the second
// argument is scaled only for `uniform` and `uniform_int`. It does NOT scale the outcome, and for
// every two-argument form other than those two the two are different things -- finding N5.
KpResult<rng::Distribution> op_dist_scaled_load_from_string(std::string_view spec, double factor);
KpResult<double> op_dist_outcome(const rng::Distribution& d);  // drawn from the process stream
KpResult<double> op_dist_uniform(double limit);      // [0, limit)
KpResult<double> op_dist_exponential(double mean);
void op_dist_unload(rng::Distribution& d);           // no-op
// The qwait estimator. The three callback types, the handle's member order and the status
// values are the reference's own, from the kernel's `p_dist_type.h:31-71`; the procedure
// signatures are from `dist_prim_prototypes.h:44-68`. `prim_dist_qwait_estimate` is the one
// `dist` entry point that takes no OP_SIM_CONTEXT argument, because it reads no simulation
// state: the estimate is a function of its arguments and of the handle's three callbacks. It
// therefore needs no KP context here either, and draws nothing from any rng stream -- the
// reference's own callbacks are where the draws happen (`oms_bgutil_job_interarrival_compute`).
using QwaitJobWorkProc = double (*)(void* state, double start_service_time);
using QwaitJobInterArrvlProc = double (*)(void* state, double est_job_arrival_rate,
                                          double last_job_arrival_time);
using QwaitLongIntervalWorkProc = double (*)(void* state, double start_time, double end_time,
                                             double work_in_q);
enum class QwaitStatus { Invalid = 77777, New = 88888, Used = 99999 };  // p_dist_type.h:52-54
struct Qwhandle {
    double est_start_time = 0;
    double residual_work_in_q = 0;
    double prev_est_end_time = 0;
    QwaitJobWorkProc est_job_work_proc = nullptr;
    QwaitJobInterArrvlProc est_job_inter_arrvl_proc = nullptr;
    QwaitLongIntervalWorkProc long_interval_work_proc = nullptr;
    int long_interval_ia_num = 0;
    int long_interval_single_job_num = 0;
    QwaitStatus status = QwaitStatus::Invalid;
};
KpResult<Qwhandle> op_dist_qwait_gg1_handle_create(double est_start_time,
                                                   QwaitJobWorkProc est_job_work_proc,
                                                   QwaitJobInterArrvlProc est_job_inter_arrvl_proc,
                                                   QwaitLongIntervalWorkProc long_interval_work_proc,
                                                   double pre_existing_work, int long_interval_ia_num,
                                                   int long_interval_single_job_num);
// Returns the ESTIMATION work in the queue at `est_end_time` -- the time a job inserted then would
// wait before starting service -- and advances the handle for the next call.
KpResult<double> op_dist_qwait_estimate(double est_end_time, double est_job_arrival_rate,
                                        void* est_job_work_proc_state, double new_work,
                                        bool outgoing_traffic, double processed_work, Qwhandle& h);
// `op_dist_qwait_est` is OPNET's own name too, not ours: the kernel's `op_kp_cover.h:312-315`
// defines it as `op_dist_qwait_estimate (..., OPC_TRUE, 0.0, handle)`, and `:319` makes
// `op_dist_qwait_mg1_est` an alias of it. This is that macro, with those two defaults.
KpResult<double> op_dist_qwait_est(double est_end_time, double est_job_arrival_rate,
                                   void* est_job_work_proc_state, double new_work, Qwhandle& h);

// ---- op_subq_* / op_q_* ----------------------------------------------------------------------
KpResult<QIns> op_subq_pk_insert(int subq, packet::Packet pk, std::int32_t pos);
KpResult<packet::Packet> op_subq_pk_remove(int subq, std::int32_t pos);
KpResult<const packet::Packet*> op_subq_pk_access(int subq, std::int32_t pos);
KpResult<bool> op_subq_empty(int subq);
KpStatus op_subq_flush(int subq);
KpResult<double> op_subq_stat(int subq, QStat s);
// Rewrites the QPos::Prio priority of an entry already in the subqueue, without moving it.
KpStatus op_subq_priority_set(int subq, std::int32_t pos, double priority);
// Stable reorder of a subqueue by a comparison over its packets.
KpStatus op_subq_sort(int subq, const std::function<int(const packet::Packet&, const packet::Packet&)>& cmp);
KpResult<bool> op_q_empty();
KpStatus op_q_flush();
KpResult<double> op_q_stat(QStat s);  // over all subqueues (sum; max for *_MAX; mean for Delay/Util)

}  // namespace netlab::process::kp

// Model-support library: the process registry the standard models actually use
// (oms_pr_process_discover alone has 442 call sites). Discovery is scoped to one node, which is
// what makes a per-node protocol stack bind to its own processes.
namespace netlab::process::oms {

inline constexpr PrAttrType OMSC_PR_OBJID = PrAttrType::Objid;
inline constexpr PrAttrType OMSC_PR_STRING = PrAttrType::String;
inline constexpr PrAttrType OMSC_PR_NUMBER = PrAttrType::Number;
inline constexpr PrAttrType OMSC_PR_STRINGLIST = PrAttrType::StringList;  // not representable yet
inline constexpr PrAttrType OMSC_PR_PROHANDLE = PrAttrType::Prohandle;
inline constexpr PrAttrType OMSC_PR_POINTER = PrAttrType::Pointer;
inline constexpr PrAttrType OMSC_PR_ADDRESS = PrAttrType::Pointer;  // backward-compatible spelling
inline constexpr PrAttrType OMSC_PR_INT32 = PrAttrType::Int32;
inline constexpr PrAttrType OMSC_PR_INT64 = PrAttrType::Int64;
inline constexpr PrAttrType OMSC_PR_INVALID = PrAttrType::Invalid;

// Publishes `h` under `name` as a process of (node, module). The handle is the registry key.
KpResult<ProHandle> oms_pr_process_register(ObjId node, ObjId module, ProHandle h, std::string_view name);
// Handles registered under `name` on `neighbour` (kInvalidObjId = every node), with every
// (attribute, value) pair; ordered by handle.
KpResult<std::vector<ProHandle>> oms_pr_process_discover(
    ObjId neighbour, std::string_view name, const std::vector<std::pair<std::string, AttrValue>>& match = {});
KpStatus oms_pr_attr_set(ProHandle h, std::string_view attr, AttrValue v);
KpResult<AttrValue> oms_pr_attr_get(ProHandle h, std::string_view attr, PrAttrType type = PrAttrType::Invalid);
// OMSC_PR_POINTER (finding K49): a process publishes the address of something it owns, and another
// process reads it and dereferences it. 48 sets and 68 gets in the 555 reference sources; never a
// discover filter. THE RULE: the caller and the record's node must be in the SAME PARTITION, for a
// set and for a get alike, and otherwise the answer is KpError::CrossPartition. A node's modules
// are always in one partition, so every same-node use is allowed under every partitioning; a
// cross-node use is allowed exactly when the two nodes were placed together, where the kernel
// already runs them one after the other in a fixed order. What is refused is the one case with no
// deterministic answer: two partitions on two threads reading and writing the same memory with
// nothing ordering them. The registry never looks at the address (process.hpp), so no result can
// depend on its value.
KpStatus oms_pr_pointer_set(ProHandle h, std::string_view attr, void* p);
KpResult<void*> oms_pr_pointer_get(ProHandle h, std::string_view attr);
KpStatus oms_pr_print_registry(ObjId node);  // writes one log line per registered process
// The calling process's network's "MAC Addresses" table (MacAddressTable, process.hpp), which
// run_until froze before the first begin-simulation interrupt. Not a reference procedure: the
// reference's models reach their package through oms_aa_address_handle_get, and the refport shim
// answers a native MAC's "auto address handle" from this table (finding W53). NoContext without a
// calling process.
KpResult<const MacAddressTable*> oms_aa_mac_address_table();

}  // namespace netlab::process::oms

namespace netlab::process::kp {

// ---- declared-only families --------------------------------------------------------------------
// ---- op_sar_* (segmentation and reassembly; see sar.hpp for what a segment carries) -----------
// A buffer is owned by the handle: the last holder frees it, and op_sar_buf_destroy empties it and
// marks it dead so that a stale copy of the handle fails instead of resurrecting it.
KpResult<Sbhandle> op_sar_buf_create(SarBufType type, unsigned options = OPC_SAR_BUF_OPT_DEFAULT);
KpStatus op_sar_buf_destroy(const Sbhandle& h);
// Adds options and sets the reassembly flush timeout, in seconds (the reference's own unit here).
KpStatus op_sar_buf_options_set(const Sbhandle& h, unsigned options, double timeout_seconds = 0.0);
KpResult<double> op_sar_buf_size(const Sbhandle& h);  // bits still held
bool op_sar_pk_is_segment(const packet::Packet& pk);
// The bit ranges a segment carries, one per inserted packet it took bits from, in the order it was
// filled (SarBitrange, sar.hpp). InvalidArgument for a packet that is not a segment.
KpResult<std::vector<SarBitrange>> op_sar_seg_bitrange_list_get(const packet::Packet& seg);
// Writes one range to the module's log as one line. The reference's kernel prints it in a layout of
// its own that is not readable; the four numbers are the same four.
KpStatus op_sar_bitrange_print(const SarBitrange& range);
// `id` of 0 means "the packet's own id", which is what every library call site but one passes.
KpStatus op_sar_segbuf_pk_insert(const Sbhandle& h, packet::Packet pk, packet::PacketId id = 0);
KpResult<packet::Packet> op_sar_srcbuf_seg_remove(const Sbhandle& h, std::uint64_t bits);
KpResult<packet::Packet> op_sar_srcbuf_seg_access(const Sbhandle& h, std::uint64_t bits);  // peek
// `(sb_hndl, first_bit, num_bits)`, the kernel's own parameters (sar_prim_prototypes.h:117-118).
// A non-zero first_bit is refused: no call site in the library passes one, and a hole in a
// contiguous source stream has no representation here.
KpStatus op_sar_srcbuf_bits_flush(const Sbhandle& h, std::uint64_t first_bit,
                                  std::uint64_t num_bits);
KpStatus op_sar_rsmbuf_seg_insert(const Sbhandle& h, const packet::Packet& seg);
KpResult<packet::Packet> op_sar_rsmbuf_pk_remove(const Sbhandle& h);
KpResult<std::size_t> op_sar_rsmbuf_pk_count(const Sbhandle& h);
// Drops the incomplete SDUs at least `age_seconds` old; 0 drops every one of them.
KpResult<std::size_t> op_sar_rsmbuf_pk_flush(const Sbhandle& h, double age_seconds);
// Animation: as the reference's kernel built without animation (op_kp_cover.h:172-184), a macro
// is OPC_ANIM_ID_NIL and closing one does nothing. This product has no animation subsystem.
inline constexpr int OPC_ANIM_ID_NIL = -2;
KpResult<int> op_anim_macro_create();
KpStatus op_anim_macro_close();
KpStatus op_apptrack_create();
KpStatus op_apptrack_destroy();
KpStatus op_radio_txch_rxgroup_get();
KpStatus op_radio_txch_rxgroup_set();
KpStatus op_rte_topo_print();
KpStatus op_tbl_modulation_get();
KpStatus op_tbl_pat_gain();
KpStatus op_td_get_dbl();
KpStatus op_td_get_int();

// The External System Interface: REFUSED, by name (issue #249, decided 2026-12-22).
// Seven kernel procedures -- six `op_esys_interface_*` cover macros at the reference's
// sys/include/op_kp_cover.h:332-341 and the interrupt-side accessor `op_intrpt_esys_interface` at
// :652 -- that let a process exchange values with co-simulated software through an `esys` module.
// Nothing in the studied installation calls any of them (0 of the 555 shipped sources) and none of
// its node models holds an esys module (0 of 404), so there is no behaviour here to match and no
// caller to serve. They are declared so that the refusal has a name and a row in the coverage
// table; each returns KpError::Unimplemented and does nothing else. sim/docs/process.md section 13.1 says what
// implementing them would take.
KpStatus op_esys_interface_value_get();
KpStatus op_esys_interface_value_set();
KpStatus op_esys_interface_array_get();
KpStatus op_esys_interface_array_set();
KpStatus op_esys_interface_vector_get();
KpStatus op_esys_interface_vector_set();
KpStatus op_intrpt_esys_interface();

}  // namespace netlab::process::kp
