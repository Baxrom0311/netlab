#pragma once
// The node-level multicast plumbing: the configuration, the module data every multicast child
// shares, and the root process that plays the multicast part of `ip_dispatch`.
//
// Structure note (a correction to spec 25.1/25.2). In OPNET the five multicast process models
// are children of the single `ip` processor's root process `ip_dispatch`, which also owns the
// forwarding core. Reproducing that inside `sim/modules/ip` would mean rewriting that module's
// root process, which this module is not allowed to do; so the multicast children live under
// their own root process `ip_mcast_dispatch`, which does exactly the work `ip_dispatch` does on
// the multicast path and nothing else:
//
//   * it draws the node's multicast start time and clamps it up to 5 s (spec 3);
//   * it creates the children in the right order with the parent-to-child memory (spec 3);
//   * it registers the well-known groups (spec 4.3);
//   * it turns an application join/leave request into a registration plus an invocation of the
//     IGMP host child (spec 4.4);
//   * it splits an arriving multicast datagram three ways (spec 4.5);
//   * it performs the multicast branch of the forwarding decision for everything a child hands
//     down, including the subnet-broadcast next hop (spec 5.1, 5.2);
//   * it keeps the node's registration list and the four IP multicast statistics (spec 4.2, 5.3).
//
// Its module therefore has one input and one output stream per IP interface, with the stream
// index equal to the interface-table index. Adopting this into `ip_dispatch` later is a matter
// of calling the same functions from there.
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/ip/iface.hpp"
#include "netlab/ip/routing_api.hpp"
#include "netlab/packet/packet.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/process.hpp"
#include "netlab/multicast/formats.hpp"
#include "netlab/multicast/igmp_attrs.hpp"
#include "netlab/multicast/registry.hpp"
#include "netlab/multicast/rp.hpp"
#include "netlab/multicast/types.hpp"

namespace netlab::multicast {

inline constexpr std::string_view kModelDispatch = "ip_mcast_dispatch";
inline constexpr std::string_view kModelIgmpHost = "ip_igmp_host";
inline constexpr std::string_view kModelIgmpRteIntf = "ip_igmp_rte_intf";
inline constexpr std::string_view kModelIgmpRteGrp = "ip_igmp_rte_grp";
inline constexpr std::string_view kModelPimSm = "ip_pim_sm";
inline constexpr std::string_view kModelCustomMrp = "ip_custom_mrp";

// ---- PIM configuration (spec 22.1, 22.2) -----------------------------------------------------
struct PimIfaceRow {
    std::string name;
    PimMode mode = PimMode::Disabled;
    std::int32_t hello_interval_ms = 30000;                       // `Hello Interval`
    std::int32_t hello_holdtime_ms = kAttrDefaultHoldtime;        // -1 Infinite, -2 3.5 x interval
};

struct SptThresholdRow {
    // `PIM-SM Source Threshold` in kbps, or `First Packet` (-1), or `Infinity`.
    double source_threshold_kbps = kSwitchAfterFirstPacket;
    // `PIM-SM Interval` in seconds, or `First Packet` (-1).
    double interval_s = kSwitchAfterFirstPacket;
};

struct PimTimerAttrs {
    std::int32_t join_prune_interval_ms = 60000;                   // 60 s
    std::int32_t join_prune_holdtime_ms = kAttrDefaultHoldtime;    // => 3.5 x 60 = 210 s
    std::int32_t data_timeout_ms = 210000;                         // 210 s, or -1 Infinite
};

struct PimConfig {
    bool status = false;  // `PIM Parameters -> Status`
    PimTimerAttrs timers;
    // Zero rows by default, which means source_threshold = 0 and interval = 1 s (spec 15.4).
    std::vector<SptThresholdRow> spt_thresholds;
    double register_suppression_timeout = 60.0;       // seconds, or kInfiniteHoldtime
    double register_stop_suppression_timeout = 1.0;   // seconds, or kInfiniteHoldtime
    std::vector<StaticRpRow> static_rp;
    AutoRpConfig auto_rp;
    BootstrapConfig bootstrap;
    std::vector<PimIfaceRow> ifaces;
    std::string vendor;  // the node's `Vendor`; exactly "Cisco Systems" forces auto-RP discovery
    bool export_group_to_rp_table = false;  // the module attribute of spec 20.6
};

// ---- the node's unicast routes, when there is no `ip` module to ask (spec 18.5) --------------
struct McastUnicastRoute {
    netaddr::Ipv4Prefix prefix{};
    netaddr::Ipv4Address next_hop{};
    std::int32_t iface = kIfaceUndef;
};

// ---- everything one node is configured with --------------------------------------------------
struct McastSetup {
    std::string node_name = "node";
    ip::IfaceTable ifaces;
    bool gateway = true;  // a router; false is a host node (`gateway_status` in the model)
    bool multicast_routing = false;                              // `IP Multicasting -> Multicast Routing`
    McastProtocol protocol = McastProtocol::AsSpecifiedOnInterface;
    bool host_multicast_mode = false;                             // `IP Host Parameters -> Multicast Mode`
    // One draw from `IP Multicasting -> Start Time` (default `constant (65)`); it is clamped up
    // to 5 s, so a value below 5 is unreachable (spec 3).
    double start_time = kDefaultStartTime;
    IgmpHostAttrs igmp_host;
    IgmpRouterAttrs igmp_router;
    bool igmp_sim_efficiency = true;   // the simulation attribute, default Enabled (spec 9.3)
    PimConfig pim;
    bool pim_sim_efficiency = true;    // the simulation attribute, default Enabled (spec 15.5)
    // `IP Multicasting -> RPF Timers -> RPF Interval Configuration` rows, in milliseconds. Zero
    // rows (the default) disable the periodic RPF update (spec 15.6, 20.2).
    std::vector<std::int32_t> rpf_interval_ms;
    RpSwitches rp_switches;
    std::vector<McastUnicastRoute> routes;
    // Use the `ip` module of the same node as the unicast route source for the RPF lookup. With
    // it off (the default) `routes` above is the only source, which is what the module's own
    // tests use.
    bool use_ip_fib = false;
    // Keep a per-packet trace of what this node sent (`McastNode::sent`) and of the join/prune
    // messages PIM-SM sent (`PimSm::sent_join_prunes`). It is diagnostics for the tests, not a
    // result, and it is unbounded -- a 3-node network at 100 datagrams/s retains ~150k records
    // over an 800 s run -- so a production run leaves it off. The counters are unconditional.
    bool trace_sends = false;
};

// ---- the IP <-> child shared memory (spec 8.1) -----------------------------------------------
// One structure per module, installed as the parent-to-child memory of every multicast child. It
// has exactly one slot, so it MUST be read immediately on invocation: a second invocation
// overwrites it, and the models rely on that.
struct McastPtc {
    process::ProId child_process_id = process::kInvalidProId;
    std::optional<packet::Packet> child_pkptr;
    McastPtcType type = McastPtcType::IgmpMessage;
    netaddr::Ipv4Address ip_grp_addr{};
    std::int32_t major_port = kIfaceUndef;
    std::int32_t minor_port = 0;
    std::int32_t application_port = kNoPort;
};

class McastNode;

// ---- a datagram a child handed down, waiting for its procedure interrupt (spec 8.2) ----------
// The holder is owned by the NODE, in a slab of reusable slots. Ownership used to live only in a
// raw pointer carried by the pending event, so an event that was discarded instead of delivered
// -- at the end of a simulation, above all -- leaked the holder and the packet inside it. The
// slab is a `std::deque`, which never invalidates a pointer to a slot, and a slot is reused, so
// handing a datagram down costs no allocation.
struct DeferredSend {
    McastNode* node = nullptr;
    process::ProId sender = process::kInvalidProId;
    packet::Packet dgram;
    std::int32_t iface = kIfaceUndef;
    std::int32_t minor = 0;
    std::size_t slot = 0;  // this holder's index in the node's slab, for returning it
};

// ---- failure / recovery (spec 20.1) ----------------------------------------------------------
enum class FailRecKind : std::uint8_t { LinkFail, LinkRecover, NodeFail, NodeRecover };
struct FailRecEvent {
    FailRecKind kind = FailRecKind::NodeFail;
    std::int32_t iface = kIfaceUndef;
};
// Posts the event the observer would deliver, as a remote interrupt the root forwards to PIM-SM.
process::KpStatus post_fail_rec(process::Network& net, process::ObjId module, FailRecEvent ev, SimTime at);
int fail_rec_code(FailRecEvent ev);
std::optional<FailRecEvent> fail_rec_of_code(int code);

// ---- IGMP router -> PIM-SM: the membership notification (spec 8.3) ---------------------------
// OPNET allocates this from a pooled memory and leaks it on every notification, and the pool is
// defined with the wrong element size; ours is an owned value type passed as the argument memory
// of a synchronous invocation, so nothing is allocated at all (deviation 26.4e).
struct PimNotify {
    MemberChange type = MemberChange::Plus;
    netaddr::Ipv4Address grp_addr{};
    // The interface, or the marker kLocalGroupIface meaning "statically configured, not learned
    // from a report".
    std::int32_t intf_num = kIfaceUndef;
};

// The argument memory of an `ip_pim_sm` invocation. OPNET distinguishes the two payloads by the
// process's state (the start time at INIT, a notification afterwards); the tag makes that
// explicit and type-safe without changing the behaviour.
struct PimArg {
    enum class Kind : std::uint8_t { Start, Notify, Observer };
    Kind kind = Kind::Start;
    double start_time = kMinStartTime;
    PimNotify notify{};
    FailRecEvent observer{};
};

// Invokes the node's PIM-SM process with an observer payload (spec 20.1).
void pim_fail_rec_invoke(McastNode& node, FailRecEvent ev);

// ---- datagram builders usable from inside a process invocation -------------------------------
// The IP datagram that carries an IGMP message (spec 6.2): TTL 1, protocol IGMP, 64-bit payload.
std::optional<packet::Packet> build_igmp_dgram(const IgmpMsg& m, netaddr::Ipv4Address dest);
// The IP datagram that carries a PIM control message (spec 19.9). `bits` is the size the sender
// computed for the control message.
std::optional<packet::Packet> build_pim_dgram(packet::Packet pim_pk, std::uint64_t bits,
                                              netaddr::Ipv4Address dest, std::int32_t ttl, std::uint32_t tos);

// ---- the four IP multicast statistics (spec 5.3, 23.5) ---------------------------------------
namespace stat_name {
inline constexpr std::string_view ip_mcast_sent = "IP.Multicast Traffic Sent (packets/sec)";
inline constexpr std::string_view ip_mcast_received = "IP.Multicast Traffic Received (packets/sec)";
inline constexpr std::string_view ip_mcast_dropped_pkts = "IP.Multicast Traffic Dropped (packets/sec)";
inline constexpr std::string_view ip_mcast_dropped_bits = "IP.Multicast Traffic Dropped (bits/sec)";

inline constexpr std::string_view igmp_host_sent_bits = "IGMP Host.IGMP Traffic Sent (bits/sec)";
inline constexpr std::string_view igmp_host_sent_pkts = "IGMP Host.IGMP Traffic Sent (packets/sec)";
inline constexpr std::string_view igmp_host_rcvd_bits = "IGMP Host.IGMP Traffic Received (bits/sec)";
inline constexpr std::string_view igmp_host_rcvd_pkts = "IGMP Host.IGMP Traffic Received (packets/sec)";
inline constexpr std::string_view igmp_rte_sent_bits = "IGMP Router.IGMP Traffic Sent (bits/sec)";
inline constexpr std::string_view igmp_rte_sent_pkts = "IGMP Router.IGMP Traffic Sent (packets/sec)";
inline constexpr std::string_view igmp_rte_rcvd_bits = "IGMP Router.IGMP Traffic Received (bits/sec)";
inline constexpr std::string_view igmp_rte_rcvd_pkts = "IGMP Router.IGMP Traffic Received (packets/sec)";

inline constexpr std::string_view pim_ctrl_sent_bits = "PIM-SM.PIM-SM Control Traffic Sent (bits/sec)";
inline constexpr std::string_view pim_ctrl_sent_pkts = "PIM-SM.PIM-SM Control Traffic Sent (packets/sec)";
inline constexpr std::string_view pim_ctrl_rcvd_bits = "PIM-SM.PIM-SM Control Traffic Received (bits/sec)";
inline constexpr std::string_view pim_ctrl_rcvd_pkts = "PIM-SM.PIM-SM Control Traffic Received (packets/sec)";
inline constexpr std::string_view pim_reg_sent_bits = "PIM-SM.PIM-SM Register Messages Sent (bits/sec)";
inline constexpr std::string_view pim_reg_sent_pkts = "PIM-SM.PIM-SM Register Messages Sent (packets/sec)";
inline constexpr std::string_view pim_reg_rcvd_bits = "PIM-SM.PIM-SM Register Messages Received (bits/sec)";
inline constexpr std::string_view pim_reg_rcvd_pkts = "PIM-SM.PIM-SM Register Messages Received (packets/sec)";

inline constexpr std::string_view intf_mcast_rcvd_pkts = "IP Interface.Multicast Traffic Received (packets/sec)";
inline constexpr std::string_view intf_mcast_rcvd_bits = "IP Interface.Multicast Traffic Received (bits/sec)";
inline constexpr std::string_view intf_mcast_sent_pkts = "IP Interface.Multicast Traffic Sent (packets/sec)";
inline constexpr std::string_view intf_mcast_sent_bits = "IP Interface.Multicast Traffic Sent (bits/sec)";

inline constexpr std::string_view pim_router_convg_duration = "PIM-SM.Router Convergence Duration";
inline constexpr std::string_view pim_router_convg_activity = "PIM-SM.Router Convergence Activity";
inline constexpr std::string_view pim_network_convg_duration = "PIM-SM.Network Convergence Duration (sec)";
inline constexpr std::string_view pim_network_convg_activity = "PIM-SM.Network Convergence Activity";
}  // namespace stat_name

// A statistic written as "the value, then 0 at the same simulated time", which is what makes a
// bucket-average collector produce a rate (spec 13.1).
void write_rate(const process::Stathandle& h, double value);

struct IpMcastStats {
    process::Stathandle sent{}, received{}, dropped_pkts{}, dropped_bits{};
};

// ---- log messages (spec 13.2, 20.5) ----------------------------------------------------------
// The `*_add` / `*_write` split matters: several warnings are accumulated during the run and one
// consolidated entry is written at end of simulation. `McastLog` is that facility.
enum class LogKind : std::uint8_t {
    IgmpHostConfigWarning,
    IgmpHostInternalError,
    IgmpRouterConfigWarning,
    IgmpRouterInternalError,
    PimConfigError,
    PimConfigWarning,
    PimInternalError,
    PimProtocolWarning,
    PimResults,
    PimPacketDrop,
    IpNotification,  // the shared IP notification log of spec 13.2
};
std::string_view to_string(LogKind k);

// The introductory line of each table-shaped accumulated warning (`McastLog::accumulate_row`):
// one entry is written per header at end of simulation, with the table's rows under it. The
// wording is ours -- the reference's own message text is deliberately not reproduced here -- but
// the one-entry-per-header shape is the reference's.
namespace log_text {
inline constexpr std::string_view kNoRpForGroup =
    "no rendezvous point is defined for the following nodes and multicast groups";
// Finding G6: `ipnl_protwarn_mcast_no_ucast_route_log_add` (`ip/ip_notif_log_support.ex.c:5800`)
// keys a string hash on "destination address, node name" and `..._log_write` (`:5852-5930`)
// writes ONE Packet Drop entry (`:5889`) holding a time / event / node / address table.
inline constexpr std::string_view kNoUcastRoute =
    "no unicast route was found; the following times, nodes and unreachable addresses were seen";
// Finding G7: `ipnl_protwarn_mcast_pim_invalid_rp_conf_log_add` (`:5330-5383`) keeps two plain
// lists, one for refused addresses and one for refused ACL names, and writes one entry for each
// (`:5419`, `:5489`). These two headers are those two entries.
inline constexpr std::string_view kInvalidRpAddresses =
    "a rendezvous point configuration was ignored: the following nodes gave an address this model "
    "does not accept";
inline constexpr std::string_view kInvalidRpAcls =
    "a rendezvous point configuration was ignored: the following nodes named a group filter ACL "
    "that does not exist";
}  // namespace log_text

struct LogEntry {
    LogKind kind = LogKind::IpNotification;
    SimTime time{};
    std::string text;
};

// The log is IMAGE-WIDE, not per node. `ip_pim_sm_sim_log_handles_init`
// (`ip/ip_notif_log_support.ex.c:5933-5968`) wraps its body in a file-static Boolean it then
// sets, so the six PIM-SM handles are created ONCE per simulation image, each with the literal 25
// as `op_prg_log_handle_create`'s last argument; `ip_igmp_rte_log_handles_init`
// (`ip/ip_igmp_rte_intf.pr.c:818-840`) has the same shape for IGMP's two, behind the file-static
// `ip_igmp_rte_loghndls_init` declared at `:38`. The accumulators are file-static too --
// `ip_pim_invalid_addr_lptr`, `ip_pim_invalid_acl_lptr`, `no_rp_hash_table_ptr`,
// `no_ucast_route_hash_table_ptr`, `spt_table_hash_table_ptr` at `:82-88` -- so a warning twenty
// routers all raise is ONE entry holding twenty rows, and the 25-entry cap is a budget the whole
// network shares. Ours was a member of `McastNode`, which gave every router its own 25. Finding
// G3.
//
// **Determinism.** One store shared by modules in different partitions on different threads has
// no thread-independent arrival order, and the reference's 25-entry cap and its list order are
// both defined in terms of one. Two separate things therefore do two separate jobs here. A mutex
// guards every operation, and buys memory integrity only -- the physical order of `records_` is
// whatever the interleaving produced and NOTHING may depend on it. Determinism comes from the
// read side: every record carries an `Origin` of (time, writing node's object id, that node's own
// running sequence), and `entries()` stable-sorts on it before spending the cap. That key is the
// one `Network::global_stat` uses, each node's sequence is its own so no shared counter can be
// raced for, and the result is bit-identical across thread counts and partitionings. It agrees
// with the reference's write order except where two nodes write in the same instant, which is the
// residual finding U6 records and that deviation 26.4p already declares for the table rows.
class McastLog {
public:
    // `node` identifies the writer; it is what the merge orders on, and the reference's own
    // message text carries the node name for the same reason.
    void write(process::ObjId node, LogKind k, SimTime at, std::string text);
    // Accumulates a warning that is emitted once, consolidated, at end of simulation.
    void accumulate(LogKind k, std::string text);
    // Accumulates one ROW of a table-shaped warning. The reference has two accumulate-then-emit
    // shapes, and this is the second of them (`ip_notif_log_support.ex.c:5639-5681`, adapted):
    // the first row offered for a `key` is recorded in a string-keyed table, a later one for the
    // same key is dropped, and end of simulation writes ONE entry per `header`, introduced by
    // that header and holding the rows -- never a count, and never one entry per row. `header`
    // identifies the table, so one log handle can carry several of them. At most
    // `kMaxRowsPerTable` rows are printed (`:5705`).
    //
    // `key` is the reference's hash key and is NOT what is printed: `row` is. They differ
    // wherever the row carries something the key does not, such as the timestamp of the first
    // occurrence (finding G6, `:5841`), and keeping them apart is what makes "first write wins"
    // mean the same thing on both sides.
    void accumulate_row(process::ObjId node, LogKind k, SimTime at, std::string header, std::string key,
                        std::string row);
    // Accumulates one row of the OTHER table-shaped shape: the reference's plain `List`, with no
    // de-duplication at all, so one row is kept per occurrence
    // (`ipnl_protwarn_mcast_pim_invalid_rp_conf_log_add`, `:5330-5383`; finding G7). It inserts
    // at the list HEAD and the writer takes rows from the head, so the printed order is newest
    // first and the 250 cap keeps the 250 NEWEST rows (`:5403-5415`, `:5473-5485`). Unlike the
    // hash shape this order is the reference's own and is reproduced exactly: a list has no hash
    // to depend on.
    void accumulate_list_row(process::ObjId node, LogKind k, SimTime at, std::string header, std::string row);
    // Emits one entry per accumulated (kind, text) with its occurrence count, then one entry per
    // accumulated table, then one entry per accumulated list -- ONE set for the whole image, not
    // one per node. Idempotent: the reference's writers run off a file-static accumulator that
    // the first end-of-simulation pass empties, and every module's end-of-simulation interrupt
    // fires at the same simulated time, so which one gets there first cannot change the result.
    void flush(SimTime at);
    // The image-wide view: every node's entries merged in (time, node objid, sequence) order and
    // then capped at `kMaxEntriesPerKind` per kind, which is the budget the reference's one
    // handle has. Returned BY VALUE -- it is assembled, not stored.
    std::vector<LogEntry> entries() const;
    std::size_t count(LogKind k) const;
    std::size_t count_text(std::string_view needle) const;
    // Back to empty, for the next run. Takes the place of assigning a fresh object, which the
    // mutex member rules out.
    void clear();
    // Entries are capped the way the model's log handles are (`max entries` 25 per handle).
    static constexpr std::size_t kMaxEntriesPerKind = 25;
    // The reference prints at most 250 rows of an accumulated table, whatever the table holds.
    static constexpr std::size_t kMaxRowsPerTable = 250;

private:
    // The merge key of one write: when, by whom, and the writer's own running count. Ordering on
    // it is what makes an image-wide log deterministic; see the note on the class.
    struct Origin {
        SimTime time{};
        process::ObjId node = process::kInvalidObjId;
        std::uint64_t seq = 0;
        bool operator<(const Origin& o) const {
            if (time != o.time) return time < o.time;
            if (node != o.node) return node < o.node;
            return seq < o.seq;
        }
    };
    struct Record {
        LogKind kind = LogKind::IpNotification;
        Origin origin{};
        std::string text;
    };
    // Both assume the lock is already held.
    void record(process::ObjId node, LogKind k, SimTime at, std::string text);
    Origin next_origin(process::ObjId node, SimTime at);
    std::vector<LogEntry> merged() const;

    mutable std::mutex mutex_;

    std::vector<Record> records_;
    // (kind, node) -> how many that node has written. The reference's budget is one 25 for the
    // whole image, but only a node's own 25 earliest can ever be among the image's 25 earliest,
    // so bounding each node at 25 stores strictly less and computes exactly the same answer.
    std::map<std::pair<int, process::ObjId>, std::size_t> written_;
    std::map<process::ObjId, std::uint64_t> seq_;
    // (kind, text) -> occurrences, ordered so the consolidated output never depends on hashing.
    // Shared by every node: one entry reading "(20 occurrences)", not twenty entries.
    std::map<std::pair<int, std::string>, std::size_t> pending_;
    // (kind, header) -> hash key -> the row printed for it and where it came from. The
    // reference's rows come out of a string hash table in its own order; ours are sorted by the
    // printed row, because an output that depends on a hash order is not allowed here (deviation
    // 26.4p). The `Origin` is kept so that "the FIRST row offered for a key wins" means the
    // earliest by (time, node, sequence) rather than whichever thread got the lock first.
    struct Row {
        Origin origin{};
        std::string text;
    };
    std::map<std::pair<int, std::string>, std::map<std::string, Row>> tables_;
    // (kind, header) -> the rows of one list-shaped warning. The reference's list is built by
    // head insertion and read from the head, so `flush` prints these newest first, ordered by
    // `Origin` rather than by arrival.
    std::map<std::pair<int, std::string>, std::vector<Row>> lists_;
    bool flushed_ = false;
};

// The one image-wide log, created once per simulation image and emptied by
// `clear_mcast_setups`, exactly as `shared_rp()` is. Finding G3.
McastLog& mcast_log();

// What a node writes through: a handle that carries the node's object id into the image-wide log
// so the merge has something to order on. Holds no state of its own.
class McastLogRef {
public:
    McastLogRef() = default;
    explicit McastLogRef(process::ObjId node) : node_(node) {}
    void bind(process::ObjId node) { node_ = node; }

    void write(LogKind k, SimTime at, std::string text) const { mcast_log().write(node_, k, at, std::move(text)); }
    void accumulate(LogKind k, std::string text) const { mcast_log().accumulate(k, std::move(text)); }
    void accumulate_row(LogKind k, SimTime at, std::string header, std::string key, std::string row) const {
        mcast_log().accumulate_row(node_, k, at, std::move(header), std::move(key), std::move(row));
    }
    void accumulate_list_row(LogKind k, SimTime at, std::string header, std::string row) const {
        mcast_log().accumulate_list_row(node_, k, at, std::move(header), std::move(row));
    }
    void flush(SimTime at) const { mcast_log().flush(at); }

    // The read side is the image-wide log's, not this node's: there is only one log.
    std::vector<LogEntry> entries() const { return mcast_log().entries(); }
    std::size_t count(LogKind k) const { return mcast_log().count(k); }
    std::size_t count_text(std::string_view needle) const { return mcast_log().count_text(needle); }

private:
    process::ObjId node_ = process::kInvalidObjId;
};

// ---- the module data -------------------------------------------------------------------------
class McastNode {
public:
    process::ObjId module = process::kInvalidObjId;
    process::ObjId node = process::kInvalidObjId;
    McastSetup setup;
    McastAddrList registrations;
    McastPtc ptc;
    double start_time = kMinStartTime;
    process::ProHandle root{};
    process::ProHandle igmp_host{};
    process::ProHandle pim_sm{};
    process::ProHandle custom_mrp{};
    // One handle per IP interface; invalid where no `ip_igmp_rte_intf` child was created.
    std::vector<process::ProHandle> igmp_ifaces;
    IpMcastStats stats;
    McastLogRef log{};  // a handle on the image-wide log, bound to this node (finding G3)
    // The node is down (spec 20.1). The reference kernel disables every module of a failed node,
    // so nothing is sent or received until it recovers; this flag is how that shows here.
    bool node_failed = false;
    // IPC_INTF_FLAG_MCAST_ENABLED and IPC_INTF_FLAG_IGMP_ENABLED, one entry per interface.
    std::vector<char> mcast_flags;
    std::vector<char> igmp_flags;

    // diagnostics the tests read (never used for a decision)
    std::uint64_t datagrams_sent = 0;
    std::uint64_t datagrams_received = 0;
    std::uint64_t datagrams_dropped = 0;
    std::uint64_t datagrams_delivered = 0;   // accepted for a local application
    std::uint64_t igmp_dropped_no_igmp = 0;  // IGMP datagram on an interface without the IGMP bit
    std::map<DiscardReason, std::uint64_t> discards;
    // Every datagram this node put on an interface, as (interface, destination, size in bits).
    // Only recorded while `setup.trace_sends` is set; see there.
    struct SentRecord {
        SimTime time{};
        std::int32_t iface = kIfaceUndef;
        netaddr::Ipv4Address dest{};
        netaddr::Ipv4Address next_hop{};
        std::int32_t protocol = 0;
        std::uint64_t bits = 0;
        // The control message's own type, so a test can tell a report from a query and a hello
        // from a join/prune: an `IgmpType` for protocol IGMP, a `PimType` for protocol PIM.
        std::int32_t msg_type = 0;
    };
    std::vector<SentRecord> sent;

    // The deferred-send slab and the indices of its free slots (see `DeferredSend`). Not
    // diagnostics: this is where a datagram in flight between a child and the root process
    // lives, and the node owning it is what keeps it from leaking.
    std::deque<DeferredSend> send_slab;
    std::vector<std::size_t> free_send_slots;

    bool is_mcast_router() const { return setup.multicast_routing; }
    bool is_gateway() const { return setup.gateway; }
    std::size_t iface_count() const { return setup.ifaces.size(); }

    // The two independent per-interface bits of spec 2.1. They live in the node, so nothing
    // about them is shared between the nodes of a parallel run.
    bool iface_mcast_enabled(std::int32_t i) const;
    void set_iface_mcast_enabled(std::int32_t i, bool on);
    bool iface_igmp_enabled(std::int32_t i) const;
    void set_iface_igmp_enabled(std::int32_t i, bool on);
    void resize_iface_flags();

    const ip::Iface* iface(std::int32_t i) const;
    std::optional<netaddr::Ipv4Address> iface_addr(std::int32_t i) const;
    std::int32_t iface_by_name(std::string_view name) const;
    bool is_local_address(netaddr::Ipv4Address a) const;
    // The highest interface address of the node (the `Auto Assign` BSR address, spec 17.3).
    netaddr::Ipv4Address highest_address() const;
    // "Is this address on one of my own subnets, and on which interface" -- what decides
    // "am I the first-hop router for this source" (spec 14.8c).
    std::optional<std::int32_t> directly_attached(netaddr::Ipv4Address a) const;

    struct NextHop {
        netaddr::Ipv4Address addr{};
        std::int32_t iface = kIfaceUndef;
    };
    // `unicast_next_hop(A)` of spec 18.5: an address on one of my own subnets resolves to
    // itself, otherwise the unicast route table is the ONLY RPF source. A Null0 next hop fails.
    std::optional<NextHop> unicast_next_hop(netaddr::Ipv4Address a) const;

    void count_discard(DiscardReason r);
};

// ---- the published attribute interfaces (spec 9.2, 9.3, 15.5) --------------------------------
// `FsmDef::attributes` of the two multicast models that carry an attribute interface in the
// reference. `ip_igmp_host.pr.m` declares `IGMP Parameters` (its two children `Robustness
// Variable` and `Unsolicited Report Interval`) plus the simulation attribute `IGMP Sim
// Efficiency`; `ip_pim_sm.pr.m` declares the single simulation attribute `PIM-SM Sim
// Efficiency`. The other four models of this module -- `ip_igmp_rte_intf`, `ip_igmp_rte_grp`,
// `ip_custom_mrp` and this port's own `ip_mcast_dispatch` -- declare nothing, and neither do
// their `.pr.m` files, so an empty list there is the parity-correct answer and not a gap.
const std::vector<process::AttrDef>& igmp_host_attribute_defs();
const std::vector<process::AttrDef>& pim_sm_attribute_defs();

// The seam between the attribute interface above and `McastSetup`, applied once by the root
// process when it initialises. An attribute whose value differs from its declared default wins
// over the field `set_mcast_setup` installed; an absent attribute, or one still at its declared
// default, leaves the setup alone. So a scenario that configures the module in C++ behaves
// exactly as before, and one that sets the attribute from the CLI or the interface is obeyed.
// Idempotent: applying it twice makes no further change.
void apply_attribute_overrides(process::ObjId module, McastSetup& setup);

// ---- configuration registry (set before the run) ---------------------------------------------
// The registry is written while a run is in progress -- a node registers its module data when its
// root process initialises, which happens on the owning partition's thread -- so every accessor
// takes one mutex. The mutex guards the LOOKUP only: the two accessors below hand out a pointer
// into shared state that the caller then uses with the lock gone, which is safe under exactly
// these rules, and nowhere else:
//
//   * `set_mcast_setup` and `clear_mcast_setups` are called BEFORE `run()`, never during it, so
//     no entry is added, replaced or removed while a pointer is held. `std::map` keeps references
//     to its other elements valid across an insertion in any case.
//   * `mcast_node_of` is meant for a module in the CALLER'S OWN partition. The `McastNode` it
//     returns is mutable state owned by that partition's thread; reaching into another
//     partition's node is a data race, whatever the mutex says.
//
// Anything that does not fit those rules must be returned by value, as `shared_rp_config` is.
void set_mcast_setup(process::ObjId module, McastSetup setup);
void clear_mcast_setups();
const McastSetup* mcast_setup_of(process::ObjId module);
McastNode* mcast_node_of(process::ObjId module);
// Every module a setup was installed for, in objid order.
std::vector<process::ObjId> mcast_modules();

// The network-wide auto-RP / bootstrap configuration pass (spec 17.1, deviation 26.7): the union
// of every node's candidate-RP rows, in (module objid, row index) order, plus the two flags that
// gate whether each list is merged at all.
struct SharedRpConfig {
    std::vector<RpInfo> auto_rp;
    std::vector<RpInfo> bootstrap;
    bool auto_rp_agent_found = false;
    bool bootstrap_support = false;
    // The best candidate BSR seen, which the model computes and then discards (spec 17.3).
    std::int32_t best_bsr_priority = 0;
    netaddr::Ipv4Address best_bsr_address{};
};
// Returned BY VALUE. It is computed lazily on first use from the file-static registry, under the
// registry mutex, and a caller reads it after the lock is gone; a reference into that registry
// would be left dangling by any `set_mcast_setup` or `reset_shared_rp_config`, which both reset
// the stored value. Each router reads it once, at its start time, so the copy costs nothing.
SharedRpConfig shared_rp_config();
void reset_shared_rp_config();

// ---- child -> IP: hand a datagram down (spec 8.2) --------------------------------------------
// Schedules a procedure interrupt at the CURRENT time which then fills the shared memory and
// invokes the root process. The indirection matters: it lets the child finish its own executive
// and its own state transition before IP runs, and it serialises several sends issued in one
// executive. A synchronous call into IP would reorder events.
// `out_minor` is the outgoing MINOR port, which the reference carries through the same deferred
// send and writes into the shared memory beside the major port; only the custom-MRP hook has a
// non-zero one to pass, and no model acts on it while the interface table has no subinterface
// rows (spec 21.3, unverified item 28.12).
void child_send_dgram(McastNode& node, process::ProId sender, packet::Packet dgram, std::int32_t out_iface,
                      std::int32_t out_minor = 0);

// ---- the root process ------------------------------------------------------------------------
class McastDispatch final : public process::Process {
public:
    ~McastDispatch() override;
    static const process::FsmDef& table();
    const process::FsmDef& fsm() const override { return table(); }
    void bind(process::Binder& b) override;

    McastNode* data() const { return node_.get(); }

private:
    void init_enter();
    void idle_exit();
    void handle_child_send();
    void handle_arrival(int instrm);
    void handle_app_request();
    void handle_fail_rec(int code);
    void create_children();
    void register_default_groups();
    // The multicast branch of the forwarding decision (spec 5.1).
    bool forward_out(packet::Packet& dgram, std::int32_t major_port);
    void deliver_up(packet::Packet dgram, std::int32_t iface);

    std::unique_ptr<McastNode> node_;
};

// Registers every multicast process model and the packet formats.
void register_models(process::Network& net);

}  // namespace netlab::multicast
