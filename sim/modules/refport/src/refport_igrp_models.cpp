// refport_igrp_models.cpp -- the netlab table for igrp, the reference's IGRP process model: the
// `igrp` module of 148 of the library's devices runs it, joined to ip_encap on stream 0 / 3
// (sim/docs/node-models.md, "igrp").
//
// PROVENANCE: ours, but READ OFF the reference, as refport_rrp_models.cpp is: every state, forced
// flag and transition was extracted from the file's FSM_* macros by sim/tools/opnet/pr_fsm_table.py,
// the state variables from its igrp_state struct, and the interrupt settings and the attribute
// defaults from igrp.pr.m by sim/tools/opnet/prm_attrs.py (ref_prm_defaults.inc). igrp ships as
// .pr.c, so ref/src holds the installation's own file, verbatim with a provenance header (our line
// numbers are the reference's plus four), with its two support files.

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "ref_shared_state.hpp"
#include "netlab/process/kp.hpp"
#include "netlab/process/module.hpp"
#include "netlab/refport/ip_bridge.hpp"
#include "netlab/refport/ref_process.hpp"
#include "netlab/refport/unimplemented.hpp"
#include "gdf_search.hpp"
#include "ref_igrp_models.hpp"
#include "ref_prm_defaults.hpp"

extern "C" {
// The entry points ref/src/igrp.pr.c defines.
void igrp(void);
::VosT_Poolmem_Class_Desc* _op_igrp_init(int* init_block_ptr);
void* _op_igrp_alloc(::VosT_Poolmem_Class_Desc* obtype, int init_block);
void _op_igrp_terminate(void);
void _op_igrp_diag(void);
void _op_igrp_svar(void* gen_ptr, const char* var_name, void** var_p_ptr);
}  // extern "C"

namespace netlab::refport {
namespace {

using process::FsmDef;

consteval bool keeps_network_wide_state(std::string_view model) {
#define NETLAB_REF_MODEL_STATE(name, objects) \
    if (model == name) return (objects) > 0;
#include "ref_network_wide_models.inc"
#undef NETLAB_REF_MODEL_STATE
    throw "this model has no row in ref_network_wide_models.inc: run ref_state_audit.py --write";
}

// igrp/igrp: INIT (unforced) runs twice. Its enter executives, at begsim, register the process as
// protocol "igrp" with its start time and register "igrp" with IP's higher-layer registry
// (ref/src/igrp.pr.c:4576-4615); its exit executives, on IP's remote interrupt of code 0 once the
// interface table exists (IP_NOTIFICATION, :62), read the parameters, the delay table and the
// simulation-efficiency mode (:4629-4728). IP_NOTIF then builds the route table from the networks
// table and the interface table and schedules the first update at the start time. `wait` serves
// update timers (OUTPUT), route timers (DELETE), received updates (RESPONSE), redistributed routes
// (EXT_ROUTE) and node and link failure and recovery.
const FsmDef& igrp_table() {
    static const FsmDef def = [] {
        // Read from ref/src/igrp.pr.c by sim/tools/opnet/pr_fsm_table.py.
        FsmDef d;
        d.model = "igrp";
        d.initial = "INIT";
        d.states = {
            {"INIT", false, "e0", "x0", "register; on IP's notification read the parameters"},
            {"OUTPUT", true, "e1", "", "send a regular or triggered update"},
            {"IP_NOTIF", true, "e2", "", "build the route table from IP's tables"},
            {"DELETE", true, "e3", "", "a timeout, holddown or flush timer"},
            {"wait", false, "e4", "x4", ""},
            {"EXT_ROUTE", true, "e5", "", "a route redistributed into IGRP"},
            {"IMPORT", false, "e6", "x6", "routing table import"},
            {"node_fail_rec", true, "e7", "", ""},
            {"link_fail_rec", true, "e8", "", ""},
            {"RESPONSE", true, "e9", "", "process a received update"},
        };
        d.transitions = {
            {"INIT", "IP_NOTIF", "c0_0", "", "tr_13"},      // IP_NOTIFICATION
            {"INIT", "IMPORT", "c0_1", "", "tr_97"},        // IMPORT_TABLE
            {"INIT", "INIT", "c0_2", "", "tr_109"},         // PKT_IN_INIT
            {"INIT", "INIT", "default", "", "tr_105"},
            {"OUTPUT", "wait", "default", "", "tr_22"},
            {"IP_NOTIF", "wait", "default", "", "tr_20"},
            {"DELETE", "wait", "default", "", "tr_28"},
            {"wait", "OUTPUT", "c4_0", "", ""},             // OUTPUT_PROCESSING
            {"wait", "DELETE", "c4_1", "", ""},             // ROUTE_TIMERS
            {"wait", "EXT_ROUTE", "c4_2", "", ""},          // EXT_ROUTE
            {"wait", "node_fail_rec", "c4_3", "", ""},      // NODE_FAIL_REC
            {"wait", "link_fail_rec", "c4_4", "", ""},      // LINK_FAIL_REC
            {"wait", "RESPONSE", "c4_5", "", ""},           // RESPONSE
            {"wait", "wait", "default", "", ""},
            {"EXT_ROUTE", "wait", "default", "", "tr_89"},
            {"node_fail_rec", "wait", "default", "", "tr_115"},
            {"link_fail_rec", "wait", "default", "", "tr_122"},
            {"RESPONSE", "wait", "default", "", ""},
        };
        d.state_vars = {
                        "Objid own_id",
                        "Objid own_node_objid",
                        "double start_time",
                        "OmsT_Pr_Handle own_process_record_handle",
                        "Boolean igrp_silent_process",
                        "Distribution* triggered_update_dist",
                        "Ici* net_ici_ptr",
                        "IgrpT_Sim_Eff_Mode sim_eff_mode",
                        "double variance",
                        "double timeout_val",
                        "double flush_val",
                        "double holddown_val",
                        "double update_stop_time",
                        "double update_interval",
                        "Boolean gateway_status",
                        "int number_rte_table_entries",
                        "int ip_iface_table_size",
                        "IpT_Rte_Info* igrp_info_ptr",
                        "IgrpT_Rte_Table_Ptr route_table",
                        "List* active_event_lptr",
                        "Evhandle route_update_timer",
                        "Evhandle triggered_update_timer",
                        "Ici* interface_ici_ptr",
                        "double interface_delay",
                        "double interface_load",
                        "double interface_bandwidth",
                        "double interface_reliability",
                        "int interface_mtu",
                        "Boolean debug_mode",
                        "Boolean sent_traffic_trace_enabled",
                        "Boolean received_traffic_trace_enabled",
                        "Stathandle local_bits_sent_hndl",
                        "Stathandle local_bits_received_hndl",
                        "Stathandle local_packets_sent_hndl",
                        "Stathandle local_packets_received_hndl",
                        "Stathandle global_bits_sent_hndl",
                        "Stathandle global_bits_received_hndl",
                        "IpT_Cmn_Rte_Table* ip_cmn_rte_table",
                        "FILE* routing_table_file_ptr",
                        "Boolean clear_routes",
                        "double K1",
                        "double K2",
                        "double K3",
                        "double K4",
                        "double K5",
                        "int admin_distance",
                        "Objid igrp_my_params_attr_id",
                        "IgrpT_Interface_Table igrp_intf_table",
                        "IpT_Rte_Module_Data* ip_module_data_ptr",
                        "Boolean intf_missing_rows_flag",
                        "Boolean subintf_missing_rows_flag",
                        "IpT_Acl_Filter_Info* rtr_filter_ptr",
                        "Objid rtr_filter_objid",
                        "IpT_Rte_Proc_Id igrp_unique_proc_id",
                        "Objid igrp_my_proc_params_objid",
                        "IgrpT_Redist_Set default_metric",
                        "List* igrp_rte_table_export_time_lptr"};
        // igrp.pr.m's settings and declared defaults (ref_prm_defaults.inc): begsim on, endsim
        // off; failure and recovery interrupts "network wide" (prm_attrs.py settings).
        const std::size_t k = prm::index_of("igrp");
        d.intrpts.begsim = prm::begsim_at(k);
        d.intrpts.endsim = prm::endsim_at(k);
        d.intrpts.failure = process::FailMode::NetworkWide;
        d.intrpts.recovery = process::FailMode::NetworkWide;
        d.attributes = prm::attr_defs_at(k);
        // The six statistics igrp.pr.m declares, undimensioned (the word after each name is 0):
        // four local and two global, as igrp_sv_init registers them (:573-578).
        for (const char* name : {"Traffic Received (bits/sec)", "Traffic Received (packets/sec)", "Traffic Sent (bits/sec)",
                                 "Traffic Sent (packets/sec)"})
            d.statistics.push_back(process::StatDef{"IGRP", name, process::StatScope::Local, 0, ""});
        for (const char* name : {"Traffic Received (bits/sec)", "Traffic Sent (bits/sec)"})
            d.statistics.push_back(process::StatDef{"IGRP", name, process::StatScope::Global, 0, ""});
        d.doc = "The reference's own igrp (igrp/igrp.pr.c): Cisco's Interior Gateway Routing Protocol.";
        return d;
    }();
    return def;
}

const RefModel kIgrp{"igrp",          &igrp_table(),       &igrp,             &_op_igrp_init,
                     &_op_igrp_alloc, &_op_igrp_terminate, &_op_igrp_diag,    &_op_igrp_svar,
                     keeps_network_wide_state("igrp")};

process::KpStatus declare_igrp(process::Network& net, process::ObjId module) {
    return prm::declare_compounds_at(net, module, prm::index_of("igrp"));
}

// igrp's delay table, read where igrp reads it. igrp looks the delay of an interface up in it by
// the interface's speed when the interface's delay is "Default" (igrp_intf_info_read,
// ref/src/igrp.pr.c:3966-3972), which it is on every interface this product's IP has
// (src/ip_rte_bridge.c, user_metrics), and it reads the first and the last row unchecked (:1592,
// :1601): with no row, that is a read past the end of an empty allocation. So a network in which
// igrp would look a delay up -- an igrp module with an `Interface Information` row -- and whose
// table has no row is refused by name before the run, rather than read out of bounds. The file is
// the simulation attribute `IGRP Metric Component Specification File`, or igrp's default
// "igrp_metric_compute_support" (:649-667), found as op_prg_gdf_read finds it
// (src/opnet_c_shim.cpp; ref/data holds the reference's own).
process::KpStatus igrp_delay_table_check(process::Network& net) {
    bool looks_up = false;
    for (const auto& m : net.modules()) {
        if (m->attrs().process_model != "igrp") continue;
        const auto params = net.attr(m->objid(), "IGRP Parameters");
        if (!params || !std::holds_alternative<process::ObjId>(*params)) continue;
        for (process::ObjId row : net.object(std::get<process::ObjId>(*params)).children) {
            const auto info = net.attr(row, "Interface Information");
            if (info && std::holds_alternative<process::ObjId>(*info) &&
                !net.object(std::get<process::ObjId>(*info)).children.empty())
                looks_up = true;
        }
    }
    if (!looks_up) return {};
    std::string file = "igrp_metric_compute_support";
    if (const auto v = net.sim_attr("IGRP Metric Component Specification File");
        v && std::holds_alternative<std::string>(*v))
        file = std::get<std::string>(*v);
    const auto rows = gdf_read_lines(file);
    if (!rows || rows->empty()) {
        static std::string what;
        what = "igrp with an interface delay of \"Default\" and no row in its delay table \"" + file +
               "\" (ref/src/igrp.pr.c:1592 reads the first row unchecked)";
        unimplemented(what.c_str());
    }
    return {};
}

}  // namespace

process::KpStatus register_igrp_models(process::ProcessModelRegistry& reg) {
    // The cross-model half of finding K50 (src/ref_shared_state.cpp); idempotent.
    if (auto r = shared_state_register(reg); !r) return r;
    process::KpStatus first_failure{};
    auto r = reg.add(kIgrp.name, [] { return std::unique_ptr<process::Process>(std::make_unique<RefProcess>(kIgrp)); });
    if (!r && first_failure) first_failure = r;
    if (kIgrp.network_wide_state) reg.confine_to_one_partition(kIgrp.name);  // finding K50
    // igrp reads the reference's IP module data of its node (ref/src/igrp.pr.c:613).
    ip_bridge_client(kIgrp.name);
    if (auto d = reg.add_declarer("igrp", &declare_igrp); !d && first_failure) first_failure = d;
    if (auto c = reg.add_network_init("refport: igrp's delay table", &igrp_delay_table_check);
        !c && c.error() != process::KpError::Duplicate && first_failure)
        first_failure = c;
    if (auto b = ip_bridge_register(reg); !b && first_failure) first_failure = b;
    return first_failure;
}

}  // namespace netlab::refport
