#pragma once
// Kernel integration: Network (objects, attributes, formats, statistics, the kernel Simulation)
// and ProcessorModule (a kernel module whose handler dispatches interrupts to processes).
#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/kernel/simulation.hpp"
#include "netlab/packet/format.hpp"
#include "netlab/packet/packet.hpp"
#include "netlab/process/attributes.hpp"
#include "netlab/process/dim_stat.hpp"
#include "netlab/process/process.hpp"
#include "netlab/process/subqueue.hpp"
#include "netlab/process/types.hpp"
#include "netlab/rng/name_key.hpp"
#include "netlab/results/series_bounds.hpp"
#include "netlab/results/writer.hpp"

namespace netlab::process {

// What a statistic registered by a process model writes at the very start of a run, from its scope
// alone. MEASURED on the reference install (sim/docs/validation.md section 22): a LOCAL statistic
// - one attached to the module that registered it, or to a topology object - opens with exactly
// one row at the run's start carrying `Undefined`, because a statistic a model writes has no value
// until the model writes one, whatever quantity it measures: a counter, a rate, a per-packet value
// and a level all behave the same way here. A GLOBAL statistic opens with nothing.
//
// Every registration in this module goes through this function, which is why no model has to
// remember the rule and why a new model cannot get it wrong.
results::SeriesBounds series_bounds_for(StatScope scope);

struct StreamAttrs {
    int src_index = 0;
    int dest_index = 0;
    SimTime delay{};
    IntrptMethod method = IntrptMethod::Scheduled;  // Forced: destination invoked at once on op_pk_send
};

// Statistic-wire triggers, named after the wire's OPNET attributes ("rising edge trigger",
// "falling edge trigger", "repeated value trigger", "zero crossing trigger", "low threshold
// trigger", "high threshold trigger"). A threshold is enabled by holding a value other than
// the disabled sentinel -1e100, which is what the shipped node models store for an unset one.
struct StatwireTriggers {
    bool rising = true;
    bool falling = true;
    bool repeated = false;
    bool zero_crossing = false;
    double low = kDisabledDouble;
    double high = kDisabledDouble;
    bool low_enabled() const { return low != kDisabledDouble; }
    bool high_enabled() const { return high != kDisabledDouble; }
};

struct StatwireAttrs {
    std::string src_stat;  // local statistic name at the source module ("Group.Name")
    int dest_index = 0;    // instat index at the destination
    SimTime delay{};
    IntrptMethod method = IntrptMethod::Scheduled;
    StatwireTriggers triggers = {};
    // The index the source statistic was registered under, for a transceiver of several channels
    // whose document wires `[k].<statistic>` (k > 0); kStatIndexNone takes the first statistic of
    // the name, whatever its index, as every wire did before.
    int src_index = kStatIndexNone;
};

struct ModuleAttrs {
    std::string process_model;                 // name in the ProcessModelRegistry
    std::optional<InterruptSettings> intrpts;  // overrides FsmDef::intrpts when set
    std::uint32_t subqueues = 1;               // queue modules
    std::uint64_t pk_capacity = Subqueue::kInfinite;
    std::uint64_t bit_capacity = Subqueue::kInfinite;
    std::uint32_t channels = 1;                // PtTx / PtRx modules: channel children
};

// A point-to-point link (finding K43). What is written here becomes the link object's attributes
// under the reference's own names; a member left at its "not stated" value writes no attribute, so
// a model that reads it gets the failure the reference's own error path is written for and not a
// plausible number.
struct LinkAttrs {
    double data_rate = 0.0;       // "data rate", bits/sec; 0 = not stated
    SimTime delay{};              // "delay", written in seconds
    double ber = 0.0;             // "ber"
    bool condition = true;        // "condition": enabled
    std::uint32_t channel_count = 1;
    std::string packet_formats;   // "packet formats"; empty = not stated
    // Whether the link also carries packets: a stream from each transmitter's output 0 to the
    // far receiver's input 0 with `delay`, owned by the link and NOT reported as a stream
    // association of either transceiver (the reference's transmitter has no output stream).
    bool carry = true;
};
// The transceivers a link joins. A simplex link runs tx_a -> rx_b and leaves the other two
// invalid; a duplex link names all four, tx_a and rx_a in one node and tx_b and rx_b in another.
struct LinkEnds {
    ObjId tx_a = kInvalidObjId;
    ObjId rx_a = kInvalidObjId;
    ObjId tx_b = kInvalidObjId;
    ObjId rx_b = kInvalidObjId;
};

// A bus (finding K88). `medium` is the module that carries its traffic -- this product's bus
// pipeline is a process -- and may be left invalid for a bus that is topology only. A stream
// between the medium and a tapped transceiver is the bus's carrier and is NOT reported as a stream
// association of either (the reference's bus transmitter has no output stream).
struct BusAttrs {
    double data_rate = 0.0;      // "data rate", bits/sec; 0 = not stated
    bool condition = true;       // "condition": enabled
    std::string packet_formats;  // "packet formats"; empty = not stated
    ObjId medium = kInvalidObjId;
};
// The transceivers a tap joins to its bus: a bus transmitter, a bus receiver, or one of each in
// one node.
struct TapEnds {
    ObjId tx = kInvalidObjId;
    ObjId rx = kInvalidObjId;
};

// A traffic demand between two nodes (sim/docs/process.md 8.1d): what the reference's sources find
// with op_topo_object (OPC_OBJTYPE_DEMAND_CONN / _FLOW, i) and read with op_ima_obj_attr_get. The
// demand's `technology` names what it is for ("ATM SPVx", atm/atm_spvx_conf.pr.c:5619-5626); every
// other attribute is the demand model's and is written as given, in order.
struct DemandAttrs {
    std::string technology;  // "technology"; empty = not stated, and no attribute is written
    std::vector<std::pair<std::string, AttrValue>> attrs;
};

struct NetworkConfig {
    std::uint64_t seed = 1;
    std::uint32_t partitions = 1;
    std::uint32_t threads = 1;
    // How far the end of the simulation (`op_sim_end`) reaches into the future: interrupts up to
    // `end_time() + end_lookahead` are still delivered, later ones never are. It is a *model*
    // constant, not a property of the partitioning, so the delivered set is the same for every
    // partition and thread count; the kernel enforces the matching run-ahead cap
    // (`kernel::Config::max_run_ahead`) so no partition can have run past the cutoff before it
    // learns the end time.
    //   0 (default)      exact reference semantics: the run stops at the time of the call, and
    //                    partitions of a parallel run only execute simultaneous events together.
    //   > 0              interrupts within that much simulation time after the call still run;
    //                    in exchange partitions may run that far ahead of each other (a value near
    //                    the model's smallest cross-partition stream delay costs nothing).
    //   SimTime::max()   `op_sim_end` never drops an interrupt (it only records the end time and
    //                    message); the run-ahead stays unbounded.
    SimTime end_lookahead{};
    // The hash that makes a random stream key of a node's or a module's full name. Empty: the
    // product's own, `rng::name_key`. It is a member only so that a test can substitute one that
    // collides and see the network refuse the second name (rng/name_key.hpp); a run never sets it.
    std::function<std::uint64_t(std::string_view)> stream_key_hash{};
};

// One characteristic of a node's self description, as its node model stores it: the name, the
// comparator code (ema.h EmaC_Selfdesc_Comparator_*: 0 equals, 1 one of, 2 range, 3 contains,
// 4 is) and the value. sim/docs/node-models.md 1b.
struct SelfdescCharacteristic {
    std::string name;
    int comparator = 0;
    std::string value;
    bool operator==(const SelfdescCharacteristic&) const = default;
};

struct Object {
    ObjType type = ObjType::Invalid;
    std::string name;
    ObjId parent = kInvalidObjId;
    std::vector<ObjId> children;
    // op_ima_obj_state_set / op_ima_obj_state_get: one opaque pointer a model may hang off any
    // topology object, which is how the reference's pipeline stages keep per-channel state
    // (`utilities/oms/oms_bgutil.ex.c:775`) and how a receiver's state is found from its objid
    // (`wimax/wimax_phy_support.ex.c:562`). Not owned here: the model that sets it frees it.
    void* state = nullptr;
    // A node's self description, in the node model's order (op_ima_obj_selfdesc_characteristic_get).
    std::vector<SelfdescCharacteristic> selfdesc;
};

struct RunError {
    enum class Kind { Fsm, SimError, Kp, Kernel } kind;
    ObjId module = kInvalidObjId;
    std::string message;
    SimTime time = SimTime::max();  // simulation time of the event that produced it
};

struct ScalarRecord {
    std::string owner, name;
    double value;
};

class Network;

// One per processor/queue module. Public for the KP layer and for tests.
class ProcessorModule {
public:
    struct InStream {
        ObjId stream = kInvalidObjId;
        ObjId src_module = kInvalidObjId;
        int src_index = -1;
        std::deque<packet::Packet> queue;
    };
    struct OutStream {
        ObjId stream = kInvalidObjId;
        ObjId dest_module = kInvalidObjId;
        int dest_index = -1;
        SimTime delay{};
        IntrptMethod method = IntrptMethod::Scheduled;
        // A link's carrier (Network::add_link): the link, whether it has a failure timeline
        // (Network::fail/recover on it, or created disabled), and the packets this direction lost
        // to it. Counted here, by the sending module, so that one thread owns each counter.
        ObjId link = kInvalidObjId;
        bool link_may_fail = false;
        std::uint64_t link_drops = 0;
    };
    struct OutStatwire {
        ObjId wire = kInvalidObjId;
        std::string src_stat;
        int stat_index = kStatIndexNone;  // resolved when the statistic is registered
        int src_index = kStatIndexNone;   // the statistic's own index; none = any (StatwireAttrs)
        ObjId dest_module = kInvalidObjId;
        int dest_index = 0;
        SimTime delay{};
        IntrptMethod method = IntrptMethod::Scheduled;
        StatwireTriggers trig;
        // Counts this wire's level changes, so that a destination never takes an older level over
        // a newer one (K89 (c): a level can now move without an interrupt, ahead of one that is
        // still on its way).
        std::uint64_t seq = 0;
    };
    struct InStatwire {
        ObjId wire = kInvalidObjId;
        ObjId src_module = kInvalidObjId;
        double value = 0;
        bool written = false;
        std::uint64_t seq = 0;  // the source wire's `seq` of the level held here
    };
    struct StatRec {
        std::string name;
        // The display name a model gave the statistic with op_stat_rename. Empty means "use
        // `name`". The registration name stays the series key, so an already-written series is
        // never orphaned by a rename; BGP registers two names with four indices each and renames
        // the per-message-type indices (sim/docs/spec-bgp.md 16.1).
        std::string display_name;
        StatScope scope = StatScope::Local;
        int dim_index = kStatIndexNone;
        // Object statistics (op_stat_obj_reg) belong to a topology object rather than to the
        // module that registered them: the results carry them under that object's hierarchical
        // name. kInvalidObjId means the ordinary module-owned statistic.
        ObjId owner = kInvalidObjId;
        // What the series writes at the run's start and end, which is NOT a sample: it is not in
        // `samples`, op_stat_read does not see it and no statwire fires for it. A local or
        // object-attached statistic opens with one row carrying "no value", a global one opens
        // with nothing. Set by stat_reg/stat_obj_reg from the scope, so a model cannot get it
        // wrong (results/series_bounds.hpp has the measurement).
        results::SeriesBounds bounds{};
        std::vector<Sample> samples;
        double last = 0;
        bool written = false;
        std::string annotation;
        const std::string& shown_name() const { return display_name.empty() ? name : display_name; }
    };
    struct LogHandle {
        std::string category, subcategory;
        int severity = 0;
        std::uint32_t id = 0;
        // `op_prg_log_handle_create`'s last argument, which this layer used to discard (finding
        // R2). 0 means "no limit" and is what every handle created without one gets, so nothing
        // that does not ask for a budget is affected.
        //
        // The budget is IMAGE-WIDE, because in the reference a handle is a file-level global of
        // its support package created once per simulation image behind a function-level static
        // Boolean -- `rip_notification_log_init` (`rip/rip_notif_log_support.ex.c:60`, `:69-72`,
        // `:94-125`) is the shape, and `ip_pim_sm_sim_log_handles_init` is the same shape for
        // finding G3. Every module that writes through a handle of the same (category,
        // subcategory, severity) therefore spends from one budget, not one each.
        int max_entries = 0;
    };
    struct Envelope;

    ProcessorModule(Network& net, ObjId self, ObjId node, ModuleKind kind, ModuleAttrs attrs, InterruptSettings intr);
    ~ProcessorModule();
    ProcessorModule(const ProcessorModule&) = delete;
    ProcessorModule& operator=(const ProcessorModule&) = delete;

    // kernel handler
    void handle(kernel::Context& ctx, const kernel::Message& msg);

    // identity
    ObjId objid() const { return self_; }
    ObjId node() const { return node_; }
    kernel::ModuleId kernel_id() const { return kid_; }
    kernel::PartitionId partition() const { return part_; }
    ModuleKind kind() const { return kind_; }
    const ModuleAttrs& attrs() const { return attrs_; }
    const InterruptSettings& intrpts() const { return intrpts_; }
    Network& network() const { return *net_; }
    // The priority an interrupt of (type, code) delivered TO this module is queued with. The
    // reference orders one instant by the destination's node priority, then its module priority,
    // then the interrupt's own priority, higher first, and only then by insertion (measured,
    // finding K72 shapes E2..E2e; sim/docs/kernel.md has the table). The three are packed into
    // the kernel's one number so that it compares them in that order; `priority_in_range` says
    // what fits. `super priority` stays above all three, as it was: it is NOT measured.
    kernel::Priority kernel_priority(IntrptType type = IntrptType::Invalid, int code = 0) const;
    static constexpr std::int32_t kNodePriorityLimit = 255;     // |node priority| <= this
    static constexpr std::int32_t kModulePriorityLimit = 1023;  // |module priority| <= this
    static constexpr std::int32_t kIntrptPriorityLimit = 511;   // |interrupt priority| <= this
    // op_intrpt_priority_set for a SELF interrupt code of this module (the one type measured).
    KpStatus set_intrpt_priority(IntrptType type, int code, std::int32_t priority);
    std::int32_t node_priority() const { return node_priority_; }
    // This module has just written the `condition` of `obj` (a node or a link) at `at`, changing it
    // (kp::condition_write_agrees). The reference runs the failure or recovery interrupts of that
    // write inside the writer's op_ima_obj_attr_set, so the writer itself, being inside an
    // invocation, takes none: it reports "Process is already within an invocation" in its place
    // (finding K190 (2), measured on every run of the node-link-fail probe). Ours delivers the
    // interrupts after the write returns, as events of the same instant, and drops the writer's
    // own when it comes, reporting the same. Per-module state, written and read only by this
    // module's partition.
    void note_condition_write(ObjId obj, SimTime at);
    // The `condition` of a node or a link as this module reads it at `t` (finding K190 (3),
    // measured on every run of the node-link-fail probe). Away from a change of its timeline it is
    // the timeline's. At the instant of a change the reference runs the change's failure or
    // recovery interrupts inside the write, interrupting before it disables and after it enables,
    // so a module that takes one of them reads, in order: the old value before its interrupt, the
    // object enabled inside it, the new value after it; and the writer reads the old value before
    // its write and the new one after it. Ours answers a module that takes the change's interrupt
    // the same way from its own progress through the instant, so the answer depends on nothing
    // another partition does. A module that takes no interrupt for the change reads the timeline:
    // in the reference it would read the old value before the write and the new after, an order
    // ours does not have (K190 (1)).
    bool condition_seen(ObjId obj, SimTime t) const;
    const std::string& hname() const { return hname_; }
    // The key of this module's random streams: a hash of its full name and of nothing else, so
    // it is the same wherever the module came in the order the network was built (rng.md).
    std::uint64_t stream_key() const { return stream_key_; }
    SimTime now() const;

    // processes
    KpStatus init_root();  // creates the root process from attrs().process_model
    KpResult<ProHandle> create_process(std::string_view model, void* parmem, ProHandle parent);
    KpStatus invoke(ProHandle h, void* argmem);  // direct, nested
    KpStatus destroy_process(ProHandle h);
    Process* process(ProHandle h);
    const Process* process(ProHandle h) const;
    bool valid(ProHandle h) const;
    ProHandle root() const { return root_; }
    Process* current() const { return cur_proc_; }
    void* modmem() const { return modmem_; }
    // Keeps `p` alive for as long as this module lives. For a resource a model holds through a
    // handle that cannot own it -- the refport shim's Sbhandle is a bare pointer, and the
    // reference's models never destroy the buffers they create.
    void keep_alive(std::shared_ptr<void> p) { kept_.push_back(std::move(p)); }
    void set_modmem(void* m) { modmem_ = m; }
    std::size_t live_processes() const;

    // The two blocks a model's author writes for the kernel rather than for the state machine
    // (sim/docs/model-authoring.md 3.3). Neither is an invocation: the FSM does not advance, no
    // interrupt is current, and a KP that needs one answers KpError::NoContext. Logging,
    // statistics and scalars work.
    KpStatus run_diagnostic(ProHandle h);  // one process's diagnostic block
    KpStatus diagnose();                   // every live process's, in slot order
    // Every live process's termination block, in slot order. Called once by Network at the end
    // of the run; a model compiled into this build has none and this costs it a virtual call.
    void run_terminations();

    // the current invocation
    const Interrupt* current_interrupt() const { return cur_intrpt_; }
    bool executing() const { return kctx_ != nullptr; }
    // `origin` names the caller's own object the copy was taken from, or is null. It is compared
    // for equality and never dereferenced: kp::ici_refresh_installed uses it to tell whether a
    // later write to that object has to reach the installed copy (finding K75).
    void install_ici(std::optional<packet::Ici> ici, const void* origin = nullptr) {
        installed_ici_ = std::move(ici);
        installed_ici_origin_ = installed_ici_ ? origin : nullptr;
    }
    const void* installed_ici_origin() const { return installed_ici_origin_; }
    const std::optional<packet::Ici>& installed_ici() const { return installed_ici_; }
    // The installed ICI, writable: the receiver of a synchronous delivery answers through it
    // (see Interrupt::ici_owner). nullptr when nothing is installed.
    packet::Ici* installed_ici_mut() { return installed_ici_ ? &*installed_ici_ : nullptr; }
    void install_state(void* s) { installed_state_ = s; }
    void* installed_state() const { return installed_state_; }
    Evhandle current_evhandle() const;

    // scheduling (KpError::Kernel on kernel refusal, e.g. a time in the past)
    KpResult<Evhandle> schedule_self(SimTime at, int code);
    KpResult<Evhandle> schedule_remote(SimTime at, int code, ObjId module);
    KpResult<Evhandle> schedule_process(ProHandle h, SimTime at, int code);
    KpResult<Evhandle> schedule_call(SimTime at, int code, std::function<void(void*)> fn, void* arg);
    // The reference's `op_intrpt_schedule_call (OPC_INTRPT_SCHED_CALL_ENDSIM, code, proc, state)`:
    // run `fn(arg)` once, in the end-of-simulation phase, as the process that scheduled it. The
    // marker is `-1` in place of a time (kernel_include/p_irpt_const.h:52), so it cannot go
    // through schedule_call, which would refuse it as a time in the past. 52 call sites in the
    // 555 sources, none of which keeps the event handle, so none is returned.
    //
    // The order they run in is the reference kernel's, measured: before the endsim interrupts,
    // in the order scheduled over the whole run. Network::run_until carries the measurement and
    // what remains ours. Scheduling one while the endsim interrupts are being delivered is
    // refused, with the reference's sentence as a run error (finding K54).
    KpStatus schedule_call_at_end(int code, std::function<void(void*)> fn, void* arg);
    // True while one of those procedures is running: it is the end-of-simulation phase although
    // the interrupt in hand is a procedure and not an endsim (what op_sim_at_end asks).
    bool in_end_call() const { return in_end_call_; }
    KpStatus force_remote(int code, ObjId module);
    bool ev_pending(const Evhandle& h) const;
    // The envelope of a still-pending event of this module's own counter, or nullptr. What
    // op_ev_state / op_ev_src_id / op_ev_ici read.
    const Envelope* ev_envelope(const Evhandle& h) const;
    KpStatus ev_cancel(const Evhandle& h);
    void mark_delivered(std::uint64_t id) { pending_.erase(id); }
    // op_intrpt_clear_self: cancels every pending self interrupt of `p` (all of them for an
    // invalid handle). Returns how many were cancelled.
    std::size_t clear_self_intrpts(ProHandle p);
    int max_in_stream() const;   // highest connected input stream index, -1 if none
    int max_out_stream() const;

    // Interrupt routing (op_intrpt_port_register / op_intrpt_type_register): which process an
    // interrupt that names no target is delivered to. A port registration beats a type one, and
    // both lose to an interrupt that names its own target (a self or process interrupt). A route
    // to a process that no longer exists falls back to the root.
    KpStatus port_register(PortType t, int index, ProHandle p);
    KpStatus port_deregister(PortType t, int index);
    KpStatus type_register(IntrptType t, ProHandle p);
    ProHandle route_for(const Interrupt& in) const;  // invalid when nothing is registered

    // interrupt enabling (op_intrpt_disable/enable): index -1 = every index of that type
    void set_intrpt_enabled(IntrptType t, int index, bool on);
    bool intrpt_enabled(IntrptType t, int index) const;
    void note_masked_stat(int index, double value, std::uint64_t seq = 0);
    // An input statistic's level, unless the wire has already given it a newer one (`seq` 0: no
    // order to keep).
    void take_level(int index, double value, std::uint64_t seq);
    void enable_all_intrpts() { disabled_intrpts_.clear(); }

    // streams
    KpStatus pk_send(packet::Packet pk, int outstrm, SimTime extra_delay, bool quiet, bool forced);
    KpStatus pk_deliver(packet::Packet pk, ObjId dest_module, int instrm, SimTime delay, bool quiet, bool forced);
    KpResult<packet::Packet> pk_get(int instrm);
    KpResult<bool> strm_empty(int instrm) const;
    KpStatus strm_flush(int instrm);
    KpStatus strm_access(int instrm);
    const std::vector<InStream>& in_streams() const { return in_; }
    const std::vector<OutStream>& out_streams() const { return out_; }
    KpStatus add_in_stream(int index, ObjId stream, ObjId src_module, int src_index);
    KpStatus add_out_stream(int index, ObjId stream, ObjId dest_module, int dest_index, SimTime delay, IntrptMethod m);

    // statistics
    KpResult<Stathandle> stat_reg(std::string_view name, int index, StatScope scope);
    // op_stat_obj_reg: the same registration against a topology object (an LSP path object, a
    // link). Registering the same (object, name, index, scope) twice returns the same handle.
    KpResult<Stathandle> stat_obj_reg(ObjId obj, std::string_view name, int index, StatScope scope);
    KpStatus stat_write(const Stathandle& h, double v, SimTime t);
    bool stat_valid(const Stathandle& h) const;
    KpStatus stat_annotate(const Stathandle& h, std::string_view text);
    // op_stat_rename: gives the statistic a display name without changing its series key.
    KpStatus stat_rename(const Stathandle& h, std::string_view display_name);
    const std::vector<StatRec>& stats() const { return stats_; }

    // The statistics the KERNEL writes for a queue module, which no process model registers
    // (finding W51; measured on 40 pairs of reference series, tests/test_queue_stats.cpp):
    // `queue.queue size (packets)`, one row at every insertion and removal with the size after
    // it, opening with the number 0; and `queue.queuing delay (sec)`, one row at each removal
    // with the time the removed packet spent queued, opening with no value. Both are the whole
    // module's: the size is the packets held over all its subqueues.
    //
    // Registered once, when the run starts (and on first use for a module made later), through
    // stat_reg - so a scenario that suppresses or does not select them gets none, as with any
    // other statistic. A module that is not a queue registers nothing.
    void queue_stats_register();
    void queue_stat_inserted(SimTime now);
    void queue_stat_removed(SimTime now, double queued_seconds);
    // A flush empties a subqueue without a packet having been served: the size is written once,
    // no delay. INFERRED - the capture has no flush in it.
    void queue_stat_flushed(SimTime now);
    const StatRec* find_stat(std::string_view name, int index = kStatIndexNone,
                             StatScope scope = StatScope::Local) const;
    const StatRec* find_obj_stat(ObjId obj, std::string_view name, int index = kStatIndexNone,
                                 StatScope scope = StatScope::Local) const;
    KpResult<double> instat(int index) const;
    const std::vector<InStatwire>& in_statwires() const { return instat_; }
    const std::vector<OutStatwire>& out_statwires() const { return wires_out_; }
    KpStatus add_out_statwire(ObjId wire, std::string_view src_stat, ObjId dest_module, int dest_index, SimTime delay,
                              IntrptMethod m, StatwireTriggers t, int src_index = kStatIndexNone);
    KpStatus add_in_statwire(int index, ObjId wire, ObjId src_module);
    void scalar_write(std::string_view name, double v);
    const std::vector<ScalarRecord>& scalars() const { return scalars_; }

    // ---- declared statistic dimensions (finding U5) ---------------------------------------------
    // The reference's dimensioned-statistic support reads a DECLARED ceiling before it registers
    // anything: `oms_dim_stat_support.ex.c:144` calls `op_stat_obj_dim_size_get (name, module_id,
    // &max_dim_size)` for a local statistic and `:146` `op_stat_dim_size_get` for a global one, and
    // `:350` then refuses a registration once `next_dim_index` has reached that number. The
    // declaration itself lives in the process model (`FsmDef::statistics`), which is where the
    // reference keeps it too.
    //
    // A declaration added here instead of in a model is the node model's statistic promotion: a
    // module may be given a ceiling its process model does not state. Searched FIRST, so a scenario
    // can override what a compiled-in model declares.
    void declare_statistic(StatDef d);
    const std::vector<StatDef>& stat_declarations() const { return stat_decls_; }
    // The dimensioned-statistic tables of this module (`oms_dim_stat_support.ex.c`'s two
    // file-static hash tables, scoped to the module -- see netlab/process/dim_stat.hpp).
    oms::DimStatTable& dim_stats() { return dim_stats_; }
    const oms::DimStatTable& dim_stats() const { return dim_stats_; }
    // The declared dimension of `full_name` ("Group.Name") for this module: its own declarations,
    // then the declarations of its live process models in slot order. nullopt when nothing declares
    // it, which the KP layer reports as a dimension of 0.
    std::optional<int> declared_stat_dim(std::string_view full_name, StatScope scope) const;

    // subqueues
    std::vector<Subqueue>& subqueues() { return subq_; }
    const std::vector<Subqueue>& subqueues() const { return subq_; }

    // misc
    bool disabled() const { return disabled_; }
    void set_disabled(bool d) { disabled_ = d; }
    std::uint32_t next_log_id() { return ++log_ids_; }
    std::uint64_t interrupts_handled() const { return handled_; }

private:
    friend class Network;
    struct Slot {
        std::unique_ptr<Process> proc;
        std::uint32_t gen = 1;
        bool alive = false;
    };
    struct ScopedContext;
    void run_read_only(const std::function<void()>& fn);  // Network::read_as
    KpStatus run_process(Process& p, InvokeMode mode, ProHandle invoker, void* argmem);
    KpStatus deliver_now(ProcessorModule& dest, Interrupt in, packet::Packet* pk, ProHandle target);
    KpResult<Evhandle> post(ProcessorModule& dest, SimTime at, std::shared_ptr<Envelope> env);
    void stat_wires_evaluate(int stat_index, double old_v, double new_v);
    void report_fsm_error(const Process& p, const FsmError& e);
    KpStatus dispatch(const Interrupt& in, ProHandle target);
    void reap();
    void schedule_regular();
    std::shared_ptr<Envelope> make_envelope(IntrptType type, int code, int index, ProHandle target) const;

    Network* net_;
    ObjId self_, node_;
    ModuleKind kind_;
    ModuleAttrs attrs_;
    InterruptSettings intrpts_;
    kernel::ModuleId kid_ = 0;
    kernel::PartitionId part_ = 0;
    std::string hname_;

    std::vector<Slot> slots_;
    std::vector<std::uint32_t> dead_;  // slots destroyed during the current dispatch
    ProHandle root_{};
    void* modmem_ = nullptr;
    std::vector<std::shared_ptr<void>> kept_;
    std::uint64_t pro_counter_ = 0;  // RNG substream of the next process (never reused)
    std::uint64_t stream_key_ = 0;   // rng::name_key of hname_, claimed by Network::add_module

    std::vector<InStream> in_;
    std::vector<OutStream> out_;
    std::vector<StatRec> stats_;
    // Where each registration lives in `stats_`, keyed by (owner, scope, index, name). An INDEX
    // and nothing else: it is looked up and never iterated, so the order statistics are registered
    // in - which is the order of `stats_`, of every handle's index and of the results file - is
    // exactly what it was when `stat_reg` found an existing registration by walking the vector.
    // That walk made registering n statistics cost n^2 / 2 string comparisons: 460 ms for the
    // 16 864 of a 992-PVC Frame Relay access module (sim/docs/framerelay.md section 7.1).
    std::unordered_map<std::string, std::uint32_t> stat_index_;
    static std::string stat_key(ObjId owner, std::string_view name, int index, StatScope scope);
    std::optional<std::uint32_t> stat_lookup(ObjId owner, std::string_view name, int index, StatScope scope) const;
    std::vector<OutStatwire> wires_out_;
    std::vector<InStatwire> instat_;
    std::vector<Subqueue> subq_;
    bool queue_stats_registered_ = false;
    Stathandle queue_size_stat_{}, queue_delay_stat_{};
    double queue_packets() const;
    std::vector<ScalarRecord> scalars_;
    std::vector<StatDef> stat_decls_;
    oms::DimStatTable dim_stats_;
    std::set<std::pair<int, int>> disabled_intrpts_;
    std::int32_t node_priority_ = 0;                 // the node's `priority`, read when the run starts
    std::map<int, std::int32_t> self_intrpt_priority_;  // by self-interrupt code; ordered, though never iterated
    // Ordered, never hashed: the routing tables are walked by route_for on every interrupt that
    // names no target, and iteration order must be a property of the data (CONTRACT.md).
    std::map<std::pair<int, int>, ProHandle> port_routes_;
    std::map<IntrptType, ProHandle> type_routes_;

    // execution state
    kernel::Context* kctx_ = nullptr;
    std::optional<SimTime> now_ovr_;  // endsim after op_sim_end: now() is the end time
    const Interrupt* cur_intrpt_ = nullptr;
    Process* cur_proc_ = nullptr;
    std::optional<packet::Ici> installed_ici_;
    const void* installed_ici_origin_ = nullptr;
    void* installed_state_ = nullptr;
    struct Pending {
        kernel::EventHandle handle{};
        IntrptType type = IntrptType::Invalid;
        ProHandle target{};
        // The envelope the kernel is carrying, shared with the message rather than copied, so that
        // op_ev_state / op_ev_src_id / op_ev_ici can answer for an event that has not fired yet.
        // Erased with the entry when the event is delivered or cancelled, so nothing outlives it.
        std::shared_ptr<const Envelope> env;
    };
    std::map<std::uint64_t, Pending> pending_;  // Evhandle ids still pending (ordered: scan order)
    std::uint64_t ev_ids_ = 0;
    struct EndCall {
        int code = 0;
        std::function<void(void*)> fn;
        void* arg = nullptr;
        ProHandle target{};
        SimTime at{};  // when it was scheduled: the first key of the order they run in
    };
    std::vector<EndCall> end_calls_;  // schedule_call_at_end, in the order scheduled
    bool in_end_call_ = false;
    std::uint32_t log_ids_ = 0;
    std::uint32_t nesting_ = 0;
    std::uint64_t handled_ = 0;
    bool disabled_ = false;
    // Finding K154: this module's node has a `condition` timeline, and the module is not a
    // transceiver. Set by Network before the run reads the timeline (node_withholds).
    bool node_may_fail_ = false;
    // Whether an interrupt of type `t` from `source` at `now` is withheld because this module's
    // node is disabled then (finding K154, measured in the reference): every interrupt but the
    // node's own failure interrupt, which the reference delivers before it disables the node
    // (finding K190), the begin-simulation interrupt included -- a node disabled from the start
    // takes none, and its modules' first invocation is the recovery interrupt, which runs their
    // initial state (measured, run `d`/`r` of the node-link-fail probe). End-simulation
    // interrupts and scheduled procedure calls are not withheld: not measured.
    bool node_withholds(IntrptType t, ObjId source, SimTime now) const;
    // The node this module is failing, while it runs inside its node's own failure interrupt or
    // inside a synchronous delivery made from one (forced remote interrupts, forced streams, and
    // what those deliver in turn); kInvalidObjId otherwise. The reference interrupts before it
    // disables the node (finding K190), so what the node's modules deliver to each other there
    // is delivered -- IP relaying the node's failure to its clients is one (finding K154). Only
    // the failing node's own modules are exempt; a module on another disabled node still takes
    // nothing. Per-partition state: only this module's partition writes it (handle() on this
    // module, deliver_now from a module of the same partition, which refuses any other), saved and
    // restored around each event and each nested delivery.
    ObjId failing_node_ = kInvalidObjId;
    // Where this module stands in the instant of a change of a `condition`: it wrote it
    // (note_condition_write; `dropped` once its own interrupt for it came and was dropped), it is
    // inside the change's interrupt, or it has taken it. Entries of earlier instants are dropped
    // as the run passes them.
    enum class CondStep : std::uint8_t { Written, Inside, Taken };
    struct CondWrite {
        ObjId obj;
        SimTime at;
        CondStep step = CondStep::Written;
        bool dropped = false;
    };
    std::vector<CondWrite> cond_written_;
    bool take_condition_write(ObjId obj, SimTime at);
    CondWrite* cond_step(ObjId obj, SimTime at);
};

// What a radio medium answers for the op_radio_* KPs. Process does not depend on any medium, so
// the one that owns the radio channels installs this on the network (wireless::WirelessShared
// does). Channels are named by their RATXCH / RARXCH object ids (sim/docs/process.md 8.1b).
class RadioService {
public:
    virtual ~RadioService() = default;
    // The receiver group of transmitter channel `txch` as it stands at `now`: the receiver
    // channels, in the order the medium keeps them.
    virtual KpResult<std::vector<ObjId>> rxgroup_get(ObjId txch, SimTime now) = 0;
    // Replaces that group, until the medium next recomputes its groups.
    virtual KpStatus rxgroup_set(ObjId txch, const std::vector<ObjId>& rxchs) = 0;
};

class Network {
public:
    explicit Network(NetworkConfig cfg);
    // Observers of every Network's lifetime in this process (finding K50). A library that keeps
    // state OUTSIDE the network -- the ported reference files keep theirs in C statics -- registers
    // here to learn when a network begins and when it is completely gone. `id` identifies the
    // network and is not to be dereferenced: at `created` nothing of it exists yet. At most
    // eight; registered during static initialisation or before the first Network, never after.
    using LifeHook = void (*)(const void* id);
    static void observe_lifetimes(LifeHook created, LifeHook destroyed);
    ~Network();
    Network(const Network&) = delete;
    Network& operator=(const Network&) = delete;

    const NetworkConfig& config() const { return cfg_; }
    ProcessModelRegistry& models() { return models_; }
    const ProcessModelRegistry& models() const { return models_; }
    packet::FormatRegistry& formats() { return formats_; }
    const packet::FormatRegistry& formats() const { return formats_; }
    ProcessRegistry& registry() { return registry_; }
    // The network's "MAC Addresses" table (process.hpp): filled by network initialisations,
    // frozen by run_until before the first begin-simulation interrupt, read-only after.
    MacAddressTable& mac_addresses() { return mac_addresses_; }
    const MacAddressTable& mac_addresses() const { return mac_addresses_; }
    kernel::Simulation& sim() { return *sim_; }

    // topology (before the first run)
    KpResult<ObjId> add_node(std::string name, kernel::PartitionId partition = 0);
    KpResult<ObjId> add_module(ObjId node, std::string name, ModuleKind kind, ModuleAttrs attrs);
    // Packet stream from module `from` (src index) to module `to` (dest index). Modules of
    // different partitions need delay > 0 (it becomes the kernel lookahead).
    KpResult<ObjId> add_stream(ObjId from, ObjId to, StreamAttrs attrs);
    KpResult<ObjId> add_statwire(ObjId from, ObjId to, StatwireAttrs attrs);
    // Compound attribute `name` of `owner`: a Generic object whose rows are Generic children.
    KpResult<ObjId> add_compound(ObjId owner, std::string name);
    KpResult<ObjId> add_row(ObjId compound);
    // A simplex or duplex point-to-point link between PtTx / PtRx modules: an object of type
    // LinkSimplex / LinkDuplex under the top-level object. Each transceiver joins at most one link.
    KpResult<ObjId> add_link(std::string name, LinkEnds ends, LinkAttrs attrs = {});
    // A bus link and a tap onto it (finding K88; the table is sim/docs/process.md 8.1a). A bus and
    // everything tapped onto it share ONE partition: a tap whose node is in another is refused
    // with KpError::CrossPartition.
    KpResult<ObjId> add_bus(std::string name, BusAttrs attrs = {});
    KpResult<ObjId> add_tap(std::string name, ObjId bus, TapEnds ends);
    // A demand of `kind` (ObjType::DemandConn or DemandFlow) from node `src` to node `dst`: an
    // object under the top-level object, as a link is. It belongs to no partition -- it is
    // topology, and every partition reads it -- so it joins nodes of different partitions freely.
    // Refused: a kind that is not a demand, an end that is not a node, `src == dst`, an empty name
    // or one a demand of the same kind already has; a refusal leaves nothing behind.
    KpResult<ObjId> add_demand(std::string name, ObjType kind, ObjId src, ObjId dst, DemandAttrs attrs = {});
    // Turns a processor module into a bus transmitter or receiver with its `channel` compound,
    // which is what add_module does for ModuleKind::BuTx / BuRx at creation. For a builder that
    // must not move the object ids of what it has already built: called from a before_start hook,
    // the new objects take ids after every other.
    KpStatus make_bus_transceiver(ObjId module, ModuleKind kind, std::uint32_t channels = 1);
    // The same for a radio transmitter or receiver (ModuleKind::RaTx / RaRx): OPC_OBJTYPE_RATX (21)
    // / RARX (22) with RATXCH (31) / RARXCH (32) channels under a `channel` compound, the shape
    // the reference's WLAN MAC walks (wireless_lan/wlan_mac.pr.m as op_mko generates it,
    // :1487-1509, :1521-1547). sim/docs/process.md 8.1b.
    KpStatus make_radio_transceiver(ObjId module, ModuleKind kind, std::uint32_t channels = 1);
    // Runs `hook` once, when the run starts, before any begin-simulation interrupt and while the
    // object tree may still grow; hooks run in the order they were added.
    using StartHook = std::function<KpStatus(Network&)>;
    void before_start(StartHook hook);
    // Runs `fn` with `module` current for the KP layer, before the run only: no kernel context, no
    // interrupt and no process. What reads the model -- attributes, topology, the registry --
    // answers as it will to the module itself; whatever would schedule, send, invoke or cancel
    // answers KpError::NoContext. KpError::Running once the run has started; InvalidObject when
    // `module` is not a processor module of this network. For a ProcessModelRegistry::NetworkInit.
    KpStatus read_as(ObjId module, const std::function<void()>& fn);
    // The order the begin-simulation interrupts are delivered in, as the network stands now (finding
    // K72): node priority, then module priority, higher first; then processors, queues, and
    // transceivers running a model last; then creation order, which is object-id order. Every
    // enabled module whose begsim interrupt is on. Network::run_until posts them in this order.
    std::vector<ProcessorModule*> begsim_order() const;
    // The transceiver module and the remote-interrupt code a `command` on `obj` -- a transceiver or
    // one of its channels -- resolves to (op_ima_obj_command): the code that transceiver's process
    // model declares for it in FsmDef::commands. nullopt when it declares none.
    std::optional<std::pair<ObjId, int>> command(ObjId obj, std::string_view command) const;

    // attributes
    // Writing an attribute of a stream or statistic wire updates the live object (its triggers,
    // thresholds, delay or interrupt method), the way a model rewrites them at run time.
    void set_attr(ObjId obj, std::string_view name, AttrValue v);
    // Called after every set_attr, before the run and during it, in the order added. For a medium
    // that keeps its own copy of what a model may rewrite on a channel object (the radio medium:
    // `power`, `bandwidth`, `min frequency`, `data rate`, which the reference's WLAN MAC sets at
    // its initialisation, wireless_lan/wlan_mac.pr.c:1510 and :1760-1765 as op_mko generates it).
    // A listener runs in the context of whoever wrote the attribute and must not write one.
    using AttrListener = std::function<void(ObjId obj, std::string_view name, const AttrValue& v)>;
    void on_attr_set(AttrListener l);
    // The medium that answers op_radio_txch_rxgroup_get / _set; null when none is installed.
    void set_radio_service(std::shared_ptr<RadioService> s) { radio_service_ = std::move(s); }
    RadioService* radio_service() const { return radio_service_.get(); }
    std::optional<AttrValue> attr(ObjId obj, std::string_view name) const;
    bool attr_exists(ObjId obj, std::string_view name) const;
    // Attributes across partitions (finding K50). An attribute is plain memory, and a process in
    // one partition reading what a process in another writes during the run would see a value that
    // depends on which thread got there first. So the two are mutually exclusive per object for a
    // whole run, whichever comes first: `note_foreign_read` answers false when the object has been
    // written during the run, `note_runtime_write` answers false when a process of another
    // partition has read it, and each records its own event before answering. One lock, so of a
    // read and a write that race exactly one is told no, and it is told before it touches the
    // value. Reads of attributes nobody writes after the build -- all of topology discovery --
    // cost one set insertion per object and are never refused.
    bool note_foreign_read(ObjId obj);
    bool note_runtime_write(ObjId obj);
    // The same exclusion for state that is not an attribute: a table some ported reference code
    // keeps in a C static and reaches from every partition (finding K50). `name` is the table's;
    // the answer is false once the table has been WRITTEN during the run and used from more than
    // one partition, whichever of the two came first -- so a table nobody writes may be read from
    // everywhere, and one that is written belongs to the partition that writes it.
    bool note_shared_state_use(std::string_view name, kernel::PartitionId partition, bool write);
    void set_sim_attr(std::string_view name, AttrValue v);
    std::optional<AttrValue> sim_attr(std::string_view name) const;
    // Numeric value of a symbolic attribute value ("Infinity" -> -1.0 for the source's Start
    // Time), as the object's own process model declares it in its AttrDef. Per attribute, never
    // global.
    std::optional<double> attr_symbol(ObjId obj, std::string_view name, std::string_view text) const;
    void use_attr_store(std::shared_ptr<AttrStore> s) { attrs_ = std::move(s); }
    AttrStore& attr_store() { return *attrs_; }

    // failure/recovery injection (between runs): a node, a module, or a point-to-point link.
    //
    // A module: its failure or recovery interrupt is posted to the modules that asked for it, with
    // its node as op_intrpt_source(), and nothing else changes.
    //
    // A node: the same interrupts, with the node as the source, and the node holds its `condition`
    // as a timeline under the same rules as a link's below (alternating from its `condition`, or
    // up when it has none; strictly increasing times; refused during a run). Its `condition`
    // reads from that timeline. Nothing else changes: failing a node does not fail its links,
    // as writing a node's `condition` does not in the reference's kernel -- the reference's
    // Failure Recovery node fails them itself, by its `Node Failure Mode`, and so does ours
    // (refport, the Failure Recovery schedules; finding K151). A failed node's modules take no
    // interrupt while it is disabled but its own failure interrupt, and none is deferred; a stream
    // arrival waits in its stream (finding K154, measured; ProcessorModule::node_withholds). Its
    // transceivers, which have no process in the reference, still run, and a packet one receives
    // while the node is disabled is not accepted: each receiver model (eth_pt_rx, the coax bus
    // medium, the radio receiver) asks node_outage_within over the reception, as the reference's
    // ecc stages read the kernel's `ND_FAIL` (finding K152).
    //
    // For a node or a link, a call that changes nothing -- failing what is down, recovering what is
    // up -- is refused (InvalidArgument) PENDING finding K153's probe, not because the reference
    // forbids it: a Failure Recovery table may hold such a row, and whether the reference's kernel
    // interrupts on that write is K153's open question. (From a table, refport/src/refport_failrec.cpp
    // takes such a write as changing nothing and posts nothing -- the same open choice.) A test
    // that wants the interrupt alone posts it to a module (failing or recovering the module).
    //
    // A link (simplex or duplex; a bus or a tap is refused): the interrupt goes to every module
    // whose mode is `network wide`, with the LINK as op_intrpt_source() -- the reference's bridge
    // compares the source with each port's link (bridges/bridge_dispatch_v2.pr.c:1049-1056) -- and
    // the link holds the state. A failed link carries nothing: a packet on one of its carriers is
    // delivered when the link is up at its SEND, whatever happens to the link while it is on it,
    // and lost when the link is down then -- one sent at the failure instant is lost, one in flight
    // at it or arriving exactly at it is delivered, and one sent at the recovery instant is
    // delivered (finding K150, closed: measured in the reference, the node-link-fail probe). The
    // calls for one link must alternate, starting from its `condition`, at strictly increasing
    // times not before now, and are refused during a run: the whole timeline is known before the
    // run reads it, so whether a link carries a packet is a function of time alone and no
    // partition or thread can see it change under it.
    KpStatus fail(ObjId obj, SimTime at);
    KpStatus recover(ObjId obj, SimTime at);
    // A point-to-point link's state from its timeline at `t`, a failure covering [t_fail,
    // t_recover): whether a packet sent at `t` is carried. A link with no timeline (never failed,
    // created enabled) is always up; anything that is not a point-to-point link answers true.
    bool link_up(ObjId link, SimTime t) const;
    // Whether the link has a failure timeline at all (a fail/recover posted, or created disabled).
    bool link_has_timeline(ObjId link) const;
    // A node's or a link's `condition` at `t` from its timeline (true = enabled), and whether it
    // has one. Anything without a timeline is enabled.
    bool condition_at(ObjId obj, SimTime t) const;
    // Whether a node with a `condition` timeline is disabled at `t`, by a failure of the run or
    // from the start: the reference withholds interrupts from both (finding K154, runs `k` and `d`
    // of the node-link-fail probe). A node without a timeline is enabled.
    bool node_down_at(ObjId node, SimTime t) const;
    bool condition_has_timeline(ObjId obj) const;
    // Whether the timeline of a node's or a link's `condition` changes at exactly `t`.
    bool condition_changes_at(ObjId obj, SimTime t) const;
    // Whether module `m` is sent the interrupt of a change of `obj`'s `condition` (a failure when
    // `recover` is false): post_failure's and post_link_failure's rule.
    bool takes_condition_change(const ProcessorModule& m, ObjId obj, bool recover) const;
    // A node's outage within a reception, from its `condition` timeline: the first instant of
    // [from, to] at which the node is disabled, and the first instant after it, still within
    // (from, to], at which it is enabled again; nullopt when it is enabled for the whole of
    // [from, to]. A failure covers [t_fail, t_recover), as a link's does, so a
    // reception that ends at the failure instant overlaps it and one that starts at the recovery
    // instant does not. Each receiver model asks this of its own node (finding K152): the
    // reference's ecc stages refuse a packet "received when the node was disabled"
    // (`pipeline_stages/dpt_ecc.ps.c:31-33`), "during reception" (`dbu_ecc.ps.c:31-34`).
    //
    // A pure function of a timeline that no partition can change during a run (fail / recover
    // are refused then), so the answer is the same in every partition and thread. A node whose
    // `condition` is disabled when the run starts and which has no timeline is given a constant
    // one then (run_until), so that this never reads the attribute store during a run; a write of
    // a node's `condition` after the run has started does not move it.
    struct NodeOutage {
        SimTime down;
        std::optional<SimTime> up;
    };
    std::optional<NodeOutage> node_outage_within(ObjId node, SimTime from, SimTime to) const;
    bool node_up_throughout(ObjId node, SimTime from, SimTime to) const {
        return !node_outage_within(node, from, to).has_value();
    }
    // Packets lost to the link's failures so far, both directions and every channel.
    std::uint64_t link_drops(ObjId link) const;
    // A module's failure or recovery interrupt mode, and its `failure intrpts` / `recovery
    // intrpts` attribute, written during the run by the module's own process (the reference's
    // ams_atm_dr_v3 sets both at initialisation, ams_atm_dr_v3.pr.c:1844-1856). Which modules
    // hear a failure is decided when it is posted, before the run (post_failure), so the write is
    // refused once any failure or recovery has been posted: it could not take effect.
    KpStatus set_fail_mode(ObjId module, bool recovery, FailMode mode);
    // Post a remote interrupt with a code from outside (between runs).
    KpStatus post_remote(ObjId module, SimTime at, int code);

    // ---- which statistics this run collects (findings U1 and K5) --------------------------------
    // The reference's probe file IS an exhaustive request list, and a model asks "was I requested?"
    // by registering a statistic and testing the handle it gets back -- `ip_dispatch.pr.c:11939`
    // says so in as many words ("The only way to do that is to register the statistic and check the
    // validity of the returned stathandle"), and `oms_dim_stat_support.ex.c:395-400` frees and nulls
    // the handle on the else branch, commented "This statistic is not being probed". 288 of the
    // reference's 2383 registrations are followed by that test, and where it appears it skips real
    // work rather than guarding a write.
    //
    // Here the selection is ADDITIVE by default: a statistic nobody names is still collected, so no
    // scenario written before this goes quiet. Decided 2026-12-19. The reference's behaviour is
    // `set_statistics_exhaustive(true)`, and only then -- or for a statistic named by
    // `suppress_statistic` -- can `stat_reg` hand back the nil handle the reference hands back.
    void set_statistics_exhaustive(bool on) { stats_exhaustive_ = on; }
    bool statistics_exhaustive() const { return stats_exhaustive_; }
    // `owner` is a module's hierarchical name or `kGlobalOwner` for a global statistic -- the same
    // names the results file uses, so a selection reads the way the output does. "*" matches any.
    // `name` is matched exactly, or "*" for any; the dimension index is not part of the match,
    // because the reference probes a statistic, not one of its columns.
    void request_statistic(std::string owner, std::string name);
    // The third selection state: not collected at all, whatever the switch above says.
    void suppress_statistic(std::string owner, std::string name);
    // What `stat_reg` and `stat_obj_reg` consult. True unless the statistic is suppressed, or the
    // selection is exhaustive and nothing requested it. `owner` is the object the statistic belongs
    // to -- the registering module for a plain registration, the named object for an object
    // statistic -- which is exactly what `write_results` prints as the owner.
    bool statistic_collected(ObjId owner, std::string_view name, StatScope scope) const;

    // ---- declared statistic dimensions (finding U5) ---------------------------------------------
    // A network-wide statistic declaration, searched after the module's own and after the module's
    // process models. This is where a GLOBAL statistic's dimension belongs: the reference's global
    // statistics are one namespace across the whole network -- `oms_dim_stat_support.ex.c:118-121`
    // keys a global descriptor on the group and name alone "as they have significance across all
    // modules" -- so a ceiling for one is not a property of any single module.
    void declare_statistic(StatDef d);
    const std::vector<StatDef>& stat_declarations() const { return stat_decls_; }
    // What `op_stat_dim_size_get` and `op_stat_obj_dim_size_get` answer. `module` is the module
    // whose declarations are searched first (kInvalidObjId for none); then this network's own
    // declarations; then, for a GLOBAL statistic only, every module in creation order, because a
    // global declared by one model is visible to every other. nullopt when nothing declares it; the
    // KP layer turns that into 0, which is the answer the reference's own
    // `op_stat_obj_dim_size_get` gives for a statistic it cannot resolve as a local one
    // (`oms_dim_stat_support.ex.c:139-142`).
    std::optional<int> declared_stat_dim(ObjId module, std::string_view full_name, StatScope scope) const;

    // run: the first call posts begsim interrupts at the current time; `final` posts endsim at
    // `end` (after every other event of that time) and finishes the run.
    KpStatus run_until(SimTime end, bool final = true);
    SimTime now() const { return sim_->now(); }
    bool started() const { return started_; }
    bool finished() const { return finished_; }
    // True while the endsim interrupts are being delivered: an end-of-simulation procedure cannot
    // be scheduled from inside one (Network::run_until says what the reference does).
    bool delivering_endsim() const { return delivering_endsim_.load(std::memory_order_relaxed); }
    // True from the moment the end phase begins. An interrupt that is neither an endsim interrupt
    // nor an end-of-simulation procedure and is delivered after that was scheduled for exactly the
    // end of the run, and the reference never executes one (finding K60).
    bool end_phase() const { return end_phase_.load(std::memory_order_relaxed); }
    // Ask a module's live processes (or every module's) to run their diagnostic block. This is
    // the caller that the reference's debugger is: the block says what the model wants to say
    // about itself, through the log. Nothing in a run calls it.
    KpStatus diagnose(ObjId module_id);
    void diagnose_all();  // module creation order, then slot order

    // op_pk_format_print_proc_set / op_ici_format_print_proc_set: how one field of a format is
    // rendered when a packet or an ICI of it is printed. The reference registers a C print
    // procedure per (format, field) -- `rip/udp_dgram_sup.ex.c:45` registers one for the
    // `udp_dgram_v2` format's `fields` pointer -- so that a field holding a pointer prints as the
    // structure behind it instead of as a number. Registration is network-wide, as the
    // reference's is, and replacing one replaces it for every module.
    using FieldPrintProc = std::function<std::string(const packet::Value&)>;
    void set_field_print_proc(std::string format, std::string field, FieldPrintProc proc);
    // A copy of the registered procedure, or an empty std::function. Copied out rather than
    // called under the lock: a print procedure may itself log.
    FieldPrintProc field_print_proc(std::string_view format, std::string_view field) const;

    // ---- ODB debug state: op_sim_debug, op_prg_odb_trace_active, op_prg_odb_ltrace_active ----
    // The reference builds this gate TWICE. Without `OPD_ALLOW_ODB` every one of the three is the
    // literal constant `OPC_FALSE` (`op_kp_cover.h:1543-1547`); with it, each first tests the
    // run-time global `SimE_Debug` (`p_fsm_dec.h:76`) and only then consults the kernel's label
    // registry -- `(SimE_Debug == OPC_FALSE ? OPC_FALSE : prim_prg_odb_ltrace_active (label))`,
    // `op_kp_cover.h:1564-1565`. So the two levels are the reference's own structure, not ours:
    // debug off answers false whatever the registry holds, and that is why the default here is off
    // and why `op_sim_debug()` returning false by default is correct rather than missing.
    //
    // `prim_prg_odb_ltrace_active` itself is a `SIM_EXPORT` declaration only
    // (`prg_prim_prototypes.h:141-142`) -- the registry's contents live in the closed kernel
    // binary and are in neither the 555 reference sources nor the 199 kernel headers. What the
    // headers do settle is its SHAPE: a label-keyed predicate (`const char* label`), read under a
    // global debug flag, with a global all-events flag beside it
    // (`SimI_Debug_Global_Trace`, `p_debug_dec.h:28`) and per-module overrides
    // (`event_mod_trace`, `debug_pro_trace`, `p_debug_dec.h:34-43`). This is that shape: a set of
    // enabled labels plus the two flags. Ordered and never hashed, like `odb_cmds_` beside it,
    // because what a trace prints must not depend on a container's iteration order.
    void set_debug_mode(bool on);
    bool debug_mode() const;
    void set_global_trace(bool on);
    void enable_trace_label(std::string label);
    void disable_trace_label(std::string_view label);
    // op_prg_odb_ltrace_active: debug_mode() AND the label is enabled.
    bool trace_label_active(std::string_view label) const;
    // op_prg_odb_trace_active: debug_mode() AND the global event-trace flag.
    bool global_trace_active() const;
    std::vector<std::string> trace_labels() const;  // enabled labels, sorted

    // op_prg_odb_command_register: the debugger commands models have offered, by command name.
    // The reference's interactive debugger calls them; nothing in a run does.
    using OdbCommand = std::function<int(std::string_view, void*)>;
    void register_odb_command(std::string label, std::string command, std::string help, OdbCommand proc, void* state);
    KpResult<int> run_odb_command(std::string_view command, std::string_view arg);
    std::vector<std::string> odb_commands() const;  // registered command names, sorted

    // errors / messages
    std::vector<RunError> errors() const;  // sorted by (time, module, order)
    // op_sim_end: the simulation ends at the simulation time of the earliest call (ties by module
    // objid). Interrupts whose event time is later than end_cutoff() == end_time() +
    // NetworkConfig::end_lookahead are not delivered any more; interrupts *at* the cutoff still
    // are. Both quantities are model constants, so the delivered set does not depend on the
    // partition or thread count.
    bool sim_ended() const { return end_ps_.load(std::memory_order_relaxed) != SimTime::max().ps(); }
    SimTime end_time() const { return SimTime::from_ps(end_ps_.load(std::memory_order_relaxed)); }
    SimTime end_cutoff() const;  // end_time() + NetworkConfig::end_lookahead (saturating)
    bool after_end(SimTime event_time) const { return sim_ended() && event_time > end_cutoff(); }
    // Cross-partition cancellations the kernel refused for coming later than the lookahead allows.
    // A model whose results must not depend on the partitioning keeps this at 0 (every refusal
    // would have succeeded with both modules in one partition); see sim/docs/kernel.md.
    std::uint64_t late_cancels() const { return sim_->late_cancels(); }
    std::uint64_t remote_cancels() const { return sim_->remote_cancels(); }
    ObjId end_module() const;
    std::string end_message() const;
    void end_simulation(ObjId module, std::string message, SimTime at);
    void report(RunError e);
    void log(std::string line, ObjId module = kInvalidObjId, SimTime at = SimTime::max());
    void log_at(const ProcessorModule& m, std::string line);  // tags the line with (module, now)
    // A line written through a notification-log handle. Unlike `log_at` it carries the handle's
    // identity and its entry budget, which `logs()` spends -- see the comment on
    // `LogHandle::max_entries`. Finding R2.
    void log_at(const ProcessorModule& m, const ProcessorModule::LogHandle& h, std::string line);
    std::vector<std::string> logs() const;  // sorted by (time, module, order), handle caps spent
    // How many lines `logs()` dropped because a handle's budget was spent (diagnostics/tests).
    std::size_t logs_capped() const;

    // objects
    const Object& object(ObjId id) const { return objects_.at(id); }
    bool valid(ObjId id) const { return id < objects_.size(); }
    std::size_t object_count() const { return objects_.size(); }
    std::string hname(ObjId id) const;
    // The random stream key of a node or of a module: `rng::name_key` of its full name, claimed
    // when the object was added, so no two objects of a network hold the same one. 0 for an
    // object that is neither. A model that needs a stream of its own beside its process's
    // derives it from this with `rng::sub_key`, never from an object id.
    std::uint64_t stream_key(ObjId id) const;
    // The opaque per-object state pointer (op_ima_obj_state_get / _set). Non-owning.
    void* object_state(ObjId id) const;
    KpStatus set_object_state(ObjId id, void* state);
    // Gives a node its self description; InvalidObject for anything that is not a node.
    KpStatus set_selfdesc(ObjId node, std::vector<SelfdescCharacteristic> characteristics);
    std::optional<ObjId> find_child(ObjId parent, ObjType type, std::string_view name) const;
    std::vector<ObjId> objects_of(ObjType type) const;  // creation order
    ProcessorModule* module(ObjId id);
    const ProcessorModule* module(ObjId id) const;
    const std::vector<std::unique_ptr<ProcessorModule>>& modules() const { return mods_; }
    kernel::PartitionId partition_of_node(ObjId node) const;
    struct StreamRec {
        ObjId from, to;
        StreamAttrs attrs;
    };
    struct WireRec {
        ObjId from, to;
        StatwireAttrs attrs;
    };
    const StreamRec* stream(ObjId id) const;
    const WireRec* statwire(ObjId id) const;
    struct LinkRec {
        LinkEnds ends;
        ObjId node_a = kInvalidObjId, node_b = kInvalidObjId;
        bool duplex = false;
        ObjId carrier_ab = kInvalidObjId, carrier_ba = kInvalidObjId;
        // The failure timeline (Network::fail/recover): the state at the start, its `condition`,
        // and the instants it flips, strictly increasing, alternating from that state.
        bool up_at_start = true;
        std::vector<SimTime> changes;
    };
    const LinkRec* link(ObjId id) const;
    // A node's `condition` timeline (Network::fail/recover of a node), as LinkRec's.
    struct NodeCondRec {
        bool up_at_start = true;
        std::vector<SimTime> changes;
    };
    struct BusRec {
        ObjId medium = kInvalidObjId;
        std::vector<ObjId> taps;  // creation order
        std::optional<kernel::PartitionId> partition;
    };
    struct TapRec {
        ObjId bus = kInvalidObjId;
        TapEnds ends;
        ObjId node = kInvalidObjId;
    };
    const BusRec* bus(ObjId id) const;
    const TapRec* tap(ObjId id) const;
    struct DemandRec {
        ObjId src = kInvalidObjId, dst = kInvalidObjId;
    };
    const DemandRec* demand(ObjId id) const;
    // The tap a bus transmitter or receiver is attached to, or nullopt.
    std::optional<ObjId> tap_of(ObjId transceiver) const;
    // The link a transmitter or receiver is attached to, or nullopt.
    std::optional<ObjId> link_of(ObjId transceiver) const;
    // What op_topo_assoc answers: the objects matching `type` (a type or a meta type) associated
    // with `obj` in that direction, each once. The table of who is associated with whom, and the
    // reference call site each row was read from, is in sim/docs/process.md ("Topology
    // associations"). Order is a property of the objects alone: connections in objid order, a
    // link's `a` end before its `b` end.
    std::vector<ObjId> associations(ObjId obj, TopoAssoc assoc, ObjType type) const;
    // What the reference's op_topo_connect pair answers (NOT kp::op_topo_connect, see finding
    // K26): the objects matching `type` that run from `from` to `to`.
    std::vector<ObjId> connections(ObjId from, ObjId to, ObjType type) const;

    // statistics (deterministic order)
    const std::vector<Sample>* local_stat(ObjId module, std::string_view name, int index = kStatIndexNone) const;
    // Samples of an object statistic (op_stat_obj_reg) registered by `module` against `object`.
    const std::vector<Sample>* object_stat(ObjId module, ObjId object, std::string_view name,
                                           int index = kStatIndexNone) const;
    // Every module that registers the name contributes to one network-wide series, merged by
    // (time, module, write order). With an explicit `index` only the series registered with that
    // dimension index is returned; the default merges every index, which is what every caller
    // before finding U4 meant and what the determinism digests hash.
    std::vector<Sample> global_stat(std::string_view name, int index = kAnyStatIndex) const;
    // The global series as (name, dimension index) pairs, sorted and deduplicated across modules.
    // A harness that walks every global SERIES wants this; `global_stat_names()` walks every
    // global NAME, which for a dimensioned statistic is fewer.
    std::vector<std::pair<std::string, int>> global_stat_keys() const;
    std::vector<std::string> global_stat_names() const;
    std::vector<ScalarRecord> scalars() const;  // module order
    results::Result<void> write_results(results::RunWriter& w) const;

    // packet ids: one generator per partition
    packet::PacketIdGenerator& packet_ids(kernel::PartitionId p) { return pk_ids_[p]; }

    // JSON of a registered model's FSM table (instantiates the model once).
    KpResult<std::string> model_json(std::string_view model) const;

    static constexpr std::string_view kGlobalOwner = "(global)";

private:
    friend class ProcessorModule;
    ObjId new_object(ObjType t, std::string name, ObjId parent);
    KpStatus connect_kernel(ProcessorModule& a, ProcessorModule& b, SimTime delay);
    KpStatus post_type(ProcessorModule& m, SimTime at, IntrptType t, int code, ObjId source, kernel::Priority prio);
    KpStatus post_failure(ObjId obj, SimTime at, bool recover);
    KpStatus post_link_failure(ObjId link, SimTime at, bool recover);
    void mark_link_may_fail(ObjId link);
    void mark_node_may_fail(ObjId node);
    bool failures_posted_ = false;
    bool in_run_ = false;  // inside run_until's kernel call: fail/recover of a link or node is refused
    void apply_statwire_attr(ObjId wire, std::string_view name, const AttrValue& v);
    void apply_stream_attr(ObjId stream, std::string_view name, const AttrValue& v);
    void apply_channel_attr(ObjId obj, std::string_view name, const AttrValue& v);
    bool is_carrier(ObjId stream) const;

    // First member on purpose: constructed before anything else of the network and destroyed
    // after everything else, so an observer hears of a network before its first object exists and
    // of its end only when its last process is gone.
    struct Life {
        explicit Life(const Network* n);
        ~Life();
        Life(const Life&) = delete;
        Life& operator=(const Life&) = delete;
        const Network* net;
    } life_{this};
    NetworkConfig cfg_;
    std::unique_ptr<kernel::Simulation> sim_;
    ProcessModelRegistry models_;
    std::vector<StatDef> stat_decls_;
    packet::FormatRegistry formats_;
    ProcessRegistry registry_;
    MacAddressTable mac_addresses_;
    std::shared_ptr<AttrStore> attrs_;
    std::map<std::string, AttrValue, std::less<>> sim_attrs_;
    std::mutex attr_cross_mu_;
    std::set<ObjId> attr_foreign_read_;
    std::set<ObjId> attr_runtime_written_;
    struct SharedUse {
        std::set<kernel::PartitionId> partitions;
        bool written = false;
    };
    std::map<std::string, SharedUse, std::less<>> shared_state_use_;
    std::vector<Object> objects_;
    std::vector<std::unique_ptr<ProcessorModule>> mods_;
    std::map<ObjId, std::size_t> mod_index_;
    std::map<ObjId, kernel::PartitionId> node_part_;
    rng::NameKeys stream_keys_;                   // every node's and module's key, by full name
    std::map<ObjId, std::uint64_t> node_key_;     // a node's own
    std::map<ObjId, StreamRec> streams_;
    std::map<ObjId, WireRec> wires_;
    std::map<ObjId, LinkRec> links_;
    std::map<ObjId, NodeCondRec> node_conds_;
    std::map<ObjId, ObjId> link_of_;  // transceiver -> link
    std::map<ObjId, BusRec> buses_;
    std::map<ObjId, TapRec> taps_;
    std::map<ObjId, ObjId> tap_of_;  // bus transceiver -> tap
    std::map<ObjId, DemandRec> demands_;
    std::vector<StartHook> start_hooks_;
    std::vector<AttrListener> attr_listeners_;
    std::shared_ptr<RadioService> radio_service_;
    void add_channels(ObjId module, ModuleKind kind, std::uint32_t channels);
    std::set<ObjId> rate_stated_;     // objects whose `data rate` set_attr was called for (add_link)
    std::map<std::pair<kernel::ModuleId, kernel::ModuleId>, SimTime> lookahead_;
    std::vector<packet::PacketIdGenerator> pk_ids_;
    // Statistic collection policy (findings U1/K5). Two ordered lists rather than a set, because
    // "*" has to match and because the order a scenario declares them in is the order the results
    // file shows -- determinism: no hashing, no iteration over an unordered container.
    bool stats_exhaustive_ = false;
    std::vector<std::pair<std::string, std::string>> stat_requested_;
    std::vector<std::pair<std::string, std::string>> stat_suppressed_;
    struct LogEntry {
        SimTime time = SimTime::max();
        ObjId module = kInvalidObjId;
        std::uint64_t seq = 0;
        std::string text;
        // The handle this line was written through, "<category>/<subcategory>/<severity>", and
        // that handle's entry budget. Empty and 0 for a line that came through plain `log`,
        // which no budget governs. Finding R2.
        std::string handle;
        int limit = 0;
    };
    mutable std::mutex mu_;  // guards errors_, log_, end_message_, print_procs_ (any partition)
    std::map<std::pair<std::string, std::string>, FieldPrintProc, std::less<>> print_procs_;
    struct OdbEntry {
        std::string label, help;
        OdbCommand proc;
        void* state = nullptr;
    };
    std::map<std::string, OdbEntry, std::less<>> odb_cmds_;  // guarded by mu_; ordered, never hashed
    std::set<std::string, std::less<>> trace_labels_;       // guarded by mu_; ordered, never hashed
    bool debug_mode_ = false;                                // SimE_Debug
    bool global_trace_ = false;                              // SimI_Debug_Global_Trace
    std::vector<RunError> errors_;
    std::vector<LogEntry> log_;
    mutable std::size_t logs_capped_ = 0;
    std::uint64_t log_seq_ = 0;
    std::string end_message_;
    ObjId end_module_ = kInvalidObjId;
    std::atomic<std::int64_t> end_ps_{SimTime::max().ps()};
    bool started_ = false;
    bool finished_ = false;
    std::atomic<bool> delivering_endsim_{false};
    std::atomic<bool> end_phase_{false};  // set once, when the end phase begins (finding K60)
    // The instant the run began, which is where every object-attached statistic's series opens.
    SimTime run_start_{};
};

}  // namespace netlab::process
