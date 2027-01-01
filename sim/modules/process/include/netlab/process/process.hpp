#pragma once
// Process base class, the current interrupt, and the model registry (name -> factory).
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "netlab/core/time.hpp"
#include "netlab/packet/ici.hpp"
#include "netlab/process/fsm.hpp"
#include "netlab/process/types.hpp"
#include "netlab/rng/generator.hpp"

namespace netlab::process {

class Network;
class ProcessorModule;

// The event that caused the current invocation (same for every process invoked during it,
// including children entered through op_pro_invoke and modules entered through forced sends).
struct Interrupt {
    IntrptType type = IntrptType::Invalid;
    int code = 0;
    int strm = -1;                 // input stream index (Stream); output stream index (Access)
    int stat = -1;                 // input statistic index (Stat)
    ObjId source = kInvalidObjId;  // module (or node for fail/recover) that caused it
    std::optional<packet::Ici> ici;
    // Module whose installed-ICI slot still holds the very ICI this interrupt carries, set only
    // for a synchronous same-partition delivery (op_intrpt_force_remote, a forced send,
    // op_pk_deliver_forced). While such a delivery runs, the installer is suspended inside the
    // call, so the receiver may write into that ICI and the installer reads the answer back when
    // the call returns - the synchronous request/status idiom of op_intrpt_force_remote.
    // kInvalidObjId for a scheduled interrupt, whose `ici` is a snapshot.
    ObjId ici_owner = kInvalidObjId;
    SimTime time{};
    double stat_value = 0;           // Stat
    void* state = nullptr;           // op_ev_state_install / op_intrpt_state_ptr_get (non-owning)
    ObjId ev_owner = kInvalidObjId;  // module whose Evhandle counter issued ev_id
    std::uint64_t ev_id = 0;         // 0 for external posts and nested deliveries
    kernel::EventHandle kernel_handle{};
};

class Process {
public:
    virtual ~Process() = default;
    // Static table describing this model; must outlive the process (return a static const).
    virtual const FsmDef& fsm() const = 0;
    // Bind executives and conditions by name (Binder::exec / Binder::cond).
    virtual void bind(Binder& b) = 0;

    // A model whose executives cannot be called one at a time, because its whole invocation is
    // one C frame and its temporary variables live in it: the reference's generated process
    // models, and nothing else in this product. Returning a runner puts this process's engine
    // into chain mode, where the engine hands the sequencing WITHIN one invocation back to the
    // model and checks it instead of driving it -- see the chain section of fsm.hpp for the
    // trade. The default returns none, so every model written as a class is driven as before.
    //
    // It is asked for once, after the engine is compiled, because that is the first moment there
    // is an engine to put into chain mode.
    virtual std::function<void(std::size_t state, bool entering)> chain_runner() { return {}; }

    // Whether a statistic wire into this process's module keeps its LEVEL current while the wire's
    // interrupt is disabled. The reference's kernel does -- a model masks a wire and polls it:
    // ethcoax/eth_mac_v2 switches all three of its wires off for the whole of TX_WAIT
    // (ref/src/eth_mac_v2.pr.c:250-252, :1016) and FRM_START then reads the deference wire
    // (:1103, `op_stat_local_read (DEFERENCE_INSTAT) == 0.0`) -- and this layer does not: a
    // disabled statistic interrupt is dropped before the level behind it is written, which this
    // product's own models are built around (sim/docs/ethernet.md, tr_13). So the reference's
    // behaviour is what a process running the reference's code asks for, here, and the root
    // process of a module answers for the module. Finding K89.
    virtual bool polls_masked_stat_wires() const { return false; }
    // Whether an input statistic no interrupt has written yet reads 0.0 (the reference's code
    // needs it: ethcoax/eth_mac_v2 tests `== 0.0` on a deference wire nothing has written,
    // eth_defer_v2 aborts on OPC_DBL_INVALID from either of its wires on its first invocation)
    // rather than OPC_DBL_INVALID, which this product's own models are built around. Finding K89.
    virtual bool unwritten_instat_reads_zero() const { return false; }

    // The three entry points the MODULE calls rather than the state machine. They exist for the
    // authoring path (sim/docs/model-authoring.md 3.3): a generated model overrides them, every
    // model compiled into this build ignores them, and the default of each does nothing.
    //
    // Called immediately before every invocation, by ProcessorModule::run_process. An authored
    // model's temporary variables live in a base of the generated class and this assigns that
    // base a fresh value, which is what makes a temporary genuinely not survive an invocation
    // while a state variable does. It is NOT called for the nested re-entry of a process that is
    // already running, because that is refused before it gets here.
    virtual void reset_temporaries() {}
    // The model's diagnostic block: what it wants to say about itself when asked. Called from
    // outside an invocation (ProcessorModule::run_diagnostic / Network::diagnose), so the KPs
    // that need an interrupt return KpError::NoContext while logging and statistics work.
    virtual void diagnostic() {}
    // The model's termination block, called once per live process at the end of the run, after
    // the last endsim interrupt, in (module creation order, slot order). Writing statistics and
    // scalars from here works; scheduling does not, because there is nothing left to run.
    virtual void terminate() {}
    // Address of one of this process's state variables by name, for op_pro_svar_get and
    // op_ima_obj_svar_get. The reference resolves the name against the model's compiled symbol
    // table, which is how `rip/rip_v3.pr.c:3559` reads IP's `passive_rip` and
    // `ip/lacp_l3.pr.c:1068` reads the MAC's `my_group_address`; here the model says which of its
    // state variables it is willing to hand out, and the default hands out none.
    virtual void* svar(std::string_view name) {
        (void)name;
        return nullptr;
    }

    // Valid once the module has created the process.
    ProHandle self() const { return self_; }
    ProId id() const;
    ProHandle parent() const { return parent_; }
    ProcessorModule& module() const { return *module_; }
    bool attached() const { return module_ != nullptr; }
    rng::Rng& rng() { return rng_; }
    const std::string& tag() const { return tag_; }
    void set_tag(std::string t) { tag_ = std::move(t); }
    const FsmEngine& engine() const { return engine_; }
    FsmEngine& engine() { return engine_; }

    // Invocation context (valid during an invocation).
    const Interrupt& intrpt() const;
    void* argmem() const { return argmem_; }
    void* parmem() const { return parmem_; }
    ProHandle invoker() const { return invoker_; }
    InvokeMode invoke_mode() const { return mode_; }

private:
    friend class ProcessorModule;
    ProcessorModule* module_ = nullptr;
    ProHandle self_{}, parent_{}, invoker_{};
    InvokeMode mode_ = InvokeMode::Indirect;
    void* argmem_ = nullptr;
    void* parmem_ = nullptr;
    std::string tag_;
    rng::Rng rng_;
    FsmEngine engine_;
    std::unique_ptr<Binder> binder_;
    std::uint32_t active_ = 0;  // nesting depth of running invocations
};

using ProcessFactory = std::function<std::unique_ptr<Process>()>;

class ProcessModelRegistry {
public:
    KpStatus add(std::string name, ProcessFactory f);
    template <class D>
    KpStatus add(std::string name) {
        return add(std::move(name), [] { return std::unique_ptr<Process>(std::make_unique<D>()); });
    }
    const ProcessFactory* find(std::string_view name) const;
    std::vector<std::string> names() const;

    // A model's COMPOUND attribute defaults. FsmDef::attributes carries a model's scalar defaults
    // and Network::add_module applies them; a compound default -- rows of a table -- is objects,
    // not a value, so it is built by a procedure of the model's own. Network::run_until calls it
    // once per module of that model, at the start of the run and before the first begsim
    // interrupt: late enough that whoever built the network has set what they meant to set, so
    // the procedure creates only what is still missing. One per model; a second is refused.
    using AttrDeclarer = std::function<KpStatus(Network&, ObjId module)>;
    KpStatus add_declarer(std::string model, AttrDeclarer d);
    const AttrDeclarer* declarer(std::string_view model) const;

    // A library's NETWORK-WIDE initialisation, which the reference's models do in their first
    // invocation, at an instant only one partition sees. Network::run_until calls every one once
    // per network, in the order they were added: after every declarer and before the first begsim
    // interrupt, on one thread, while nothing has run. Network::read_as is how one reads a module's
    // configuration the way the module itself will. `name` says whose it is; a second of the same
    // name is refused. A failure ends the start of the run with it.
    using NetworkInit = std::function<KpStatus(Network&)>;
    KpStatus add_network_init(std::string name, NetworkInit fn);
    const std::vector<std::pair<std::string, NetworkInit>>& network_inits() const { return inits_; }

    // A model whose instances may run in ONE partition of a network and no more: it keeps
    // network-wide state with nothing of ours ordering the accesses (finding K50; the refport shim
    // marks every reference model of ref_network_wide_models.inc). It is the constraint {model}
    // below. Marking twice is not an error.
    void confine_to_one_partition(std::string model);
    // Whether `model` is named by any constraint.
    bool confined_to_one_partition(std::string_view model) const { return confined_models_.contains(model); }

    // A CONSTRAINT: every module of any of `models` shares one partition with every other, because
    // they reach one object nothing of ours orders the accesses to (`what` names it; the shared
    // network-wide objects of the reference's C are one constraint each). The partitioners of a
    // network built from a document honour every constraint - they put the nodes it joins in one
    // partition (sim/docs/process.md 8.3c, process/confinement.hpp) - and a layout given by hand
    // that breaks one is refused by name. Kept in a set ordered by (models, what), so neither the
    // order of registration nor of static initialisation reaches a layout. The same constraint
    // twice is one; an empty one is ignored.
    struct Confinement {
        std::vector<std::string> models;  // sorted, no repeats
        std::string what;
        auto operator<=>(const Confinement&) const = default;
    };
    void confine_together(std::vector<std::string> models, std::string what);
    const std::set<Confinement>& confinements() const { return confinements_; }

    // A model that stands for one of the reference's kernel transceivers (a point-to-point or bus
    // transmitter or receiver, a radio one), which have no process there. A module running one
    // is exempt from finding K154 as a transceiver-kind module is: it keeps its interrupts while
    // its node is disabled, and refuses what arrives in an outage itself (K152). Marking twice is
    // not an error.
    void mark_kernel_transceiver(std::string model) { transceivers_.insert(std::move(model)); }
    bool kernel_transceiver(std::string_view model) const { return transceivers_.contains(model); }

private:
    std::map<std::string, ProcessFactory, std::less<>> m_;
    std::set<Confinement> confinements_;
    std::set<std::string, std::less<>> confined_models_;
    std::set<std::string, std::less<>> transceivers_;
    std::map<std::string, AttrDeclarer, std::less<>> declarers_;
    std::vector<std::pair<std::string, NetworkInit>> inits_;
};

// Attribute kinds the library's registry knows (oms_pr.h's OmsC_Attr_Type). StringList is
// accepted in the vocabulary but not representable in AttrValue, so it is refused.
enum class PrAttrType : std::uint8_t { Objid, String, Number, StringList, Prohandle, Pointer, Int32, Int64, Invalid };

// Discoverable process registry: a process publishes attributes under a name, with the node and
// module it belongs to, and others look it up by matching attributes. Discovery is scoped to one
// node, as oms_pr_process_discover's neighbour objid is. Thread-safe; results are ordered by
// handle (module objid, slot), never by registration order.
class ProcessRegistry {
public:
    struct Entry {
        ProHandle handle;
        ObjId node = kInvalidObjId;
        ObjId module = kInvalidObjId;
        std::string name;
        std::map<std::string, AttrValue, std::less<>> attrs;
        // OMSC_PR_POINTER attributes (finding K49). An address in the publishing process's own
        // memory, kept apart from `attrs` on purpose: it is never compared, ordered, matched by
        // discover() or printed, because its value differs from run to run and nothing that
        // reaches a result may depend on it. A name is in one map or the other, never both.
        std::map<std::string, void*, std::less<>> pointers;
    };
    void register_process(ObjId node, ObjId module, ProHandle h, std::string name);
    bool set_attr(ProHandle h, std::string_view attr, AttrValue v);
    std::optional<AttrValue> get_attr(ProHandle h, std::string_view attr) const;
    bool set_pointer(ProHandle h, std::string_view attr, void* p);
    std::optional<void*> get_pointer(ProHandle h, std::string_view attr) const;
    // All handles of `node` (kInvalidObjId = every node) whose name matches (empty = any) and
    // which carry every (attr, value) pair.
    std::vector<ProHandle> discover(ObjId node, std::string_view name,
                                    const std::vector<std::pair<std::string, AttrValue>>& match) const;
    std::optional<Entry> entry(ProHandle h) const;
    void unregister(ProHandle h);
    std::vector<Entry> entries() const;  // sorted by handle
    std::vector<Entry> entries_of(ObjId node) const;
    std::size_t size() const;

private:
    mutable std::mutex mu_;
    std::map<ProHandle, Entry> entries_;
};

// The network's "MAC Addresses" table: every MAC address of the network, in address order, each
// with its module and whether a source may pick it as a destination (finding W53; K227 for what
// it does not hold yet). The reference keeps one package for the category, which every MAC of the
// network resolves its address in and a random-destination source draws from
// (utilities/oms/oms_auto_addr_support.ex.c:98, :733-785). Here the libraries whose MACs resolve
// their addresses before the run contribute them from a network initialisation
// (ProcessModelRegistry::add_network_init), and Network::run_until freezes the table after the
// last of those and before the first begin-simulation interrupt. From then on it only answers:
// every partition reads the same content in any order, which is what lets a reader in one
// partition ask about a MAC of another.
class MacAddressTable {
public:
    struct Entry {
        std::int64_t address = -1;
        ObjId module = kInvalidObjId;
        bool valid_destination = true;
        bool operator==(const Entry&) const = default;
    };
    // Before the freeze only. A negative address or one already in the table is refused
    // (InvalidArgument), as is any addition once frozen (Running).
    KpStatus add(Entry e);
    void freeze();
    bool frozen() const { return frozen_; }
    // In address order. Empty until frozen, so that no reader sees a table still being filled.
    const std::vector<Entry>& entries() const;
    std::optional<Entry> find(std::int64_t address) const;

private:
    std::vector<Entry> entries_;  // kept in address order
    bool frozen_ = false;
};

}  // namespace netlab::process
