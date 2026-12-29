// refport_host_models.cpp -- the netlab table for dhcp_mgr and server_mgr, the two host-side
// processes the library's workstations and servers name, and that 187 and 69 of its devices
// lacked (sim/docs/node-models.md, "The host models").
//
// PROVENANCE: ours, but READ OFF the reference, exactly as refport_tail_models.cpp is: every state,
// forced flag and transition was extracted from the file's FSM_* macros by
// sim/tools/opnet/pr_fsm_table.py, and every attribute default and interrupt setting from the
// matching .pr.m by sim/tools/opnet/prm_attrs.py. Both models ship as .pr.c, so ref/src holds the
// installation's own file, verbatim with a provenance header (ten lines and less of it: our line
// numbers are the reference's plus four).
//
// A file of its own, and not refport_tail_models.cpp, because another branch adds models there.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "ref_shared_state.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ref_process.hpp"
#include "ref_host_models.hpp"
#include "ref_prm_defaults.hpp"

extern "C" {
// The entry points ref/src/dhcp_mgr.pr.c defines.
void dhcp_mgr(void);
::VosT_Poolmem_Class_Desc* _op_dhcp_mgr_init(int* init_block_ptr);
void* _op_dhcp_mgr_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_dhcp_mgr_terminate(void);
void _op_dhcp_mgr_diag(void);
void _op_dhcp_mgr_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);

// The entry points ref/src/server_mgr.pr.c defines.
void server_mgr(void);
::VosT_Poolmem_Class_Desc* _op_server_mgr_init(int* init_block_ptr);
void* _op_server_mgr_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_server_mgr_terminate(void);
void _op_server_mgr_diag(void);
void _op_server_mgr_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
}  // extern "C"

namespace netlab::refport {
namespace {

using process::FsmDef;

void from_prm(FsmDef& d, std::size_t k) {
    d.intrpts.begsim = prm::begsim_at(k);
    d.intrpts.endsim = prm::endsim_at(k);
    d.attributes = prm::attr_defs_at(k);
}

// The audit's mark, as in refport_tail_models.cpp: a model with no row in the generated list does
// not compile, so a model cannot be added here without ref_state_audit.py having seen it.
consteval bool keeps_network_wide_state(std::string_view model) {
#define NETLAB_REF_MODEL_STATE(name, objects) \
    if (model == name) return (objects) > 0;
#include "ref_network_wide_models.inc"
#undef NETLAB_REF_MODEL_STATE
    throw "this model has no row in ref_network_wide_models.inc: run ref_state_audit.py --write";
}

// dhcp/dhcp_mgr: the `dhcp` module of 187 devices. `Init` (forced, entered at begsim) reads the
// `Status` of its two compound attributes, `DHCPv6 Client Parameters` and `DHCPv6 Server
// Parameters` (ref/src/dhcp_mgr.pr.c:177-185); a child is spawned only if exactly one of them is
// on (:188-205). The transition to `Idle` calls Spawn() (:213), which creates `dhcp_client` or
// `dhcp_server`, routes the module's stream and remote interrupts to it, initialises the DHCP
// pools and invokes it (:80-110). `Idle` absorbs every interrupt (`default` to itself, :230).
// Both statuses are off by the .pr.m's defaults, so in every library device the manager spawns
// nothing; neither child is in this product's registry, so a status turned on is refused by
// name by op_pro_create ("unknown process model 'dhcp_client'").
const FsmDef& dhcp_mgr_table() {
    static const FsmDef def = [] {
        // Read from ref/src/dhcp_mgr.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "dhcp_mgr";
        d.initial = "Init";
        d.states = {
            {"Init", true, "e0", "", "read both statuses; spawn a child when exactly one is on"},
            {"Idle", false, "e1", "x1", "absorb every interrupt"},
        };
        d.transitions = {
            // The transition executive, Spawn(), is the generated C's own (:213); the engine binds
            // no method for it, as for every reference table.
            {"Init", "Idle", "default", "", "tr_0"},
            {"Idle", "Idle", "default", "", "tr_1"},
        };
        d.state_vars = {"Objid module_objid", "Objid node_objid", "int cli_status", "int srv_status",
                        "Prohandle proc", "Log_Handle log_handle", "int spawn_child"};
        d.temp_vars = {"int ret_code = 0", "Objid srv_params_objid", "Objid srv_status_objid",
                       "Objid cli_params_objid", "Objid cli_status_objid"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("dhcp_mgr"));
        d.doc = "The reference's own dhcp_mgr (dhcp/dhcp_mgr.pr.c): spawns the DHCPv6 client or server "
                "its two Status attributes name, or nothing.";
        return d;
    }();
    return def;
}

// servers/server_mgr: the `CPU` module of 69 devices. The initial state is `server_config`
// (`*init_block_ptr = 2`, ref/src/server_mgr.pr.c:2979), unforced: its enter execs set up the
// server support and log packages, create and invoke the `oms_simple_cpu` child that IS the
// module's CPU in every mode (:2837-2838), and schedule a self interrupt at the current time
// (:2842). Its one transition, REGISTERED (`intrpt_type == OPC_INTRPT_SELF`, :38), is
// FSM_TRANSIT_ONLY with no default (:2863), so anything else arriving there stops the model.
// `register` reads `Compatibility Mode` and, in `Detailed` mode only, the whole advanced server
// configuration (:819-878), publishes itself in the process registry with "server process
// function" = "manager" (:289-291), and spawns the advanced server's dispatcher, CPU and disk in
// `Detailed` mode and the mainframe in `Mainframe` mode (:342-440); in `Simple`, the .pr.m's
// default and every library device's, nothing. `register` has NO outgoing transition
// (FSM_TRANSIT_MISSING, :2803).
const FsmDef& server_mgr_table() {
    static const FsmDef def = [] {
        // Read from ref/src/server_mgr.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "server_mgr";
        d.initial = "server_config";
        d.states = {
            {"register", false, "e0", "x0", "parse, publish, spawn the mode's children; NO outgoing transition"},
            {"server_config", false, "e1", "x1", "create the oms_simple_cpu child; yield to a self interrupt"},
        };
        d.transitions = {
            {"server_config", "register", "REGISTERED", "", "tr_76"},
        };
        d.state_vars = {
            "Objid my_mod_id", "Objid my_node_id", "Prohandle my_prohandle", "int my_pro_id",
            "char* my_proc_model_name", "OmsT_Pr_Handle my_proc_reg_handle", "Prohandle simple_cpu_pro_handle",
            "ServerT_Mode compatibility_mode", "List * job_list", "int job_count", "Objid generator_object",
            "int intrpt_type", "int intrpt_code", "int trace_job_manager", "double sim_time",
            "char* server_type_ptr", "ServerT_Calibration server_wide_calibration", "int max_block_size",
            "int number_disks", "List* disks_list", "int number_interfaces", "List* ifaces_list",
            "ServerT_Process_Info* server_info_ptr", "ServerT_CPU_Partition_Description* cpu_partitions",
            "int number_cpu_partitions", "ServerT_Local_Storage* local_storage_subsystems",
            "int number_storage_partitions", "ServerT_Storage_Partition_Description* storage_partitions",
            "ServerT_Job** jobs_on_this_server", "int number_jobs", "ServerT_Disk_Interface** ifaces_on_this_server",
            "ServerT_Disk_Table_Entry** disks_on_this_server", "Cmohandle cmo_handle", "Prohandle mainframe_pro_hndl",
            "ServerT_Calibration_Params* server_calibrate_parameters"};
        // The .pr.m's interrupt settings and declared defaults (ref_prm_defaults.inc).
        from_prm(d, prm::index_of("server_mgr"));
        d.doc = "The reference's own server_mgr (servers/server_mgr.pr.c): the module's CPU, through an "
                "oms_simple_cpu child, and in its Detailed and Mainframe modes the advanced server.";
        return d;
    }();
    return def;
}

#define NETLAB_REF_MODEL(ident, name)                                                           \
    const RefModel ident{#name,           &name##_table(),        &name,            &_op_##name##_init, \
                         &_op_##name##_alloc, &_op_##name##_terminate, &_op_##name##_diag, &_op_##name##_svar, \
                         keeps_network_wide_state(#name)}
NETLAB_REF_MODEL(kDhcpMgr, dhcp_mgr);
NETLAB_REF_MODEL(kServerMgr, server_mgr);
#undef NETLAB_REF_MODEL

// Each model's compound attributes, with the default rows its .pr.m declares, on a module that
// does not already carry them (ref_prm_defaults.inc): dhcp_mgr's two parameter compounds, each one
// row with `Status` off; server_mgr's `Resource Parameters` -- which its oms_simple_cpu child reads
// from the same module -- `background utilization` and `Advanced Server Configuration`.
template <std::size_t K>
process::KpStatus declare_from_prm(process::Network& net, process::ObjId module) {
    return prm::declare_compounds_at(net, module, K);
}

}  // namespace

process::KpStatus register_host_models(process::ProcessModelRegistry& reg) {
    // The cross-model half of finding K50 (src/ref_shared_state.cpp); idempotent.
    if (auto r = shared_state_register(reg); !r) return r;
    process::KpStatus first_failure{};
    for (const RefModel* m : {&kDhcpMgr, &kServerMgr}) {
        auto r = reg.add(m->name, [m] { return std::unique_ptr<process::Process>(std::make_unique<RefProcess>(*m)); });
        if (!r && first_failure) first_failure = r;
        if (m->network_wide_state) reg.confine_to_one_partition(m->name);  // finding K50
    }
    struct Declarer {
        const char* model;
        process::KpStatus (*fn)(process::Network&, process::ObjId);
    };
    static constexpr Declarer kDeclarers[] = {
        {"dhcp_mgr", &declare_from_prm<prm::index_of("dhcp_mgr")>},
        {"server_mgr", &declare_from_prm<prm::index_of("server_mgr")>},
    };
    for (const Declarer& dc : kDeclarers)
        if (auto r = reg.add_declarer(dc.model, dc.fn); !r && first_failure) first_failure = r;
    return first_failure;
}

}  // namespace netlab::refport
