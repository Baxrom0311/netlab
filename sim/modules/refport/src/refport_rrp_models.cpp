// refport_rrp_models.cpp -- the netlab table for rrp_mgr, hsrp and hsrp_group, the reference's router
// redundancy models: the `rrp` module of 105 of the library's devices runs rrp_mgr, which creates
// hsrp, which creates one hsrp_group per HSRP group configured (sim/docs/node-models.md, "The
// router redundancy models").
//
// PROVENANCE: ours, but READ OFF the reference, as refport_host_models.cpp is: every state, forced
// flag and transition was extracted from the file's FSM_* macros by sim/tools/opnet/pr_fsm_table.py,
// and each model's interrupt settings from its .pr.m by sim/tools/opnet/prm_attrs.py's `settings`.
// The three ship as .pr.c, so ref/src holds the installation's own files, verbatim with a provenance
// header (our line numbers are the reference's plus four).
//
// The attribute defaults are the one thing not generated: prm_attrs.py does not read through
// rrp_mgr.pr.m (its UNDECODED list), whose one attribute, `HSRP Parameters`, is a compound six
// levels deep. Its default, "Not Configured", is a count of 0 rows, read off the file's strings;
// no library device overrides it. hsrp.pr.m and hsrp_group.pr.m declare no attributes: both
// children read their module's, which is rrp_mgr's.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "ref_shared_state.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ip_bridge.hpp"
#include "netlab/refport/ref_process.hpp"
#include "ref_rrp_models.hpp"

extern "C" {
// The entry points ref/src/rrp_mgr.pr.c, hsrp.pr.c and hsrp_group.pr.c define.
#define NETLAB_REF_ENTRY_POINTS(name)                                                \
    void name(void);                                                                 \
    ::VosT_Poolmem_Class_Desc* _op_##name##_init(int* init_block_ptr);               \
    void* _op_##name##_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);     \
    void _op_##name##_terminate(void);                                               \
    void _op_##name##_diag(void);                                                    \
    void _op_##name##_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
NETLAB_REF_ENTRY_POINTS(rrp_mgr)
NETLAB_REF_ENTRY_POINTS(hsrp)
NETLAB_REF_ENTRY_POINTS(hsrp_group)
#undef NETLAB_REF_ENTRY_POINTS
}  // extern "C"

namespace netlab::refport {
namespace {

using process::FsmDef;

// The audit's mark, as in refport_host_models.cpp.
consteval bool keeps_network_wide_state(std::string_view model) {
#define NETLAB_REF_MODEL_STATE(name, objects) \
    if (model == name) return (objects) > 0;
#include "ref_network_wide_models.inc"
#undef NETLAB_REF_MODEL_STATE
    throw "this model has no row in ref_network_wide_models.inc: run ref_state_audit.py --write";
}

// rrp/rrp_mgr: the `rrp` module. `init` (forced, entered at begsim -- rrp_mgr.pr.m's `begsim
// intrpt` is on) registers the process as protocol "rrp" with a pointer to its "RRP Status"
// (ref/src/rrp_mgr.pr.c:126-141) and creates and invokes `hsrp` unconditionally (:153-171). `wait`
// hands a stream arrival to hsrp with the IP interface it came in on (:178-245), looked up through
// the IP module data of the node (src/ip_rte_bridge.c), and a failure or recovery interrupt to the
// process that asked for it (:251-293).
const FsmDef& rrp_mgr_table() {
    static const FsmDef def = [] {
        // Read from ref/src/rrp_mgr.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "rrp_mgr";
        d.initial = "init";
        d.states = {
            {"init", true, "e0", "", "register as \"rrp\"; create and invoke hsrp"},
            {"wait", false, "e1", "x1", "a packet to hsrp; a failure or recovery to its client"},
        };
        d.transitions = {
            {"init", "wait", "default", "", "tr_1"},
            {"wait", "wait", "default", "", "tr_0"},
        };
        d.state_vars = {"Boolean rrp_status",       "Objid module_objid",        "Objid node_objid",
                        "Objid ip_process_id",      "Objid my_subnet_id",        "Prohandle hsrp_prohandle",
                        "HsrpT_Event event_info",   "IpT_Rte_Module_Data* ip_module_data_ptr"};
        // rrp_mgr.pr.m's settings (prm_attrs.py `settings`): begsim on, endsim off, no failure or
        // recovery interrupts.
        d.intrpts.begsim = true;
        d.intrpts.endsim = false;
        d.doc = "The reference's own rrp_mgr (rrp/rrp_mgr.pr.c): registers RRP and creates the HSRP process.";
        return d;
    }();
    return def;
}

// rrp/hsrp: the child rrp_mgr creates. `init` (forced) parses `HSRP Parameters` and creates one
// hsrp_group per group of every interface with HSRP enabled (ref/src/hsrp.pr.c:126-200, :283-700);
// with groups it registers with the IP observer package for its node's failure and recovery
// (:171) and, once per process image, creates the HSRP log handles and the multicast address
// 224.0.0.2 (:190-196). `wait` routes what rrp_mgr hands it to the group it is for.
const FsmDef& hsrp_table() {
    static const FsmDef def = [] {
        // Read from ref/src/hsrp.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "hsrp";
        d.initial = "init";
        d.states = {
            {"init", true, "e0", "", "parse HSRP Parameters; create an hsrp_group per group"},
            {"wait", false, "e1", "x1", "hand an event to the group it is for"},
        };
        d.transitions = {
            {"init", "wait", "default", "", "tr_1"},
            {"wait", "wait", "default", "", "tr_0"},
        };
        d.state_vars = {"PrgT_String_Hash_Table* hsrp_group_hash_table",
                        "HsrpT_Event event_info",
                        "PrgT_String_Hash_Table* hsrp_group_stathandle_hash_table",
                        "Ici* udp_com_ici_ptr",
                        "Prohandle my_prohandle",
                        "HsrpT_Virtual_Addr_Info** rsm_iface_virtual_addrs_array_ptr",
                        "List* vlan_names_lptr",
                        "int num_vlan_groups"};
        // The nine statistics hsrp.pr.m declares, from its statistic records: the int32 after each
        // name is the dimension -- 100 for the four traffic statistics in both lists, 200 for the
        // local Router Status (two square waves per group, hsrp.pr.c:1231 and :1241). hsrp
        // registers them (Oms_Dim_Stat_Reg, :1197-1307) and oms_dim_stat_support asks
        // op_stat_obj_dim_size_get and op_stat_dim_size_get for the dimension first
        // (ref/src/oms_dim_stat_support.ex.c:141-150): with none declared every registration fails
        // and no HSRP statistic is ever written.
        for (const char* name : {"Traffic Sent (bits/sec)", "Traffic Sent (packets/sec)", "Traffic Received (bits/sec)",
                                 "Traffic Received (packets/sec)"}) {
            d.statistics.push_back(process::StatDef{"HSRP", name, process::StatScope::Local, 100, ""});
        }
        d.statistics.push_back(process::StatDef{"HSRP", "Router Status", process::StatScope::Local, 200, ""});
        for (const char* name : {"Traffic Sent (bits/sec)", "Traffic Sent (packets/sec)", "Traffic Received (bits/sec)",
                                 "Traffic Received (packets/sec)"}) {
            d.statistics.push_back(process::StatDef{"HSRP", name, process::StatScope::Global, 100, ""});
        }
        // hsrp.pr.m's settings: begsim off; it runs when rrp_mgr invokes it.
        d.intrpts.begsim = false;
        d.intrpts.endsim = false;
        d.doc = "The reference's own hsrp (rrp/hsrp.pr.c): parses HSRP Parameters and runs one hsrp_group per group.";
        return d;
    }();
    return def;
}

// rrp/hsrp_group: one HSRP group, the RFC 2281 state machine -- Initial, Learn, Listen, Speak,
// Standby, Active -- behind three forced-in-effect setup states (init_one to init_three).
const FsmDef& hsrp_group_table() {
    static const FsmDef def = [] {
        // Read from ref/src/hsrp_group.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "hsrp_group";
        d.initial = "init_one";
        d.states = {
            {"Initial", false, "e0", "x0", ""}, {"Standby", false, "e1", "x1", ""},
            {"Active", false, "e2", "x2", ""},  {"Speak", false, "e3", "x3", ""},
            {"Learn", false, "e4", "x4", ""},   {"Listen", false, "e5", "x5", ""},
            {"init_one", false, "e6", "x6", ""}, {"init_two", false, "e7", "x7", ""},
            {"init_three", false, "e8", "x8", ""},
        };
        d.transitions = {
            {"Initial", "Learn", "LEARN", "", "c0_0"},    {"Initial", "Listen", "LISTEN", "", "c0_1"},
            {"Initial", "Initial", "INITIAL", "", "c0_2"}, {"Standby", "Active", "ACTIVE", "", "c1_0"},
            {"Standby", "Listen", "LISTEN", "", "c1_1"},   {"Standby", "Initial", "INITIAL", "", "c1_2"},
            {"Standby", "Standby", "STANDBY", "", "c1_3"}, {"Active", "Initial", "INITIAL", "", "c2_0"},
            {"Active", "Speak", "SPEAK", "", "c2_1"},      {"Active", "Active", "ACTIVE", "", "c2_2"},
            {"Speak", "Listen", "LISTEN", "", "c3_0"},     {"Speak", "Initial", "INITIAL", "", "c3_1"},
            {"Speak", "Active", "ACTIVE", "", "c3_2"},     {"Speak", "Standby", "STANDBY", "", "c3_3"},
            {"Speak", "Speak", "SPEAK", "", "c3_4"},       {"Learn", "Initial", "INITIAL", "", "c4_0"},
            {"Learn", "Listen", "LISTEN", "", "c4_1"},     {"Learn", "Learn", "LEARN", "", "c4_2"},
            {"Listen", "Speak", "SPEAK", "", "c5_0"},      {"Listen", "Initial", "INITIAL", "", "c5_1"},
            {"Listen", "Active", "ACTIVE", "", "c5_2"},    {"Listen", "Listen", "LISTEN", "", "c5_3"},
            {"init_one", "init_two", "default", "", "d6"}, {"init_two", "init_three", "default", "", "d7"},
            {"init_three", "Initial", "default", "", "d8"},
        };
        d.state_vars = {"HsrpT_Group_Info* hsrp_group_info_ptr", "Objid node_objid", "Objid module_objid",
                        "Objid udp_objid", "Ici* command_ici_ptr", "int input_strm", "int output_strm",
                        "IpT_Rte_Module_Data* ip_module_data_ptr", "OmsT_Aa_Address_Handle oms_aa_handle",
                        "HsrpT_Virtual_Addr_Info* sv_virtual_addr_info_ptr",
                        "Evhandle active_timer_expire_evhandle", "Evhandle standby_timer_expire_evhandle",
                        "HsrpT_Event event_info", "Packet* hsrp_pkt_ptr", "Evhandle hello_timer_expire_evhandle",
                        "Boolean active_router_selected", "Prohandle own_prohandle",
                        "InetT_Address interface_address", "InetT_Subnet_Mask interface_mask",
                        "HsrpT_Group_Node_Stathandles* group_local_sth_ptr",
                        "HsrpT_Group_Stathandles* group_global_sth_ptr", "Boolean hsrp_params_known"};
        // hsrp_group.pr.m's settings: begsim off; hsrp creates and invokes it.
        d.intrpts.begsim = false;
        d.intrpts.endsim = false;
        d.doc = "The reference's own hsrp_group (rrp/hsrp_group.pr.c): one HSRP group's state machine.";
        return d;
    }();
    return def;
}

#define NETLAB_REF_MODEL(ident, name)                                                           \
    const RefModel ident{#name,           &name##_table(),        &name,            &_op_##name##_init, \
                         &_op_##name##_alloc, &_op_##name##_terminate, &_op_##name##_diag, &_op_##name##_svar, \
                         keeps_network_wide_state(#name)}
NETLAB_REF_MODEL(kRrpMgr, rrp_mgr);
NETLAB_REF_MODEL(kHsrp, hsrp);
NETLAB_REF_MODEL(kHsrpGroup, hsrp_group);
#undef NETLAB_REF_MODEL

// rrp_mgr.pr.m's one attribute at its default, on a module that does not already carry it:
// `HSRP Parameters`, "Not Configured", no rows.
process::KpStatus declare_rrp_mgr(process::Network& net, process::ObjId module) {
    if (net.attr_exists(module, "HSRP Parameters")) return {};
    auto comp = net.add_compound(module, "HSRP Parameters");
    if (!comp) return process::kp_fail(comp.error());
    return {};
}

}  // namespace

process::KpStatus register_rrp_models(process::ProcessModelRegistry& reg) {
    // The cross-model half of finding K50 (src/ref_shared_state.cpp); idempotent.
    if (auto r = shared_state_register(reg); !r) return r;
    process::KpStatus first_failure{};
    for (const RefModel* m : {&kRrpMgr, &kHsrp, &kHsrpGroup}) {
        auto r = reg.add(m->name, [m] { return std::unique_ptr<process::Process>(std::make_unique<RefProcess>(*m)); });
        if (!r && first_failure) first_failure = r;
        if (m->network_wide_state) reg.confine_to_one_partition(m->name);  // finding K50
        // All three read the reference's IP module data of their node (rrp_mgr.pr.c:205,
        // hsrp.pr.c:345, hsrp_group.pr.c:3391): the module's root is rrp_mgr, and the other two
        // are named for completeness.
        ip_bridge_client(m->name);
    }
    if (auto r = reg.add_declarer("rrp_mgr", &declare_rrp_mgr); !r && first_failure) first_failure = r;
    if (auto r = ip_bridge_register(reg); !r && first_failure) first_failure = r;
    return first_failure;
}

}  // namespace netlab::refport
