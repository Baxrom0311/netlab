#pragma once
// Vocabulary of the process-model engine: object ids, interrupt types, handles, errors.
#include <compare>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include "netlab/core/time.hpp"
#include "netlab/kernel/event.hpp"

namespace netlab::process {

// Every topology object (network, node, module, stream, statwire, subqueue, compound attribute
// row) has a dense ObjId assigned in creation order by Network. Processes are addressed by
// ProHandle, not ObjId.
using ObjId = std::uint32_t;
// The reference's value, not a convenient one: `p_objid_const.h:23` is
// `OPC_OBJID_INVALID (-VOS_INT_INFINITY)` and `vos.h:265` is
// `VOSC_NA_INT_INFINITY 0x7FFFFFFF`, so it is -2147483647 -- bit pattern 0x80000001.
//
// It was 0xFFFFFFFF here until 2026-12-20, and that collided: `p_objid_const.h:24` is
// `OPC_OBJID_UNIVERSAL (-1)`, which is ALSO 0xFFFFFFFF in 32 bits, so the two constants were one
// value in this tree. `refport/include/opnet.h` records the same collapse happening one constant
// over, between INVALID and OPC_OBJID_NULL, where it turned
// `case OPC_OBJID_NULL: case OPC_OBJID_INVALID:` (atm/ams_support_v2.ex.c:985-987) into a
// duplicate case value. UNIVERSAL has no occurrence in any of the 555 reference sources, so the
// collision was latent rather than live, and it would have gone live with wildcard statistic
// registration. `opnet_c_shim.cpp` asserts both the match and the separation.
inline constexpr ObjId kInvalidObjId = static_cast<ObjId>(-2147483647);  // 0x80000001

// Object types. Network creates Network, Node, Processor, Queue, Stream, Statwire, Subqueue,
// Generic, and since finding K43 PtTx, PtRx, PtTxCh, PtRxCh, LinkSimplex and LinkDuplex. The rest
// exist so that a ported model can name the topology objects the real kernel knows; nothing
// creates the bus, tap, radio, antenna, subnet, path, demand or wireless-domain types.
//
// The Meta* values are the reference's object META types (`kernel_include/p_obj_mtype_const.h:
// 29-39`, which numbers them straight after the last object type for the same reason they sit at
// the end here): a class of types that op_topo_assoc / op_topo_child accept wherever a type is
// accepted. `matches` below is the membership test. No object ever HAS a meta type.
enum class ObjType : std::uint8_t {
    Invalid = 0,
    Network,  // our addition: the top-level object (the kernel has no OPC_OBJTYPE_NETWORK)
    Node,     // NODE_FIX / NDFIX
    Processor,
    Queue,
    Stream,
    Statwire,
    Subqueue,
    Generic,  // compound attribute / row
    NodeMobile,
    NodeSat,
    SubnetFix,
    SubnetMobile,
    SubnetSat,
    LinkSimplex,
    LinkDuplex,
    LinkBus,
    LinkTap,
    PtTx,
    PtRx,
    PtTxCh,
    PtRxCh,
    RaTx,
    RaRx,
    RaTxCh,
    RaRxCh,
    BusTx,
    BusRx,
    BusTxCh,
    BusRxCh,
    Antenna,
    Compound,
    Path,
    DemandFlow,
    DemandConn,
    WDomain,
    // The reference's two traffic-generator module types. Named so that the numbering a ported
    // model sees is continuous (refport's opnet.h gives them these two values); nothing is one.
    CGen,
    IGen,
    MetaSite,
    MetaNode,
    MetaLink,
    MetaModule,
    MetaQps,
    MetaXmit,
    MetaRecv,
    MetaConn,
    MetaSubnet,
    MetaDemand,
    MetaAll,
};
std::string_view to_string(ObjType t);
// True when an object of type `actual` is what a caller asking for `wanted` means: the same type,
// or a member of the meta type. Module is every node-domain module (processor, queue, transceiver,
// antenna), Qps the two that run a process, Conn a stream or statistic wire.
bool matches(ObjType actual, ObjType wanted);

enum class IntrptType : std::uint8_t {
    Invalid = 0,
    BeginSim,
    EndSim,
    Stream,
    Self,
    Remote,
    Process,
    Stat,
    Access,
    Fail,
    Recover,
    Regular,
    Procedure,
    Mcast,
};
std::string_view to_string(IntrptType t);

// The kind of port an interrupt arrives on (op_intrpt_port_register). Only OPC_PORT_TYPE_STRM is
// evidenced in the studied installation (31 call sites, every one of them a stream index), so
// nothing else of the reference's OPC_PORT_TYPE_* list is named here.
enum class PortType : std::uint8_t { Stream = 0 };

// How a process was entered: a scheduled interrupt (indirect) or op_pro_invoke (direct).
enum class InvokeMode : std::uint8_t { Indirect = 0, Direct = 1, Error = 2 };

enum class KpError {
    Unimplemented,   // declared KP without an implementation yet
    NoContext,       // KP called outside a process invocation
    InvalidArgument,
    InvalidObject,
    InvalidStream,
    EmptyStream,
    InvalidSubqueue,
    QueueFull,
    InvalidHandle,
    InvalidProcess,
    InvalidStat,
    InvalidFormat,
    NotFound,
    TypeMismatch,
    Kernel,          // kernel refused (past time, no link, lookahead...)
    CrossPartition,  // forced/nested delivery needs a shared partition
    WrongInterrupt,  // e.g. op_intrpt_strm on a non-stream interrupt
    SimEnded,        // op_sim_end was called earlier
    FsmError,        // the target FSM reported an error
    Running,         // structural change while the simulation runs
    Duplicate,
    Disabled,        // module disabled after an error
    Reentrant,       // the target process is already executing (nested invocation refused)
};
std::string_view to_string(KpError e);

template <class T>
using KpResult = std::expected<T, KpError>;
using KpStatus = std::expected<void, KpError>;
inline std::unexpected<KpError> kp_fail(KpError e) { return std::unexpected(e); }

// These three words are the identity, and `gen` is load-bearing: it distinguishes a restarted
// process from the one it replaced. The reference's Prohandle instead carries a process-descriptor
// address and an id (p_pro_type.h:22-30), and aliasing its two names over these three is REFUSED --
// the alias compiles and passes the layout assert, and still makes two handles differing only in
// `gen` compare equal. See the note at the Prohandle typedef in refport/include/opnet.h.
struct ProHandle {
    ObjId module = kInvalidObjId;
    std::uint32_t slot = 0;
    std::uint32_t gen = 0;  // 0 == invalid
    constexpr bool valid() const { return gen != 0; }
    constexpr bool operator==(const ProHandle&) const = default;
    constexpr auto operator<=>(const ProHandle&) const = default;
};
using ProId = std::int64_t;  // (module << 20) | slot ; unique in a network
inline constexpr ProId kInvalidProId = -1;

// Handle of a scheduled interrupt. `id` is a per-module counter (deterministic), 0 == invalid.
struct Evhandle {
    kernel::EventHandle handle{};
    SimTime time{};
    int code = 0;
    IntrptType type = IntrptType::Invalid;
    ObjId module = kInvalidObjId;  // module that scheduled it (owns the pending-set entry)
    std::uint64_t id = 0;
    // The event was handed to another partition: the kernel owns it, so op_ev_pending/op_ev_cancel
    // go through the kernel's remote-handle table and obey the cancellation lookahead.
    bool cross_partition = false;
    constexpr bool valid() const { return id != 0; }
    constexpr bool operator==(const Evhandle& o) const { return id == o.id && module == o.module; }
};

struct Stathandle {
    ObjId module = kInvalidObjId;
    std::uint32_t index = 0;
    std::uint32_t gen = 0;  // 0 == invalid
    constexpr bool valid() const { return gen != 0; }
    constexpr bool operator==(const Stathandle&) const = default;
};
enum class StatScope : std::uint8_t { Local, Global };
inline constexpr int kStatIndexNone = -1;
// "Any index", for a lookup that should not filter on the dimension index at all. It must differ
// from `kStatIndexNone`, which is a real index -- the one an undimensioned statistic carries -- so
// a lookup cannot use that to mean both "the undimensioned series" and "every series".
inline constexpr int kAnyStatIndex = -2;

// Queue positions: negative values are symbolic, non-negative values are explicit indices.
// The kernel's numbers (p_q_const.h:73-75). Head and Tail were exchanged here until finding K57;
// the position is an int at every KP, so a model that writes the number sees it.
enum class QPos : std::int32_t { Tail = -1, Head = -2, Prio = -3 };
enum class QIns : std::uint8_t { Ok, Fail };
enum class QStat : std::uint8_t {
    PkSize,
    BitSize,
    PkSizeMax,
    BitSizeMax,
    PkSizeAvg,
    BitSizeAvg,
    Overflows,
    Underflows,
    Delay,
    DelayMax,
    FreePkSize,
    FreeBitSize,
    Util,
    PkInserted,
    PkRemoved,
    BitsInserted,
    BitsRemoved,
};
std::string_view to_string(QStat s);

// `failure intrpts` / `recovery intrpts` module attribute: the inherited default is disabled;
// the standard library also uses "local only" (own node/module only) and "network wide"
// (every failing object of the network).
enum class FailMode : std::uint8_t { Disabled, LocalOnly, NetworkWide };
std::string_view to_string(FailMode m);             // "disabled" / "local only" / "network wide"
std::optional<FailMode> fail_mode_from(std::string_view s);

enum class Compcode : std::uint8_t { Success, Failure };
enum class TopoAssoc : std::uint8_t { In, Out, Through };
enum class IntrptMethod : std::uint8_t { Scheduled, Forced };
// PtTx and PtRx are the reference's point-to-point transmitter and receiver: a distinct object type
// with channel children, which a link attaches to (Network::add_link). Here each still runs a
// process model, because this product's transceiver pipeline is one.
enum class ModuleKind : std::uint8_t { Processor, Queue, PtTx, PtRx };
enum class SimErrorKind : std::uint8_t { Abort, Warning, Recover, Diagnostic };

// OPNET's double sentinels. Verified in the shipped files: the `intrpt interval` attribute's
// "disabled" default is the double -1e100 in 352 of 353 process models, a subqueue's "unlimited"
// `pk capacity` / `bit capacity` default is +1e100, and routing models define their own
// infinity as the literal 1E100. Attribute and statistic values use them instead of the IEEE
// infinities.
inline constexpr double kInfiniteDouble = 1e100;
inline constexpr double kDisabledDouble = -1e100;  // also "no value" / invalid
// An attribute double that means "unlimited" maps onto Subqueue::kInfinite.
std::uint64_t capacity_from_attr(double v);

// Attribute value. ObjId values point at compound attribute objects.
using AttrValue = std::variant<std::int64_t, double, std::string, ObjId>;

struct Sample {
    SimTime time;
    double value;
    constexpr bool operator==(const Sample&) const = default;
};

}  // namespace netlab::process
